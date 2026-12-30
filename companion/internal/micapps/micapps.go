// Package micapps keeps two small local files: which apps used the
// microphone lately, and which of them don't make the light red. Neither
// is sent anywhere.
package micapps

import (
	"encoding/json"
	"errors"
	"io/fs"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"time"
)

const (
	keep   = 20 // apps in the history
	header = "# Apps whose microphone use does not make the light red, one per line.\n" +
		"# Written by \"doormutex-companion apps ignore\"; the camera still counts.\n"
)

// Use is an app's latest use of the microphone.
type Use struct {
	Name string    `json:"name"` // pipewire.Stream.Label
	Last time.Time `json:"last"` // when it began
}

// Store reads and writes both files. It is not safe for concurrent use.
type Store struct {
	HistoryFile string
	IgnoreFile  string
	Now         func() time.Time // nil: time.Now

	active  []string // apps that used it at the last Record
	ignored []string // the last list that could be read
}

// History returns the apps that used the microphone, latest first.
func (s *Store) History() ([]Use, error) {
	b, err := os.ReadFile(s.HistoryFile)
	if errors.Is(err, fs.ErrNotExist) {
		return nil, nil
	}
	if err != nil {
		return nil, err
	}
	var uses []Use
	if err := json.Unmarshal(b, &uses); err != nil {
		return nil, err
	}
	return uses, nil
}

// Record takes the apps that use the microphone now and notes those that
// have just begun. It writes only then, not at every sample.
func (s *Store) Record(names []string) error {
	var begun []string
	for _, n := range names {
		if !slices.Contains(s.active, n) {
			begun = append(begun, n)
		}
	}
	s.active = slices.Clone(names)
	if len(begun) == 0 {
		return nil
	}
	uses, err := s.History()
	if err != nil {
		uses = nil // a damaged history is not worth keeping
	}
	now := time.Now
	if s.Now != nil {
		now = s.Now
	}
	for _, n := range begun {
		uses = slices.DeleteFunc(uses, func(u Use) bool { return u.Name == n })
		uses = slices.Insert(uses, 0, Use{Name: n, Last: now().Truncate(time.Second)})
	}
	b, err := json.MarshalIndent(uses[:min(len(uses), keep)], "", "  ")
	if err != nil {
		return err
	}
	return write(s.HistoryFile, append(b, '\n'))
}

// Ignored returns the ignored apps. It reads the file each time, so a
// change counts at once; if that fails, the last list stays in force.
func (s *Store) Ignored() ([]string, error) {
	lines, err := s.lines()
	if err != nil {
		return s.ignored, err
	}
	var out []string
	for _, l := range lines {
		if n := entry(l); n != "" {
			out = append(out, n)
		}
	}
	s.ignored = out
	return out, nil
}

// Ignore adds an app; it reports whether it was new.
func (s *Store) Ignore(name string) (bool, error) {
	names, err := s.Ignored()
	if err != nil {
		return false, err
	}
	if slices.ContainsFunc(names, func(n string) bool { return strings.EqualFold(n, name) }) {
		return false, nil
	}
	lines, err := s.lines()
	if err != nil {
		return false, err
	}
	return true, s.writeLines(append(lines, name))
}

// Allow removes an app; it reports whether it was in the list.
func (s *Store) Allow(name string) (bool, error) {
	lines, err := s.lines()
	if err != nil {
		return false, err
	}
	rest := slices.DeleteFunc(slices.Clone(lines), func(l string) bool { return entry(l) != "" && strings.EqualFold(entry(l), name) })
	if len(rest) == len(lines) {
		return false, nil
	}
	return true, s.writeLines(rest)
}

func (s *Store) lines() ([]string, error) {
	b, err := os.ReadFile(s.IgnoreFile)
	if errors.Is(err, fs.ErrNotExist) {
		b = []byte(header)
	} else if err != nil {
		return nil, err
	}
	text := strings.TrimRight(string(b), "\n")
	if text == "" {
		return nil, nil
	}
	return strings.Split(text, "\n"), nil
}

func (s *Store) writeLines(lines []string) error {
	return write(s.IgnoreFile, []byte(strings.Join(lines, "\n")+"\n"))
}

// entry is the app in a line, "" for comments and empty lines.
func entry(line string) string {
	line = strings.TrimSpace(line)
	if strings.HasPrefix(line, "#") {
		return ""
	}
	return line
}

// write replaces the file in one step, so a reader never sees half of it.
func write(path string, b []byte) error {
	dir := filepath.Dir(path)
	if err := os.MkdirAll(dir, 0o700); err != nil {
		return err
	}
	f, err := os.CreateTemp(dir, ".micapps-*") // 0600
	if err != nil {
		return err
	}
	defer func() { _ = os.Remove(f.Name()) }() // gone already if all went well
	_, err = f.Write(b)
	if err = errors.Join(err, f.Close()); err != nil {
		return err
	}
	return os.Rename(f.Name(), path)
}
