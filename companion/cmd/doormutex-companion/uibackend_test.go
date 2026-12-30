package main

import (
	"bufio"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"log/slog"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"sync"
	"testing"
	"time"

	"github.com/padalton/doormutex/companion/internal/micapps"
)

const testToken = "very-secret-token"

// window is the other end of the backend, like the Electron part.
type window struct {
	t     *testing.T
	in    io.WriteCloser
	lines chan map[string]any
	id    int
	early []map[string]any // came while something else was waited for
	seen  *strings.Builder // everything the backend ever wrote
}

type recordRunner struct {
	mu   sync.Mutex
	runs [][]string
	err  error
}

func (r *recordRunner) Run(_ context.Context, argv []string) error {
	r.mu.Lock()
	defer r.mu.Unlock()
	r.runs = append(r.runs, argv)
	return r.err
}

func startBackend(t *testing.T, b *uiBackend) *window {
	t.Helper()
	inR, inW := io.Pipe()
	outR, outW := io.Pipe()
	w := &window{t: t, in: inW, lines: make(chan map[string]any, 100), seen: &strings.Builder{}}
	go func() {
		sc := bufio.NewScanner(outR)
		for sc.Scan() {
			w.seen.WriteString(sc.Text() + "\n")
			var m map[string]any
			if err := json.Unmarshal(sc.Bytes(), &m); err != nil {
				t.Errorf("no JSON: %s", sc.Text())
			}
			w.lines <- m
		}
		close(w.lines)
	}()
	done := make(chan error)
	go func() { done <- b.serve(context.Background(), inR, outW); _ = outW.Close() }()
	t.Cleanup(func() {
		_ = inW.Close()
		if err := <-done; err != nil {
			t.Error(err)
		}
		for range w.lines { // until the reader is through
		}
		if strings.Contains(w.seen.String(), testToken) {
			t.Error("the token went to the window")
		}
	})
	return w
}

func (w *window) wait(what string, ok func(map[string]any) bool) map[string]any {
	w.t.Helper()
	if i := slices.IndexFunc(w.early, ok); i >= 0 {
		m := w.early[i]
		w.early = slices.Delete(w.early, i, i+1)
		return m
	}
	timeout := time.After(5 * time.Second)
	for {
		select {
		case m := <-w.lines:
			if ok(m) {
				return m
			}
			w.early = append(w.early, m) // an event may overtake an answer
		case <-timeout:
			w.t.Fatalf("timeout waiting for %s", what)
		}
	}
}

func (w *window) event(name string) map[string]any {
	w.t.Helper()
	return w.wait(name, func(m map[string]any) bool { return m["event"] == name })
}

func (w *window) try(method string, params any) (any, string) {
	w.t.Helper()
	w.id++
	b, _ := json.Marshal(map[string]any{"id": w.id, "method": method, "params": params})
	if _, err := w.in.Write(append(b, '\n')); err != nil {
		w.t.Fatal(err)
	}
	m := w.wait(method, func(m map[string]any) bool { return m["id"] == float64(w.id) })
	e, _ := m["error"].(string)
	return m["result"], e
}

func (w *window) call(method string, params any) any {
	w.t.Helper()
	res, e := w.try(method, params)
	if e != "" {
		w.t.Fatalf("%s: %s", method, e)
	}
	return res
}

func testHubServer(t *testing.T) *httptest.Server {
	t.Helper()
	state := `{"status":"free","light":"green","reason":"default"}`
	s := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.Header.Get("Authorization") != "Bearer "+testToken {
			http.Error(w, `{"error":"no"}`, http.StatusUnauthorized)
			return
		}
		switch r.Method + " " + r.URL.Path {
		case "GET /api/v1/events":
			_, _ = fmt.Fprintf(w, "event: state\ndata: %s\n\n", state)
			w.(http.Flusher).Flush()
			<-r.Context().Done()
		case "GET /api/v1/status":
			_, _ = io.WriteString(w, state)
		case "PUT /api/v1/override":
			_, _ = io.WriteString(w, `{"status":"dnd","light":"red","reason":"override"}`)
		case "GET /api/v1/calendar":
			_, _ = io.WriteString(w, `{"accounts":[{"name":"private","connected":true}]}`)
		default:
			http.NotFound(w, r)
		}
	}))
	t.Cleanup(s.Close)
	return s
}

