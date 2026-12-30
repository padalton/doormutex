// Command doormutex-companion runs on the desktop and tells the doormutex
// hub whether the microphone or camera is in use and whether the screen is
// locked. It signs off before suspend and shutdown and shows a
// notification on every change of the traffic light.
//
//	doormutex-companion [run] [-config path]   run (default; e.g. as a systemd user service)
//	doormutex-companion check [-config path]   print what it detects once and test the hub connection
//	doormutex-companion google login ACCOUNT    sign a Google account of the hub profile in (browser on this desktop)
//	doormutex-companion set LIGHT [UNTIL]       set the light by hand, e.g. "set red 30m", "set auto" (shortcuts, Stream Deck)
//	doormutex-companion status                  print the current state
//	doormutex-companion pomodoro 25|50|stop     start or stop a pomodoro
//	doormutex-companion apps [ignore|allow APP] apps that used the microphone; which of them don't count
package main

import (
	"context"
	"errors"
	"flag"
	"fmt"
	"io"
	"log/slog"
	"maps"
	"os"
	"os/exec"
	"os/signal"
	"path/filepath"
	"slices"
	"strings"
	"syscall"
	"time"

	"gopkg.in/yaml.v3"

	"github.com/padalton/doormutex/companion/internal/agent"
	"github.com/padalton/doormutex/companion/internal/camera"
	"github.com/padalton/doormutex/companion/internal/desktop"
	"github.com/padalton/doormutex/companion/internal/googlelogin"
	"github.com/padalton/doormutex/companion/internal/hubclient"
	"github.com/padalton/doormutex/companion/internal/i18n"
	"github.com/padalton/doormutex/companion/internal/micapps"
	"github.com/padalton/doormutex/companion/internal/pipewire"
)

var version = "dev"

// Config mirrors companion.example.yaml.
type Config struct {
	Hub       string        `yaml:"hub"`        // e.g. http://hub.lan:8080
	Token     string        `yaml:"token"`      // or token_file, or DOORMUTEX_TOKEN
	TokenFile string        `yaml:"token_file"` // e.g. ~/.config/doormutex/token
	Ignore    []string      `yaml:"ignore"`     // apps that never count (binary or app name)
	Notify    *bool         `yaml:"notify"`     // desktop notifications (default on)
	Poll      time.Duration `yaml:"poll"`
	Interval  time.Duration `yaml:"interval"`
	OnStatus  onStatus      `yaml:"on_status"` // status (or default) → command, started without a shell
}

type onStatus map[string][]string

// validate finds what would otherwise only show as a command that never runs.
func (o onStatus) validate() error {
	for _, key := range slices.Sorted(maps.Keys(o)) {
		switch key {
		case "free", "working", "dnd", "away", agent.DefaultCommand:
		default:
			return fmt.Errorf("on_status: unknown key %q (want free, working, dnd, away or default)", key)
		}
		if cmd := o[key]; len(cmd) == 0 || cmd[0] == "" {
			return fmt.Errorf("on_status: %s has no command (want a list, e.g. [program, argument])", key)
		}
	}
	return nil
}

// describe says for every command whether its program is found; it runs nothing.
func (o onStatus) describe(w io.Writer) {
	for _, key := range slices.Sorted(maps.Keys(o)) {
		if path, err := exec.LookPath(o[key][0]); err != nil {
			_, _ = fmt.Fprintf(w, "on_status:  %s – program not found: %v\n", key, err)
		} else {
			_, _ = fmt.Fprintf(w, "on_status:  %s – %s\n", key, path)
		}
	}
}

func main() {
	agent.Texts = i18n.FromEnv()
	args := os.Args[1:]
	cmd := "run"
	if len(args) > 0 && !strings.HasPrefix(args[0], "-") {
		cmd, args = args[0], args[1:]
	}
	fs := flag.NewFlagSet(cmd, flag.ExitOnError)
	cfgPath := fs.String("config", defaultConfig(), "config file")
	_ = fs.Parse(args)
	var err error
	switch cmd {
	case "run":
		err = run(*cfgPath)
	case "check":
		err = check(*cfgPath)
	case "google":
		err = googleCmd(*cfgPath, fs.Args())
	case "set":
		err = setCmd(*cfgPath, fs.Args())
	case "status":
		err = statusCmd(*cfgPath)
	case "pomodoro":
		err = pomodoroCmd(*cfgPath, fs.Args())
	case "apps":
		var s *micapps.Store
		if s, err = micStore(*cfgPath); err == nil {
			err = appsCmd(s, fs.Args(), os.Stdout)
		}
	case "ui-backend": // for the desktop window
		err = uiBackendCmd(*cfgPath)
	case "version":
		fmt.Println(version)
	default:
		err = fmt.Errorf("unknown command %q (want run, check, google, set, status, pomodoro, apps, version)", cmd)
	}
	if err != nil {
		fmt.Fprintln(os.Stderr, "doormutex-companion:", err)
		os.Exit(1)
	}
}

