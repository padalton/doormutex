package main

import (
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strconv"
	"strings"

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

func appsCmd(s *micapps.Store, args []string, w io.Writer) error {
	uses, err := s.History()
	if err != nil {
		return fmt.Errorf("history: %w", err)
	}
	ignored, err := s.Ignored()
	if err != nil {
		return fmt.Errorf("ignore list: %w", err)
	}
	// The list: the history, then ignored apps that are not in it. An entry
	// written by hand may cover an app under another spelling.
	names := make([]string, 0, len(uses)+len(ignored))
	covered := map[string]bool{}
	for _, u := range uses {
		names = append(names, u.Name)
		if e := pipewire.MatchLabel(u.Name, ignored); e != "" {
			covered[e] = true
		}
	}
	for _, e := range ignored {
		if !covered[e] {
			names = append(names, e)
		}
	}

	if len(args) == 0 {
		if len(names) == 0 {
			_, err := fmt.Fprintln(w, "No app has used the microphone since the companion keeps this list.")
			return err
		}
		for i, n := range names {
			when, state := "–", "red"
			if i < len(uses) {
				when = uses[i].Last.Local().Format("2006-01-02 15:04")
			}
			if pipewire.MatchLabel(n, ignored) != "" {
				state = "ignored"
			}
			if _, err := fmt.Fprintf(w, "%2d  %-16s  %-7s  %s\n", i+1, when, state, n); err != nil {
				return err
			}
		}
		return nil
	}
	if len(args) < 2 {
		return errors.New(appsUsage)
	}
	name := strings.TrimSpace(strings.Join(args[1:], " "))
	if i, err := strconv.Atoi(name); err == nil {
		if i < 1 || i > len(names) {
			return fmt.Errorf("no number %d in the list (see doormutex-companion apps)", i)
		}
		name = names[i-1]
	}
	if name == "" || strings.HasPrefix(name, "#") || strings.ContainsAny(name, "\r\n") {
		return errors.New(appsUsage)
	}
	switch args[0] {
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