func testBackend(t *testing.T, config string) *uiBackend {
	t.Helper()
	t.Setenv("DOORMUTEX_TOKEN", "")
	dir := t.TempDir()
	b := &uiBackend{path: filepath.Join(dir, "companion.yaml"), runner: &recordRunner{}}
	b.mic = &micapps.Store{HistoryFile: filepath.Join(dir, "h.json"), IgnoreFile: filepath.Join(dir, "i.txt")}
	b.sampler = &sampler{mic: b.mic}
	b.systemd = func(context.Context, string, ...string) (string, error) {
		return "LoadState=loaded\nActiveState=active\nUnitFileState=disabled\n", nil
	}
	if config != "" {
		if err := os.WriteFile(b.path, []byte(config), 0o600); err != nil {
			t.Fatal(err)
		}
	}
	return b
}

func TestUIFirstSetup(t *testing.T) {
	hub := testHubServer(t)
	b := testBackend(t, "")
	w := startBackend(t, b)
	w.event("offline") // no config yet
	c := w.call("config", nil).(map[string]any)
	if c["exists"] != false || c["token_set"] != false || c["poll"] != 2.0 {
		t.Errorf("config = %v", c)
	}
	if _, e := w.try("hub.test", map[string]any{"hub": hub.URL, "token": "wrong"}); !strings.Contains(e, "does not accept this token") {
		t.Errorf("wrong token: %q", e)
	}
	w.call("hub.test", map[string]any{"hub": hub.URL + "/", "token": testToken})

	c["hub"], c["token"] = hub.URL+"/", testToken
	c = w.call("config.save", c).(map[string]any)
	if c["exists"] != true || c["token_set"] != true || c["problem"] != nil || c["token"] != nil {
		t.Errorf("after saving: %v", c)
	}
	if st := w.event("state")["data"].(map[string]any); st["light"] != "green" || st["summary"] == "" {
		t.Errorf("state = %v", st)
	}
	text, _ := os.ReadFile(b.path)
	if strings.Contains(string(text), testToken) || !strings.Contains(string(text), "hub: "+hub.URL+"\n") {
		t.Errorf("config file:\n%s", text)
	}
	if fi, err := os.Stat(filepath.Join(filepath.Dir(b.path), "token")); err != nil || fi.Mode().Perm() != 0o600 {
		t.Errorf("token file: %v %v", fi, err)
	}
	// The saved token goes to the saved hub only.
	if _, e := w.try("hub.test", map[string]any{"hub": "http://elsewhere.invalid"}); !strings.Contains(e, "own token") {
		t.Errorf("token for another hub: %q", e)
	}
	w.call("hub.test", map[string]any{"hub": hub.URL})
}

func TestUISettings(t *testing.T) {
	hub := testHubServer(t)
	text := "# mine\nhub: " + hub.URL + "\ntoken: " + testToken + " # inline\nnotify: true # yes\non_status:\n  dnd: [lights, red]\n"
	b := testBackend(t, text)
	w := startBackend(t, b)
	c := w.call("config", nil).(map[string]any)
	w.call("config.save", c)
	if got, _ := os.ReadFile(b.path); string(got) != text {
		t.Errorf("saving without a change changed the file:\n%s", got)
	}
	c["notify"], c["interval"], c["ignore"] = false, 20, []string{}
	c["on_status"] = map[string][]string{"default": {"lights", "two words"}}
	c = w.call("config.save", c).(map[string]any)
	got, _ := os.ReadFile(b.path)
	for _, want := range []string{"# mine\n", "notify: false # yes\n", "interval: 20s\n", "ignore: []\n", "default: [lights, two words]"} {
		if !strings.Contains(string(got), want) {
			t.Errorf("%q is missing in:\n%s", want, got)
		}
	}
	if c["notify"] != false || c["interval"] != 20.0 {
		t.Errorf("config = %v", c)
	}
	for key, bad := range map[string]any{
		"hub": "hub.lan", "poll": 0, "interval": 90, "on_status": map[string][]string{"red": {"x"}},
	} {
		was := c[key]
		c[key] = bad
		if _, e := w.try("config.save", c); e == "" {
			t.Errorf("%s: %v is accepted", key, bad)
		}
		c[key] = was
	}
	if after, _ := os.ReadFile(b.path); string(after) != string(got) {
		t.Error("a refused change was written")
	}
	// A new token moves out of the config.
	c["token"] = testToken
	w.call("config.save", c)
	if got, _ := os.ReadFile(b.path); strings.Contains(string(got), testToken) {
		t.Errorf("the token is still in the config:\n%s", got)
	}
}