func defaultConfig() string {
	dir, err := os.UserConfigDir()
	if err != nil {
		return "companion.yaml"
	}
	return filepath.Join(dir, "doormutex", "companion.yaml")
}

func defaults() *Config {
	return &Config{Ignore: []string{"easyeffects", "pavucontrol", "pwvucontrol", "plasmashell"}}
}

// readConfig reads the file as it is; load also resolves the token and
// checks that everything needed is there.
func readConfig(path string) (*Config, error) {
	c := defaults()
	b, err := os.ReadFile(path)
	if err != nil {
		return nil, fmt.Errorf("config: %w (see companion.example.yaml)", err)
	}
	if err := yaml.Unmarshal(b, c); err != nil {
		return nil, fmt.Errorf("config %s: %w", path, err)
	}
	if err := c.OnStatus.validate(); err != nil {
		return nil, fmt.Errorf("config %s: %w", path, err)
	}
	return c, nil
}

func expandHome(p string) string {
	if rest, ok := strings.CutPrefix(p, "~/"); ok {
		home, _ := os.UserHomeDir()
		return filepath.Join(home, rest)
	}
	return p
}

func load(path string) (*Config, error) {
	c, err := readConfig(path)
	if err != nil {
		return nil, err
	}
	if v := os.Getenv("DOORMUTEX_TOKEN"); v != "" {
		c.Token = v
	}
	if c.Token == "" && c.TokenFile != "" {
		t, err := os.ReadFile(expandHome(c.TokenFile))
		if err != nil {
			return nil, fmt.Errorf("token_file: %w", err)
		}
		c.Token = strings.TrimSpace(string(t))
	}
	if c.Hub == "" || c.Token == "" {
		return nil, errors.New("config: hub and a token (token, token_file or DOORMUTEX_TOKEN) are required")
	}
	return c, nil
}

// sampler reads PipeWire, /proc and logind.
type sampler struct {
	ignore []string
	mic    *micapps.Store // apps whose microphone doesn't count, and the history
	record bool           // note who uses the microphone
	log    *slog.Logger
	lock   *desktop.Logind // nil: lock unknown → unlocked
}

func (s *sampler) Sample(ctx context.Context) (hubclient.Report, error) {
	streams, err := pipewire.Dump(ctx)
	if err != nil {
		return hubclient.Report{}, err
	}
	return s.report(streams)
}

func (s *sampler) report(streams []pipewire.Stream) (r hubclient.Report, err error) {
	r.Microphone.Active, r.Microphone.Apps = s.microphone(streams)
	camOn, camApps := pipewire.Active(streams, pipewire.VideoCapture, s.ignore)
	for _, a := range camera.Users("/proc", s.ignore) {
		camOn = true
		camApps = appendNew(camApps, a)
	}
	r.Camera.Active, r.Camera.Apps = camOn, camApps
	if s.lock != nil {
		if r.Locked, err = s.lock.Locked(); err != nil {
			return r, fmt.Errorf("lock state: %w", err)
		}
	}
	return r, nil
}

// microphone applies the microphone's own ignore list on top of the general
// one. Trouble with its files is logged and never stops the detection.
func (s *sampler) microphone(streams []pipewire.Stream) (bool, []string) {
	ignored, err := s.mic.Ignored()
	if err != nil {
		s.log.Warn("microphone ignore list", "err", err)
	}
	if s.record {
		var labels []string
		for _, st := range pipewire.Capturing(streams, pipewire.AudioCapture, s.ignore) {
			if l := st.Label(); !slices.Contains(labels, l) {
				labels = append(labels, l)
			}
		}
		if err := s.mic.Record(labels); err != nil {
			s.log.Warn("microphone history", "err", err)
		}
	}
	return pipewire.Active(streams, pipewire.AudioCapture, slices.Concat(s.ignore, ignored))
}

func appendNew(list []string, v string) []string {
	for _, x := range list {
		if strings.EqualFold(x, v) {
			return list
		}
	}
	return append(list, v)
}

