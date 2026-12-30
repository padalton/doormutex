package main

import (
	"bufio"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"log/slog"
	"net/url"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"sync"
	"time"

	"gopkg.in/yaml.v3"

	"github.com/padalton/doormutex/companion/internal/agent"
	"github.com/padalton/doormutex/companion/internal/configfile"
	"github.com/padalton/doormutex/companion/internal/desktop"
	"github.com/padalton/doormutex/companion/internal/googlelogin"
	"github.com/padalton/doormutex/companion/internal/hubclient"
	"github.com/padalton/doormutex/companion/internal/micapps"
	"github.com/padalton/doormutex/companion/internal/pipewire"
)

// The desktop window (companion/ui) starts "doormutex-companion ui-backend"
// and talks to it over stdin and stdout, one JSON object per line. There is
// no network port, so no other program or web page can reach it.
//
//	→ {"id":1,"method":"apps","params":{…}}
//	← {"id":1,"result":…}  or  {"id":1,"error":"…"}
//	← {"event":"state","data":{…}}   the light, whenever it changes
//	← {"event":"offline","data":"…"} the hub cannot be reached

const serviceUnit = "doormutex-companion.service"

type uiRequest struct {
	ID     int64           `json:"id"`
	Method string          `json:"method"`
	Params json.RawMessage `json:"params"`
}

type uiReply struct {
	ID     int64  `json:"id,omitempty"`
	Result any    `json:"result,omitempty"`
	Error  string `json:"error,omitempty"`
	Event  string `json:"event,omitempty"`
	Data   any    `json:"data,omitempty"`
}

const recordEvery = 2 * time.Second

type uiBackend struct {
	path    string // the config file
	mic     *micapps.Store
	runner  agent.Runner
	systemd func(ctx context.Context, name string, args ...string) (string, error) // systemctl, journalctl
	managed bool                                                                   // path is the service's config
	sampler *sampler

	outMu sync.Mutex
	out   *json.Encoder

	mu      sync.Mutex // files, sampler
	unwatch context.CancelFunc
	base    context.Context // until the window closes
}

func uiBackendCmd(path string) error {
	mic, err := micStore(path)
	if err != nil {
		return err
	}
	log := slog.New(slog.NewTextHandler(os.Stderr, nil))
	b := &uiBackend{
		path: path, mic: mic, runner: agent.ExecRunner{}, systemd: runTool, managed: path == defaultConfig(),
		// Next to the service, only the service writes the history.
		sampler: &sampler{mic: mic, log: log, record: path != defaultConfig()},
	}
	if l, err := desktop.NewLogind(); err == nil {
		defer l.Close()
		b.sampler.lock = l
	}
	return b.serve(context.Background(), os.Stdin, os.Stdout)
}

func runTool(ctx context.Context, name string, args ...string) (string, error) {
	out, err := exec.CommandContext(ctx, name, args...).CombinedOutput() // #nosec G204 -- fixed programs, see service()
	if err != nil {
		return "", fmt.Errorf("%s: %w: %s", name, err, strings.TrimSpace(string(out)))
	}
	return string(out), nil
}

// serve answers until in ends: the window was closed.
func (b *uiBackend) serve(ctx context.Context, in io.Reader, out io.Writer) error {
	ctx, cancel := context.WithCancel(ctx)
	defer cancel()
	b.out = json.NewEncoder(out)
	b.base = ctx
	b.watch()
	var wg sync.WaitGroup
	defer wg.Wait()
	defer cancel()
	if b.sampler.record {
		wg.Go(func() { b.recordApps(ctx) })
	}
	sc := bufio.NewScanner(in)
	sc.Buffer(make([]byte, 64<<10), 1<<20)
	for sc.Scan() {
		var req uiRequest
		if err := json.Unmarshal(sc.Bytes(), &req); err != nil {
			return fmt.Errorf("ui-backend: %w (it is started by the DoorMutex window, not by hand)", err)
		}
		wg.Go(func() {
			res, err := b.call(ctx, req.Method, req.Params)
			if err != nil {
				b.send(uiReply{ID: req.ID, Error: err.Error()})
				return
			}
			b.send(uiReply{ID: req.ID, Result: res})
		})
	}
	return sc.Err()
}

func (b *uiBackend) send(r uiReply) {
	b.outMu.Lock()
	defer b.outMu.Unlock()
	_ = b.out.Encode(r) // the window is gone: stdin ends as well
}

// watch follows the light with the current config, instead of the one before.
func (b *uiBackend) watch() {
	ctx, cancel := context.WithCancel(b.base)
	b.mu.Lock()
	if b.unwatch != nil {
		b.unwatch()
	}
	b.unwatch = cancel
	b.mu.Unlock()
	hub, err := client(b.path)
	if err != nil {
		b.send(uiReply{Event: "offline", Data: err.Error()})
		return
	}
	go hub.FollowErr(ctx,
		func(st hubclient.State) { b.send(uiReply{Event: "state", Data: stateView(st)}) },
		func(err error) { b.send(uiReply{Event: "offline", Data: hubError(err).Error()}) })
}

