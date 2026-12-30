package agent

import (
	"context"
	"errors"
	"log/slog"
	"slices"
	"strings"
	"sync"
	"testing"
	"time"

	"github.com/padalton/doormutex/companion/internal/hubclient"
)

// fakeRunner records the programs it is asked to run. With a gate every
// run waits for a value: the run's result.
type fakeRunner struct {
	mu   sync.Mutex
	runs []string
	fail map[string]int // program → how many more runs fail
	gate chan error
}

func (r *fakeRunner) Run(ctx context.Context, argv []string) error {
	r.mu.Lock()
	r.runs = append(r.runs, argv[0])
	n := r.fail[argv[0]]
	if n > 0 {
		r.fail[argv[0]]--
	}
	r.mu.Unlock()
	if r.gate != nil {
		select {
		case err := <-r.gate:
			return err
		case <-ctx.Done():
			return ctx.Err()
		}
	}
	if n > 0 {
		return errors.New("device not found")
	}
	return nil
}

func (r *fakeRunner) ran() []string {
	r.mu.Lock()
	defer r.mu.Unlock()
	return slices.Clone(r.runs)
}

var twoCommands = map[string][]string{"dnd": {"red"}, DefaultCommand: {"wave"}}

func startCommander(t *testing.T, commands map[string][]string, r *fakeRunner, pause time.Duration) *commander {
	t.Helper()
	c := newCommander(commands, r, slog.New(slog.DiscardHandler))
	c.pauses = []time.Duration{pause}
	ctx, cancel := context.WithCancel(context.Background())
	stopped := make(chan struct{})
	go func() { c.loop(ctx); close(stopped) }()
	t.Cleanup(func() { cancel(); <-stopped })
	return c
}

func wantRuns(t *testing.T, r *fakeRunner, want ...string) {
	t.Helper()
	waitFor(t, strings.Join(want, ", "), func() bool { return len(r.ran()) >= len(want) })
	time.Sleep(30 * time.Millisecond) // nothing more may follow
	if got := r.ran(); !slices.Equal(got, want) {
		t.Fatalf("ran %q, want %q", got, want)
	}
}

func TestCommandPerStatus(t *testing.T) {
	r := &fakeRunner{}
	c := startCommander(t, twoCommands, r, time.Hour)
	wantRuns(t, r) // no status yet, no command
	c.setStatus("free")
	wantRuns(t, r, "wave") // the first state counts
	c.setStatus("working")
	c.setStatus("away")
	wantRuns(t, r, "wave") // still the default: it does not start over
	c.setStatus("dnd")
	wantRuns(t, r, "wave", "red")
	c.setStatus("dnd")
	wantRuns(t, r, "wave", "red")
	c.setStatus("free")
	wantRuns(t, r, "wave", "red", "wave")
}

func TestCommandWithoutDefault(t *testing.T) {
	r := &fakeRunner{}
	c := startCommander(t, map[string][]string{"dnd": {"red"}}, r, time.Hour)
	c.setStatus("dnd")
	wantRuns(t, r, "red")
	c.setStatus("free")
	wantRuns(t, r, "red")
	c.setStatus("dnd")
	wantRuns(t, r, "red", "red")
}

func TestCommandNewestStatusWins(t *testing.T) {
	r := &fakeRunner{gate: make(chan error)}
	c := startCommander(t, map[string][]string{"free": {"green"}, "working": {"yellow"}, "dnd": {"red"}}, r, time.Hour)
	c.setStatus("free")
	wantRuns(t, r, "green") // still running
	c.setStatus("working")
	c.setStatus("dnd")
	wantRuns(t, r, "green") // one at a time
	r.gate <- nil
	wantRuns(t, r, "green", "red")
	r.gate <- nil
}

func TestCommandRetry(t *testing.T) {
	r := &fakeRunner{fail: map[string]int{"red": 2}}
	c := startCommander(t, twoCommands, r, 10*time.Millisecond)
	c.setStatus("dnd")
	wantRuns(t, r, "red", "red", "red") // twice in vain, then done
}

func TestCommandNoRetryForAnOldStatus(t *testing.T) {
	r := &fakeRunner{fail: map[string]int{"red": 100}}
	c := startCommander(t, twoCommands, r, 100*time.Millisecond)
	c.setStatus("free")
	wantRuns(t, r, "wave")
	c.setStatus("dnd")
	waitFor(t, "red", func() bool { return len(r.ran()) == 2 })
	c.setStatus("dnd") // the same status does not cut the pause short
	time.Sleep(20 * time.Millisecond)
	if got := r.ran(); len(got) != 2 {
		t.Fatalf("ran %q before the pause was over", got)
	}
	// Back: the wave runs again, red may have done half of its work.
	c.setStatus("free")
	waitFor(t, "wave", func() bool { return len(r.ran()) == 3 })
	time.Sleep(150 * time.Millisecond)
	if got := r.ran(); !slices.Equal(got, []string{"wave", "red", "wave"}) {
		t.Fatalf("ran %q", got)
	}
}

