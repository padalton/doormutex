package main

import (
	"log/slog"
	"path/filepath"
	"strings"
	"testing"

	"github.com/padalton/doormutex/companion/internal/micapps"
	"github.com/padalton/doormutex/companion/internal/pipewire"
)

func TestAppsCmd(t *testing.T) {
	dir := t.TempDir()
	s := &micapps.Store{HistoryFile: filepath.Join(dir, "h.json"), IgnoreFile: filepath.Join(dir, "i.txt")}
	run := func(args ...string) string {
		t.Helper()
		var out strings.Builder
		if err := appsCmd(s, args, &out); err != nil {
			t.Fatalf("%q: %v", args, err)
		}
		return out.String()
	}
	line := func(app string) string {
		t.Helper()
		for l := range strings.Lines(run()) {
			if strings.HasSuffix(l, "  "+app+"\n") {
				return strings.Join(strings.Fields(l), " ")
			}
		}
		t.Fatalf("%s is not in the list:\n%s", app, run())
		return ""
	}

	if out := run(); !strings.Contains(out, "No app") {
		t.Errorf("empty list: %q", out)
	}
	for _, app := range []string{"Firefox (firefox)", "WEBRTC VoiceEngine (Discord)", "Element (electron)"} {
		if err := s.Record([]string{app}); err != nil {
			t.Fatal(err)
		}
	}
	if l := line("Element (electron)"); !strings.HasPrefix(l, "1 ") || !strings.Contains(l, " red ") {
		t.Errorf("%q", l)
	}
	run("ignore", "1")
	run("ignore", "discord") // the program's name is enough
	run("ignore", "Some", "Game")
	if !strings.Contains(run("ignore", "2"), "already") {
		t.Error("an app that is covered was added again")
	}
	for app, state := range map[string]string{
		"Element (electron)": " ignored ", "WEBRTC VoiceEngine (Discord)": " ignored ",
		"Firefox (firefox)": " red ", "Some Game": " ignored ",
	} {
		if l := line(app); !strings.Contains(l, state) {
			t.Errorf("%q, want%q", l, state)
		}
	}
	if n := strings.Count(run(), "\n"); n != 4 {
		t.Errorf("%d lines:\n%s", n, run())
	}
	run("allow", "2") // removes the entry "discord"
	if l := line("WEBRTC VoiceEngine (Discord)"); !strings.Contains(l, " red ") {
		t.Errorf("%q", l)
	}
	for _, bad := range [][]string{{"ignore"}, {"ignore", "9"}, {"ignore", "0"}, {"ignore", "# x"}, {"allow", "Firefox"}, {"drop", "1"}} {
		if err := appsCmd(s, bad, &strings.Builder{}); err == nil {
			t.Errorf("%q is accepted", bad)
		}
	}
}

// The microphone's list leaves the camera alone, and an ignored app stays in
// the history.
func TestMicrophoneIgnoreList(t *testing.T) {
	dir := t.TempDir()
	mic := &micapps.Store{HistoryFile: filepath.Join(dir, "h.json"), IgnoreFile: filepath.Join(dir, "i.txt")}
	s := &sampler{ignore: []string{"easyeffects"}, mic: mic, record: true, log: slog.New(slog.DiscardHandler)}
	streams := []pipewire.Stream{
		{Class: pipewire.AudioCapture, State: "running", App: "Element", Binary: "electron"},
		{Class: pipewire.AudioCapture, State: "running", App: "EasyEffects", Binary: "easyeffects"},
		{Class: pipewire.VideoCapture, State: "running", App: "Element", Binary: "electron"},
	}
	if on, apps := s.microphone(streams); !on || len(apps) != 1 || apps[0] != "Element" {
		t.Fatalf("before: %v %v", on, apps)
	}
	if err := appsCmd(mic, []string{"ignore", "1"}, &strings.Builder{}); err != nil {
		t.Fatal(err)
	}
	if on, apps := s.microphone(streams); on { // at once, without a restart
		t.Errorf("ignored: %v %v", on, apps)
	}
	if on, _ := pipewire.Active(streams, pipewire.VideoCapture, s.ignore); !on {
		t.Error("the camera no longer counts")
	}
	if uses, err := mic.History(); err != nil || len(uses) != 1 || uses[0].Name != "Element (electron)" {
		t.Errorf("history = %v, %v", uses, err)
	}
}