// uiState is the light with its texts in the user's language.
type uiState struct {
	hubclient.State
	Summary string `json:"summary"`
	Text    string `json:"text"`
}

func stateView(st hubclient.State) uiState {
	summary, text := agent.Describe(st)
	if _, rest, ok := strings.Cut(summary, " "); ok {
		summary = rest // the window draws the lamps itself
	}
	return uiState{st, summary, text}
}

func (b *uiBackend) call(ctx context.Context, method string, raw json.RawMessage) (any, error) {
	var p struct {
		Args    []string `json:"args"`
		Name    string   `json:"name"`
		Ignored bool     `json:"ignored"`
		Hub     string   `json:"hub"`
		Token   string   `json:"token"`
		Action  string   `json:"action"`
	}
	if method != "config.save" && len(raw) > 0 {
		if err := json.Unmarshal(raw, &p); err != nil {
			return nil, err
		}
	}
	// Signing in to Google takes as long as the user does.
	if method != "google.login" {
		var cancel context.CancelFunc
		ctx, cancel = context.WithTimeout(ctx, 25*time.Second)
		defer cancel()
	}
	switch method {
	case "info":
		return map[string]any{"version": version, "lang": agent.Texts.Lang, "config": b.path, "managed": b.managed}, nil
	case "live":
		return b.live(ctx)
	case "set":
		o, clear, err := parseSet(p.Args)
		if err != nil {
			return nil, err
		}
		return b.hub(func(h *hubclient.Client) (hubclient.State, error) {
			if clear {
				if err := h.ClearOverride(ctx); err != nil {
					return hubclient.State{}, err
				}
				return h.Status(ctx)
			}
			return h.SetOverride(ctx, o)
		})
	case "pomodoro":
		work, brk, ws, stop, err := parsePomodoro(p.Args)
		if err != nil {
			return nil, err
		}
		return b.hub(func(h *hubclient.Client) (hubclient.State, error) {
			if stop {
				if err := h.StopPomodoro(ctx); err != nil {
					return hubclient.State{}, err
				}
				return h.Status(ctx)
			}
			return h.StartPomodoro(ctx, work, brk, 4, ws)
		})
	case "apps":
		b.mu.Lock()
		defer b.mu.Unlock()
		return micAppList(b.mic)
	case "apps.set":
		b.mu.Lock()
		defer b.mu.Unlock()
		verb := "allow"
		if p.Ignored {
			verb = "ignore"
		}
		if err := setMicApp(b.mic, verb, p.Name, io.Discard); err != nil {
			return nil, err
		}
		return micAppList(b.mic)
	case "config":
		b.mu.Lock()
		defer b.mu.Unlock()
		return b.config()
	case "config.save":
		if err := b.save(raw); err != nil {
			return nil, err
		}
		b.watch()
		return b.config()
	case "hub.test":
		return b.testHub(ctx, p.Hub, p.Token)
	case "command.find":
		if len(p.Args) == 0 || p.Args[0] == "" {
			return nil, errors.New("no command")
		}
		return exec.LookPath(p.Args[0])
	case "command.run":
		if len(p.Args) == 0 || p.Args[0] == "" {
			return nil, errors.New("no command")
		}
		ctx, cancel := context.WithTimeout(ctx, 20*time.Second)
		defer cancel()
		return true, b.runner.Run(ctx, p.Args)
	case "service":
		return b.service(ctx, p.Action)
	case "log":
		return b.systemd(ctx, "journalctl", "--user", "-u", serviceUnit, "-n", "200", "--no-pager", "-o", "short-iso")
	case "google.accounts":
		h, err := client(b.path)
		if err != nil {
			return nil, err
		}
		return h.CalendarAccounts(ctx)
	case "google.login":
		h, err := client(b.path)
		if err != nil {
			return nil, err
		}
		ctx, cancel := context.WithTimeout(ctx, 10*time.Minute)
		defer cancel()
		t := agent.Texts
		return true, googlelogin.Run(ctx, h, p.Name, nil, io.Discard, googlelogin.Texts{
			Page: t.T("google.page"), Failed: t.T("google.failed"),
		})
	}
	return nil, fmt.Errorf("unknown method %q", method)
}

func (b *uiBackend) hub(f func(*hubclient.Client) (hubclient.State, error)) (any, error) {
	h, err := client(b.path)
	if err != nil {
		return nil, err
	}
	st, err := f(h)
	if err != nil {
		return nil, hubError(err)
	}
	return stateView(st), nil
}

