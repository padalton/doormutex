package main

import (
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"time"

	"github.com/padalton/doormutex/companion/internal/micapps"
	"github.com/padalton/doormutex/companion/internal/pipewire"
)

const appsUsage = `usage: doormutex-companion apps                 list the apps that used the microphone lately
       doormutex-companion apps ignore APP      its microphone no longer makes the light red
       doormutex-companion apps allow APP       it counts again
  APP  the number or the name from the list`

// micStore: the ignore list lives next to the config, the history in the
// user's state directory.
func micStore(cfgPath string) (*micapps.Store, error) {
	state := os.Getenv("XDG_STATE_HOME")
	if state == "" {
		home, err := os.UserHomeDir()
		if err != nil {
			return nil, err
		}
		state = filepath.Join(home, ".local", "state")
	}
	return &micapps.Store{
		HistoryFile: filepath.Join(state, "doormutex", "microphone-apps.json"),
		IgnoreFile:  filepath.Join(filepath.Dir(cfgPath), "ignore-microphone.txt"),
	}, nil
}

// micApp is a line of the list.
type micApp struct {
	Name    string     `json:"name"`
	Last    *time.Time `json:"last"` // nil: ignored, but not used lately
	Ignored bool       `json:"ignored"`
}

// micAppList is the history, then ignored apps that are not in it.
func micAppList(s *micapps.Store) ([]micApp, error) {
	uses, err := s.History()
	if err != nil {
		return nil, fmt.Errorf("history: %w", err)
	}
	ignored, err := s.Ignored()
	if err != nil {
		return nil, fmt.Errorf("ignore list: %w", err)
	}
	list := make([]micApp, 0, len(uses)+len(ignored))
	covered := map[string]bool{} // an entry written by hand may have another spelling
	for _, u := range uses {
		e := pipewire.MatchLabel(u.Name, ignored)
		covered[e] = true
		list = append(list, micApp{Name: u.Name, Last: &u.Last, Ignored: e != ""})
	}
	for _, e := range ignored {
		if !covered[e] {
			list = append(list, micApp{Name: e, Ignored: true})
		}
	}
	return list, nil
}

func appsCmd(s *micapps.Store, args []string, w io.Writer) error {
	list, err := micAppList(s)
	if err != nil {
		return err
	}
	if len(args) == 0 {
		if len(list) == 0 {
			_, err := fmt.Fprintln(w, "No app has used the microphone since the companion keeps this list.")
			return err
		}
		for i, a := range list {
			when, state := "–", "red"
			if a.Last != nil {
				when = a.Last.Local().Format("2006-01-02 15:04")
			}
			if a.Ignored {
				state = "ignored"
			}
			if _, err := fmt.Fprintf(w, "%2d  %-16s  %-7s  %s\n", i+1, when, state, a.Name); err != nil {
				return err
			}
		}
		return nil
	}
	if len(args) < 2 {
		return errors.New(appsUsage)
	}
	name := strings.Join(args[1:], " ")
	if i, err := strconv.Atoi(strings.TrimSpace(name)); err == nil {
		if i < 1 || i > len(list) {
			return fmt.Errorf("no number %d in the list (see doormutex-companion apps)", i)
		}
		name = list[i-1].Name
	}
	return setMicApp(s, args[0], name, w)
}

// setMicApp does "ignore" and "allow".
func setMicApp(s *micapps.Store, verb, name string, w io.Writer) error {
	name = strings.TrimSpace(name)
	if name == "" || strings.HasPrefix(name, "#") || strings.ContainsAny(name, "\r\n") {
		return errors.New(appsUsage)
	}
	ignored, err := s.Ignored()
	if err != nil {
		return fmt.Errorf("ignore list: %w", err)
	}
	switch verb {
	case "ignore":
		if e := pipewire.MatchLabel(name, ignored); e != "" {
			_, err = fmt.Fprintf(w, "%s is ignored already (entry %q).\n", name, e)
			return err
		}
		if _, err := s.Ignore(name); err != nil {
			return err
		}
		_, err = fmt.Fprintf(w, "%s: its microphone no longer makes the light red. The camera still does.\n", name)
		return err
	case "allow":
		e := pipewire.MatchLabel(name, ignored)
		if e == "" {
			return fmt.Errorf("%s is not ignored", name)
		}
		for ; e != ""; e = pipewire.MatchLabel(name, ignored) { // every entry that covers it
			if _, err := s.Allow(e); err != nil {
				return err
			}
			if ignored, err = s.Ignored(); err != nil {
				return err
			}
		}
		_, err = fmt.Fprintf(w, "%s: its microphone makes the light red again.\n", name)
		return err
	}
	return errors.New(appsUsage)
}
