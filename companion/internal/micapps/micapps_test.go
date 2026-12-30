package micapps

import (
	"fmt"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"testing"
	"time"
)

func newStore(t *testing.T) *Store {
	t.Helper()
	dir := t.TempDir()
	now := time.Date(2026, 12, 30, 18, 0, 0, 0, time.UTC)
	return &Store{
		HistoryFile: filepath.Join(dir, "state", "apps.json"), IgnoreFile: filepath.Join(dir, "config", "ignore.txt"),
		Now: func() time.Time { now = now.Add(time.Minute); return now },
	}
}

func names(t *testing.T, s *Store) string {
	t.Helper()
	uses, err := s.History()
	if err != nil {
		t.Fatal(err)
	}
	var out []string
	for _, u := range uses {
		out = append(out, u.Name)
	}
	return strings.Join(out, ",")
}

func record(t *testing.T, s *Store, apps ...string) {
	t.Helper()
	if err := s.Record(apps); err != nil {
		t.Fatal(err)
	}
}

func TestHistory(t *testing.T) {
	s := newStore(t)
	if got := names(t, s); got != "" {
		t.Errorf("history before the first use: %q", got)
	}
	record(t, s, "A")
	first, _ := s.History()
	record(t, s, "A") // still in use: no new entry, no new time
	if again, _ := s.History(); !again[0].Last.Equal(first[0].Last) {
		t.Error("a running use was noted again")
	}
	record(t, s, "A", "B")
	record(t, s)
	record(t, s, "A") // began again
	if got := names(t, s); got != "A,B" {
		t.Errorf("history = %q, want the latest first", got)
	}
	for i := range 30 {
		record(t, s, fmt.Sprint(i))
	}
	if uses, _ := s.History(); len(uses) != keep || uses[0].Name != "29" {
		t.Errorf("%d entries, first %q", len(uses), uses[0].Name)
	}
	// A damaged file: an error for the reader, a fresh start for Record.
	if err := os.WriteFile(s.HistoryFile, []byte("{"), 0o600); err != nil {
		t.Fatal(err)
	}
	if _, err := s.History(); err == nil {
		t.Error("damaged history read")
	}
	record(t, s, "C")
	if got := names(t, s); got != "C" {
		t.Errorf("history = %q", got)
	}
}

func TestIgnoreList(t *testing.T) {
	s := newStore(t)
	want := func(apps ...string) {
		t.Helper()
		got, err := s.Ignored()
		if err != nil || !slices.Equal(got, apps) {
			t.Errorf("ignored = %q (%v), want %q", got, err, apps)
		}
	}
	change := func(f func(string) (bool, error), name string, changed bool) {
		t.Helper()
		if got, err := f(name); err != nil || got != changed {
			t.Errorf("%s: %v %v, want %v", name, got, err, changed)
		}
	}
	want()
	change(s.Ignore, "Element (electron)", true)
	change(s.Ignore, "element (ELECTRON)", false)
	change(s.Ignore, "Discord", true)
	want("Element (electron)", "Discord")

	// Comments and lines added by hand survive.
	b, err := os.ReadFile(s.IgnoreFile)
	if err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(s.IgnoreFile, append(b, "\n# mine\n  Game  "...), 0o600); err != nil {
		t.Fatal(err)
	}
	change(s.Allow, "discord", true)
	change(s.Allow, "discord", false)
	change(s.Allow, "# mine", false)
	want("Element (electron)", "Game")
	if b, _ = os.ReadFile(s.IgnoreFile); !strings.HasPrefix(string(b), header) || !strings.Contains(string(b), "\n# mine\n") {
		t.Errorf("file:\n%s", b)
	}

	// Unreadable: the last list stays in force.
	if err := os.Remove(s.IgnoreFile); err != nil {
		t.Fatal(err)
	}
	if err := os.Mkdir(s.IgnoreFile, 0o700); err != nil {
		t.Fatal(err)
	}
	if got, err := s.Ignored(); err == nil || len(got) != 2 {
		t.Errorf("unreadable list: %q, %v", got, err)
	}
}