func TestCommandTimeout(t *testing.T) {
	r := &fakeRunner{gate: make(chan error)} // never answers
	c := newCommander(twoCommands, r, slog.New(slog.DiscardHandler))
	c.pauses, c.timeout = []time.Duration{time.Millisecond}, 10*time.Millisecond
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	go c.loop(ctx)
	c.setStatus("dnd")
	waitFor(t, "a second try", func() bool { return len(r.ran()) >= 2 })
}

func TestAgentCommands(t *testing.T) {
	h := &fakeHub{states: make(chan hubclient.State)}
	r := &fakeRunner{}
	n := &fakeNotifier{}
	power := make(chan Power)
	a := &Agent{
		Sampler: &fakeSampler{}, Hub: h, Notifier: n, Commands: twoCommands, Runner: r, Power: power,
		Poll: 5 * time.Millisecond, Interval: 5 * time.Millisecond, OfflineAfter: 50 * time.Millisecond,
		Log: slog.New(slog.DiscardHandler),
	}
	ctx, cancel := context.WithCancel(context.Background())
	done := make(chan error)
	go func() { done <- a.Run(ctx) }()

	h.states <- hubclient.State{Status: "dnd"}
	h.states <- hubclient.State{Status: "dnd", Phase: "ending_soon"} // red+yellow: still dnd
	wantRuns(t, r, "red")
	power <- Power{Kind: "suspend"}
	wantRuns(t, r, "red")
	power <- Power{Kind: "resume"}
	wantRuns(t, r, "red", "red")

	// The hub goes away: the default, once. It comes back: the status again,
	// even if the stream has nothing new to say.
	h.fail(errors.New("connection refused"))
	wantRuns(t, r, "red", "red", "wave")
	h.fail(nil)
	wantRuns(t, r, "red", "red", "wave", "red")

	// Gone again, and the status is another one when it is back: the
	// heartbeat's answer counts, the old red does not come up.
	h.fail(errors.New("connection refused"))
	wantRuns(t, r, "red", "red", "wave", "red", "wave")
	h.mu.Lock()
	h.err, h.state = nil, hubclient.State{Status: "free"}
	h.mu.Unlock()
	wantRuns(t, r, "red", "red", "wave", "red", "wave")

	h.mu.Lock()
	if h.follows != 1 {
		t.Errorf("%d state streams, want one for both", h.follows)
	}
	h.mu.Unlock()
	h.states <- hubclient.State{Status: "free"}
	waitFor(t, "notification", func() bool { n.mu.Lock(); defer n.mu.Unlock(); return len(n.shown) == 1 })
	cancel()
	if err := <-done; err != nil {
		t.Fatal(err)
	}
}

func TestAgentShortHubFailure(t *testing.T) {
	h := &fakeHub{states: make(chan hubclient.State), err: errors.New("connection refused")}
	r := &fakeRunner{}
	a := &Agent{Sampler: &fakeSampler{}, Hub: h, Commands: twoCommands, Runner: r, Poll: 5 * time.Millisecond, Log: slog.New(slog.DiscardHandler)}
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	go func() { _ = a.Run(ctx) }()
	h.states <- hubclient.State{Status: "dnd"} // notifications are off, commands run
	waitFor(t, "failed heartbeats", func() bool { return len(h.reports()) > 5 })
	wantRuns(t, r, "red")
}

func TestAgentWithoutCommandsOpensNoStream(t *testing.T) {
	h := &fakeHub{states: make(chan hubclient.State)}
	a := &Agent{Sampler: &fakeSampler{}, Hub: h, Runner: &fakeRunner{}, Poll: 5 * time.Millisecond, Log: slog.New(slog.DiscardHandler)}
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	go func() { _ = a.Run(ctx) }()
	waitFor(t, "heartbeat", func() bool { return len(h.reports()) == 1 })
	h.mu.Lock()
	defer h.mu.Unlock()
	if h.follows != 0 {
		t.Error("a state stream nobody needs")
	}
}

func TestExecRunner(t *testing.T) {
	ctx := context.Background()
	if err := (ExecRunner{}).Run(ctx, []string{"true"}); err != nil {
		t.Error(err)
	}
	if err := (ExecRunner{}).Run(ctx, []string{"doormutex-no-such-program"}); err == nil {
		t.Error("a missing program is no error")
	}
	// The program's own words are in the error; no shell expands anything.
	err := ExecRunner{}.Run(ctx, []string{"ls", "/nonexistent/$HOME"})
	if err == nil || !strings.Contains(err.Error(), "$HOME") {
		t.Errorf("err = %v", err)
	}
	ctx, cancel := context.WithTimeout(ctx, 20*time.Millisecond)
	defer cancel()
	if err := (ExecRunner{}).Run(ctx, []string{"sleep", "10"}); !errors.Is(err, context.DeadlineExceeded) {
		t.Errorf("err = %v, want the deadline", err)
	}
}

func TestTail(t *testing.T) {
	b := &tail{max: 4}
	_, _ = b.Write([]byte("abc"))
	_, _ = b.Write([]byte("defg"))
	if b.String() != "defg" {
		t.Errorf("%q", b.String())
	}
}