type uiLive struct {
	Microphone hubclient.Media `json:"microphone"`
	Camera     hubclient.Media `json:"camera"`
	Locked     bool            `json:"locked"`
	Ignored    []string        `json:"ignored"` // use the microphone now, but don't count
}

// live looks for itself; it sends nothing to the hub, the service does that.
func (b *uiBackend) live(ctx context.Context) (any, error) {
	b.mu.Lock()
	defer b.mu.Unlock()
	cfg, err := readConfig(b.path)
	if err != nil {
		cfg = defaults()
	}
	b.sampler.ignore = cfg.Ignore
	streams, err := pipewire.Dump(ctx)
	if err != nil {
		return nil, err
	}
	r, err := b.sampler.report(streams)
	if err != nil {
		return nil, err
	}
	l := uiLive{Microphone: r.Microphone, Camera: r.Camera, Locked: r.Locked}
	ignored, _ := b.mic.Ignored()
	for _, s := range pipewire.Capturing(streams, pipewire.AudioCapture, cfg.Ignore) {
		if pipewire.MatchLabel(s.Label(), ignored) != "" {
			l.Ignored = appendNew(l.Ignored, s.App)
		}
	}
	return l, nil
}

// recordApps keeps the history while no service does it, whatever page the
// window shows and also when it is hidden behind the recording app.
func (b *uiBackend) recordApps(ctx context.Context) {
	tick := time.NewTicker(recordEvery)
	defer tick.Stop()
	for {
		_, _ = b.live(ctx) // the overview shows what is wrong
		select {
		case <-ctx.Done():
			return
		case <-tick.C:
		}
	}
}

// uiConfig is what the window shows and saves. The token itself never goes
// to the window, only whether there is one.
type uiConfig struct {
	Exists      bool                `json:"exists"`
	Problem     string              `json:"problem,omitempty"` // why the service can't start with it
	Hub         string              `json:"hub"`
	TokenSet    bool                `json:"token_set"`
	TokenFixed  bool                `json:"token_fixed"` // from the environment: can't be changed here
	Token       string              `json:"token,omitempty"`
	Notify      bool                `json:"notify"`
	Ignore      []string            `json:"ignore"`
	PollSeconds float64             `json:"poll"`
	Interval    float64             `json:"interval"`
	OnStatus    map[string][]string `json:"on_status"`
}

func (b *uiBackend) config() (*uiConfig, error) {
	c, err := readConfig(b.path)
	exists := !errors.Is(err, os.ErrNotExist)
	if !exists {
		c = defaults()
	} else if err != nil {
		return nil, err
	}
	u := &uiConfig{
		Exists: exists, Hub: c.Hub, Notify: c.Notify == nil || *c.Notify, Ignore: c.Ignore,
		TokenFixed: os.Getenv("DOORMUTEX_TOKEN") != "", OnStatus: c.OnStatus,
		PollSeconds: 2, Interval: 30,
	}
	if c.Poll > 0 {
		u.PollSeconds = c.Poll.Seconds()
	}
	if c.Interval > 0 {
		u.Interval = c.Interval.Seconds()
	}
	if exists {
		full, err := load(b.path)
		if err != nil {
			u.Problem = err.Error()
		}
		u.TokenSet = full != nil
	}
	if !u.TokenSet {
		u.TokenSet = c.Token != "" || u.TokenFixed
		if t, err := os.ReadFile(expandHome(c.TokenFile)); err == nil {
			u.TokenSet = u.TokenSet || strings.TrimSpace(string(t)) != ""
		}
	}
	return u, nil
}

// uiError is an error in the user's language.
func uiError(key string, args ...string) error { return errors.New(agent.Texts.T(key, args...)) }

// hubError says the two usual troubles with a hub in the user's language.
func hubError(err error) error {
	var u *url.Error
	switch {
	case strings.Contains(err.Error(), ": 401 "):
		return uiError("ui.token_rejected")
	case errors.As(err, &u):
		return uiError("ui.unreachable", "error", u.Err.Error())
	}
	return err
}

func checkHubURL(s string) error {
	u, err := url.Parse(s)
	if err != nil || (u.Scheme != "http" && u.Scheme != "https") || u.Host == "" {
		return uiError("ui.bad_address", "address", s)
	}
	return nil
}