func run(path string) error {
	log := slog.New(slog.NewTextHandler(os.Stderr, nil))
	cfg, err := load(path)
	if err != nil {
		return err
	}
	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer stop()

	mic, err := micStore(path)
	if err != nil {
		return err
	}
	s := &sampler{ignore: cfg.Ignore, mic: mic, record: true, log: log}
	var power chan agent.Power
	if l, err := desktop.NewLogind(); err != nil {
		log.Warn("logind unavailable: no lock detection, no goodbye before suspend", "err", err)
	} else {
		defer l.Close()
		s.lock = l
		events, err := l.Watch()
		if err != nil {
			log.Warn("logind: no goodbye before suspend/shutdown", "err", err)
		} else {
			power = make(chan agent.Power)
			go forward(ctx, l, events, power)
		}
	}
	a := &agent.Agent{
		Sampler: s, Hub: &hubclient.Client{URL: cfg.Hub, Token: cfg.Token}, Power: power,
		Poll: cfg.Poll, Interval: cfg.Interval, Log: log,
		Commands: cfg.OnStatus, Runner: agent.ExecRunner{},
	}
	if cfg.Notify == nil || *cfg.Notify {
		if n, err := desktop.NewNotifier(); err != nil {
			log.Warn("notifications unavailable", "err", err)
		} else {
			defer n.Close()
			a.Notifier = n
		}
	}
	log.Info("companion started", "version", version, "hub", cfg.Hub)
	return a.Run(ctx)
}

// forward turns logind events into agent events; the inhibitor is released
// after the goodbye and taken again after resume.
func forward(ctx context.Context, l *desktop.Logind, in <-chan desktop.Power, out chan<- agent.Power) {
	for ev := range in {
		var p agent.Power
		switch ev {
		case desktop.Suspend:
			p = agent.Power{Kind: "suspend", Ack: l.Release}
		case desktop.Shutdown:
			p = agent.Power{Kind: "shutdown", Ack: l.Release}
		case desktop.Resume:
			_ = l.Inhibit()
			p = agent.Power{Kind: "resume"}
		}
		select {
		case out <- p:
		case <-ctx.Done():
			return
		}
	}
}

func check(path string) error {
	cfg, err := load(path)
	if err != nil {
		return err
	}
	ctx, cancel := context.WithTimeout(context.Background(), 10*time.Second)
	defer cancel()
	mic, err := micStore(path)
	if err != nil {
		return err
	}
	s := &sampler{ignore: cfg.Ignore, mic: mic, log: slog.Default()}
	if l, err := desktop.NewLogind(); err != nil {
		fmt.Println("lock:       unknown –", err)
	} else {
		defer l.Close()
		s.lock = l
	}
	r, err := s.Sample(ctx)
	if err != nil {
		return err
	}
	fmt.Printf("microphone: %v %v\ncamera:     %v %v\nlocked:     %v\n", r.Microphone.Active, r.Microphone.Apps, r.Camera.Active, r.Camera.Apps, r.Locked)
	cfg.OnStatus.describe(os.Stdout)
	st, err := (&hubclient.Client{URL: cfg.Hub, Token: cfg.Token}).Heartbeat(ctx, r)
	if err != nil {
		return fmt.Errorf("hub: %w", err)
	}
	summary, body := agent.Describe(st)
	fmt.Printf("hub:        %s – %s\n", summary, body)
	return nil
}

// googleCmd signs a Google account of the token's profile in at the hub.
// The browser opens here, Google redirects to the companion's loopback
// port, and the hub exchanges the code – nothing to copy and paste.
func googleCmd(path string, args []string) error {
	if len(args) != 2 || args[0] != "login" {
		return errors.New("usage: doormutex-companion google login ACCOUNT (an account name from the hub profile's calendar.accounts, e.g. private)")
	}
	cfg, err := load(path)
	if err != nil {
		return err
	}
	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer stop()
	ctx, cancel := context.WithTimeout(ctx, 10*time.Minute)
	defer cancel()
	hub := &hubclient.Client{URL: cfg.Hub, Token: cfg.Token}
	tr := i18n.FromEnv()
	return googlelogin.Run(ctx, hub, args[1], nil, os.Stdout, googlelogin.Texts{
		Opening: tr.T("google.opening", "account", args[1]),
		Done:    tr.T("google.done", "account", args[1]),
		Page:    tr.T("google.page"),
		Failed:  tr.T("google.failed"),
	})
}