func TestUIActions(t *testing.T) {
	hub := testHubServer(t)
	b := testBackend(t, "hub: "+hub.URL+"\ntoken: "+testToken+"\n")
	w := startBackend(t, b)
	if st := w.call("set", map[string]any{"args": []string{"red", "30m"}}).(map[string]any); st["light"] != "red" {
		t.Errorf("set: %v", st)
	}
	if _, e := w.try("set", map[string]any{"args": []string{"pink"}}); e == "" {
		t.Error("pink is accepted")
	}
	if acc := w.call("google.accounts", nil).([]any); len(acc) != 1 {
		t.Errorf("accounts = %v", acc)
	}

	if err := b.mic.Record([]string{"Element (electron)"}); err != nil {
		t.Fatal(err)
	}
	list := w.call("apps.set", map[string]any{"name": "Element (electron)", "ignored": true}).([]any)
	if a := list[0].(map[string]any); a["ignored"] != true || a["last"] == nil {
		t.Errorf("apps = %v", list)
	}
	if list = w.call("apps.set", map[string]any{"name": "Element (electron)"}).([]any); list[0].(map[string]any)["ignored"] != false {
		t.Errorf("apps = %v", list)
	}

	r := b.runner.(*recordRunner)
	w.call("command.run", map[string]any{"args": []string{"lights", "red"}})
	r.mu.Lock()
	if len(r.runs) != 1 || !slices.Equal(r.runs[0], []string{"lights", "red"}) {
		t.Errorf("runs = %q", r.runs)
	}
	r.err = errors.New("no such device")
	r.mu.Unlock()
	if _, e := w.try("command.run", map[string]any{"args": []string{"lights"}}); e != "no such device" {
		t.Errorf("error = %q", e)
	}

	s := w.call("service", nil).(map[string]any)
	if s["active"] != true || s["enabled"] != false || s["installed"] != true {
		t.Errorf("service = %v", s)
	}
	if _, e := w.try("service", map[string]any{"action": "restart"}); e == "" {
		t.Error("restarted the service of another config")
	}
	b.managed = true
	w.call("service", map[string]any{"action": "restart"})
	for _, bad := range []string{"mask", "--help"} {
		if _, e := w.try("service", map[string]any{"action": bad}); e == "" {
			t.Errorf("%s is accepted", bad)
		}
	}
	if _, e := w.try("nonsense", nil); e == "" {
		t.Error("unknown method is accepted")
	}
}

// A recording is noted although the window never asks for the live state: it
// shows another page or is hidden behind the recording app.
func TestUIBackendRecordsWithoutBeingAsked(t *testing.T) {
	for _, record := range []bool{true, false} {
		dir := t.TempDir()
		dump := `[{"id":1,"type":"PipeWire:Interface:Node","info":{"state":"running","props":{` +
			`"media.class":"Stream/Input/Audio","application.name":"Element","application.process.binary":"electron"}}}]`
		script := "#!/bin/sh\necho '" + dump + "'\n"
		if err := os.WriteFile(filepath.Join(dir, "pw-dump"), []byte(script), 0o700); err != nil { // #nosec G306 -- a program
			t.Fatal(err)
		}
		t.Setenv("PATH", dir)
		mic := &micapps.Store{HistoryFile: filepath.Join(dir, "history.json"), IgnoreFile: filepath.Join(dir, "ignore.txt")}
		startBackend(t, &uiBackend{
			path: filepath.Join(dir, "companion.yaml"), mic: mic,
			sampler: &sampler{mic: mic, log: slog.New(slog.DiscardHandler), record: record},
		})
		var uses []micapps.Use
		for end := time.Now().Add(3 * time.Second); len(uses) == 0 && time.Now().Before(end); time.Sleep(20 * time.Millisecond) {
			uses, _ = mic.History()
			if !record && time.Until(end) < 2700*time.Millisecond {
				break
			}
		}
		if got := len(uses) == 1 && uses[0].Name == "Element (electron)"; got != record {
			t.Errorf("record %v: history = %+v", record, uses)
		}
	}
}
