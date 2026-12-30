// Package agent is the companion's main loop: sample microphone, camera
// and lock, send heartbeats to the hub, sign off before sleep and
// shutdown, show a notification on every state change and run the command
// that belongs to the status.
package agent

import (
	"context"
	"log/slog"
	"strings"
	"time"

	"github.com/padalton/doormutex/companion/internal/hubclient"
	"github.com/padalton/doormutex/companion/internal/i18n"
)

// Sampler reads the current desktop state.
type Sampler interface {
	Sample(ctx context.Context) (hubclient.Report, error)
}

// Hub is the part of the hub client the agent uses.
type Hub interface {
	Heartbeat(ctx context.Context, r hubclient.Report) (hubclient.State, error)
	ClearOverride(ctx context.Context) error
	Follow(ctx context.Context, fn func(hubclient.State))
}

// Notifier shows desktop notifications.
type Notifier interface {
	Notify(summary, body string, actions map[string]string, onAction func(string)) error
}

// Power is a sleep/shutdown event; Ack lets the system continue.
type Power struct {
	Kind string // "suspend", "resume" or "shutdown"
	Ack  func()
}

// Agent ties it together.
type Agent struct {
	Sampler  Sampler
	Hub      Hub
	Notifier Notifier // nil: no notifications
	// Commands maps a status (or DefaultCommand) to the command to run when
	// it begins; empty: none. Runner runs them.
	Commands map[string][]string
	Runner   Runner
	Power    <-chan Power
	Poll     time.Duration // how often to sample (default 2 s)
	Interval time.Duration // heartbeat at least this often (default 30 s)
	// OfflineAfter is how long heartbeats have to fail before the default
	// command runs (default 30 s).
	OfflineAfter time.Duration
	Log          *slog.Logger
}

// Run loops until ctx is done or the system shuts down. On the way out it
// signs off at the hub.
func (a *Agent) Run(ctx context.Context) error {
	if a.Poll == 0 {
		a.Poll = 2 * time.Second
	}
	if a.Interval == 0 {
		a.Interval = 30 * time.Second
	}
	if a.Log == nil {
		a.Log = slog.Default()
	}
	if a.OfflineAfter == 0 {
		a.OfflineAfter = offlineAfter
	}
	ctx, cancel := context.WithCancel(ctx)
	defer cancel()
	var cmds *commander // nil: no commands
	if len(a.Commands) > 0 && a.Runner != nil {
		cmds = newCommander(a.Commands, a.Runner, a.Log)
		go cmds.loop(ctx)
	}
	if follow := a.followers(ctx, cmds); follow != nil {
		go a.Hub.Follow(ctx, follow)
	}
	t := time.NewTicker(a.Poll)
	defer t.Stop()
	var last hubclient.Report
	var lastSent, failing time.Time // failing: since when heartbeats fail; zero: they don't
	force := true
	for {
		select {
		case <-ctx.Done():
			a.goodbye(context.Background(), "shutdown")
			return nil
		case p, ok := <-a.Power:
			if !ok {
				a.Power = nil
				continue
			}
			switch p.Kind {
			case "suspend", "shutdown":
				a.goodbye(ctx, p.Kind)
				if p.Ack != nil {
					p.Ack()
				}
				if p.Kind == "shutdown" {
					return nil
				}
			case "resume":
				force = true
				failing = time.Time{} // the network needs a moment
				if cmds != nil {
					cmds.runAgain()
				}
			}
		case <-t.C:
			rep, err := a.Sampler.Sample(ctx)
			if err != nil {
				a.Log.Warn("sample", "err", err)
				continue
			}
			if !force && rep.Equal(last) && time.Since(lastSent) < a.Interval {
				continue
			}
			st, err := a.Hub.Heartbeat(ctx, rep)
			if err != nil {
				a.Log.Warn("heartbeat", "err", err)
				force = true // retry on the next tick
				if failing.IsZero() {
					failing = time.Now()
				}
				if cmds != nil && time.Since(failing) >= a.OfflineAfter {
					cmds.setOffline()
				}
				continue
			}
			if cmds != nil && !failing.IsZero() {
				cmds.setOnline(st.Status)
			}
			failing = time.Time{}
			last, lastSent, force = rep, time.Now(), false
		}
	}
}

func (a *Agent) goodbye(ctx context.Context, kind string) {
	ctx, cancel := context.WithTimeout(ctx, 3*time.Second)
	defer cancel()
	if _, err := a.Hub.Heartbeat(ctx, hubclient.Report{Goodbye: kind}); err != nil {
		a.Log.Warn("goodbye", "kind", kind, "err", err)
		return
	}
	a.Log.Info("signed off at the hub", "kind", kind)
}

// followers returns the callback for the state stream: one stream feeds the
// commands and the notifications. nil: nobody listens.
func (a *Agent) followers(ctx context.Context, cmds *commander) func(hubclient.State) {
	var notify func(hubclient.State)
	if a.Notifier != nil {
		notify = a.notifier(ctx)
	}
	if cmds == nil {
		return notify
	}
	return func(st hubclient.State) {
		cmds.setStatus(st.Status)
		if notify != nil {
			notify(st)
		}
	}
}

// notifier returns the callback for the state stream: a notification on
// every change of status or reason, not for the first state.
func (a *Agent) notifier(ctx context.Context) func(hubclient.State) {
	var prev *hubclient.State
	return func(st hubclient.State) {
		if prev != nil && prev.Status == st.Status && prev.Reason == st.Reason && prev.Phase == st.Phase {
			return
		}
		first := prev == nil
		prev = &st
		if first || st.Phase == "last_call" || st.Phase == "amber" || st.Phase == "ending_soon" {
			return // the light shows the phases; a notification per phase would be noise
		}
		summary, body := Describe(st)
		var actions map[string]string
		if st.Override != nil {
			actions = map[string]string{"auto": Texts.T("action.auto")}
		}
		err := a.Notifier.Notify(summary, body, actions, func(key string) {
			if key == "auto" {
				if err := a.Hub.ClearOverride(ctx); err != nil {
					a.Log.Warn("clear override", "err", err)
				}
			}
		})
		if err != nil {
			a.Log.Warn("notify", "err", err)
		}
	}
}

// Texts translates notifications; main sets it from the environment.
var Texts = i18n.New("en")

var statusIcon = map[string]string{"dnd": "🔴", "working": "🟡", "free": "🟢", "away": "⚫"}

// Describe turns a state into a notification text, e.g.
// "🔴 Do not disturb" / "microphone in use – Firefox · until 14:30".
func Describe(st hubclient.State) (string, string) {
	summary := st.Status
	if icon, ok := statusIcon[st.Status]; ok {
		summary = icon + " " + Texts.T("status."+st.Status)
	}
	if st.Phase == "fault" {
		summary = "🟡 " + Texts.T("status.fault")
	}
	reason := st.Reason
	if Texts.Has("reason." + st.Reason) {
		reason = Texts.T("reason." + st.Reason)
	}
	switch {
	case st.Reason == "calendar" && Texts.Has("kind."+st.Detail):
		reason += " – " + Texts.T("kind."+st.Detail)
	case st.Detail != "":
		reason += " – " + strings.ReplaceAll(st.Detail, "_", " ")
	}
	parts := []string{reason}
	if st.Until != nil {
		parts = append(parts, Texts.T("until", "time", st.Until.Local().Format("15:04")))
	}
	return summary, strings.Join(parts, " · ")
}