func (b *uiBackend) save(raw json.RawMessage) error {
	var u uiConfig
	if err := json.Unmarshal(raw, &u); err != nil {
		return err
	}
	u.Hub, u.Token = strings.TrimRight(strings.TrimSpace(u.Hub), "/"), strings.TrimSpace(u.Token)
	if err := checkHubURL(u.Hub); err != nil {
		return err
	}
	if u.PollSeconds < 1 || u.PollSeconds > 60 {
		return uiError("ui.range", "min", "1", "max", "60")
	}
	if u.Interval < 5 || u.Interval > 60 { // the hub reports a fault after 90 s of silence
		return uiError("ui.range", "min", "5", "max", "60")
	}
	if err := onStatus(u.OnStatus).validate(); err != nil {
		return err
	}
	b.mu.Lock()
	defer b.mu.Unlock()
	text, err := os.ReadFile(b.path)
	if errors.Is(err, os.ErrNotExist) {
		text = []byte("# DoorMutex companion – all settings: companion.example.yaml\n")
	} else if err != nil {
		return err
	}
	old := defaults()
	if err := yaml.Unmarshal(text, old); err != nil {
		return err
	}
	set := []configfile.Setting{{Key: "hub", Value: u.Hub}}
	// Only what differs: a value left out of the file stays left out.
	if on := old.Notify == nil || *old.Notify; on != u.Notify {
		set = append(set, configfile.Setting{Key: "notify", Value: u.Notify})
	}
	seconds := func(key string, was, unset time.Duration, now float64) {
		if was == 0 {
			was = unset
		}
		if d := time.Duration(now * float64(time.Second)); d != was {
			set = append(set, configfile.Setting{Key: key, Value: d.String()})
		}
	}
	seconds("poll", old.Poll, 2*time.Second, u.PollSeconds)
	seconds("interval", old.Interval, 30*time.Second, u.Interval)
	if strings.Join(old.Ignore, "\n") != strings.Join(u.Ignore, "\n") {
		if u.Ignore == nil {
			u.Ignore = []string{} // nobody, not the default
		}
		set = append(set, configfile.Setting{Key: "ignore", Value: u.Ignore})
	}
	if len(u.OnStatus) > 0 {
		set = append(set, configfile.Setting{Key: "on_status", Value: u.OnStatus})
	} else {
		set = append(set, configfile.Setting{Key: "on_status"})
	}
	tokenFile := ""
	if u.Token != "" {
		// A new token goes to the token file, out of the config.
		set = append(set, configfile.Setting{Key: "token"})
		tokenFile = old.TokenFile
		if tokenFile == "" {
			tokenFile = filepath.Join(filepath.Dir(b.path), "token")
			set = append(set, configfile.Setting{Key: "token_file", Value: tokenFile})
		}
	}
	out, err := configfile.Apply(text, set)
	if err != nil {
		return err
	}
	if tokenFile != "" {
		if err := configfile.Write(expandHome(tokenFile), []byte(u.Token+"\n")); err != nil {
			return err
		}
	}
	return configfile.Write(b.path, out)
}

// testHub asks a hub for the light, with the saved token if none is given.
func (b *uiBackend) testHub(ctx context.Context, hub, token string) (any, error) {
	hub = strings.TrimRight(strings.TrimSpace(hub), "/")
	if err := checkHubURL(hub); err != nil {
		return nil, err
	}
	token = strings.TrimSpace(token)
	if token == "" {
		cfg, err := load(b.path)
		if err != nil {
			return nil, err
		}
		if hub != strings.TrimRight(cfg.Hub, "/") {
			return nil, uiError("ui.own_token") // don't show the saved one around
		}
		token = cfg.Token
	}
	ctx, cancel := context.WithTimeout(ctx, 10*time.Second)
	defer cancel()
	st, err := (&hubclient.Client{URL: hub, Token: token}).Status(ctx)
	if err != nil {
		return nil, hubError(err)
	}
	return stateView(st), nil
}

type uiService struct {
	Managed   bool `json:"managed"` // false: the window works on another config than the service
	Installed bool `json:"installed"`
	Active    bool `json:"active"`
	Enabled   bool `json:"enabled"`
}

func (b *uiBackend) service(ctx context.Context, action string) (any, error) {
	if action != "" {
		if !b.managed {
			return nil, uiError("ui.other_config")
		}
		args := map[string][]string{
			"restart": {"restart"}, "enable": {"enable", "--now"}, "disable": {"disable", "--now"},
		}[action]
		if args == nil {
			return nil, fmt.Errorf("unknown action %q", action)
		}
		if _, err := b.systemd(ctx, "systemctl", append(append([]string{"--user"}, args...), serviceUnit)...); err != nil {
			return nil, err
		}
	}
	out, err := b.systemd(ctx, "systemctl", "--user", "show", "-p", "LoadState,ActiveState,UnitFileState", serviceUnit)
	if err != nil {
		return nil, err
	}
	has := func(line string) bool { return strings.Contains("\n"+out, "\n"+line+"\n") }
	return uiService{
		Managed: b.managed, Installed: has("LoadState=loaded"), Active: has("ActiveState=active"),
		Enabled: has("UnitFileState=enabled"),
	}, nil
}
