package agent

import (
	"bytes"
	"context"
	"fmt"
	"log/slog"
	"os/exec"
	"slices"
	"strings"
	"sync"
	"time"
)

// Runner runs one command and waits for it. Cancelling ctx ends it.
type Runner interface {
	Run(ctx context.Context, argv []string) error
}

// DefaultCommand is the key in Agent.Commands for every status without its
// own entry, and for a hub that cannot be reached.
const DefaultCommand = "default"

const (
	commandTimeout = 20 * time.Second
	offlineAfter   = 30 * time.Second // failed heartbeats for this long: the hub is gone
)

// retryPauses are the waits after a failed command; the last one repeats.
var retryPauses = []time.Duration{2 * time.Second, 5 * time.Second, 15 * time.Second, 30 * time.Second}

// commander runs the command that belongs to the current status, one at a
// time and away from the state stream and the heartbeats: they only leave
// the newest status here.
type commander struct {
	commands map[string][]string
	runner   Runner
	log      *slog.Logger
	pauses   []time.Duration
	timeout  time.Duration
	wake     chan struct{} // buffered, 1

	mu      sync.Mutex
	status  string // "" until the hub has sent one
	offline bool
	again   bool // run it even if it is the one that ran last
}

func newCommander(commands map[string][]string, r Runner, log *slog.Logger) *commander {
	return &commander{
		commands: commands, runner: r, log: log,
		pauses: retryPauses, timeout: commandTimeout, wake: make(chan struct{}, 1),
	}
}

func (c *commander) update(fn func()) {
	c.mu.Lock()
	fn()
	c.mu.Unlock()
	select {
	case c.wake <- struct{}{}:
	default: // a wake-up is already waiting; it will see the newest values
	}
}

func (c *commander) setStatus(s string) { c.update(func() { c.status = s }) }
func (c *commander) setOffline()        { c.update(func() { c.offline = true }) }
func (c *commander) runAgain()          { c.update(func() { c.again = true }) }

// setOnline ends an outage with the status the hub just answered with; the
// state stream may take another minute to reconnect.
func (c *commander) setOnline(status string) {
	c.update(func() {
		c.offline = false
		if status != "" {
			c.status = status
		}
	})
}

// wanted returns the command for now (nil: none) and whether it has to run
// even if it ran last.
func (c *commander) wanted() ([]string, bool) {
	c.mu.Lock()
	defer c.mu.Unlock()
	if c.offline {
		return c.commands[DefaultCommand], c.again
	}
	if c.status == "" {
		return nil, false
	}
	if cmd, ok := c.commands[c.status]; ok {
		return cmd, c.again
	}
	return c.commands[DefaultCommand], c.again
}

func (c *commander) loop(ctx context.Context) {
	var done, failed []string // the command that ran last, or the one waiting for its retry
	var retry <-chan time.Time
	failures := 0
	for {
		retryNow := false
		select {
		case <-ctx.Done():
			return
		case <-c.wake:
		case <-retry:
			retryNow = true
		}
		cmd, again := c.wanted()
		switch {
		case cmd == nil:
			done, failed, retry, failures = nil, nil, nil, 0
			continue
		case again || retryNow:
		case failed != nil && slices.Equal(cmd, failed):
			continue // its retry is due later
		case slices.Equal(cmd, done):
			continue
		}
		if !slices.Equal(cmd, failed) {
			failures = 0
		}
		c.mu.Lock()
		c.again = false
		c.mu.Unlock()

		runCtx, cancel := context.WithTimeout(ctx, c.timeout)
		err := c.runner.Run(runCtx, cmd)
		cancel()
		if ctx.Err() != nil {
			return
		}
		if err == nil {
			done, failed, retry, failures = cmd, nil, nil, 0
			continue
		}
		pause := c.pauses[min(failures, len(c.pauses)-1)]
		failures++
		// A command that failed may have done half of its work, so the one
		// before it does not count as done any more either.
		done, failed, retry = nil, cmd, time.After(pause)
		c.log.Warn("on_status: command failed", "command", cmd[0], "err", err, "retry_in", pause)
	}
}

// ExecRunner starts the program directly, without a shell.
type ExecRunner struct{}

// Run implements Runner. The error carries the end of the program's output.
func (ExecRunner) Run(ctx context.Context, argv []string) error {
	cmd := exec.CommandContext(ctx, argv[0], argv[1:]...) // #nosec G204 -- the user's own config
	cmd.WaitDelay = time.Second                           // don't wait for children that keep the output open
	out := &tail{max: 300}
	cmd.Stdout, cmd.Stderr = out, out
	err := cmd.Run()
	if err == nil {
		return nil
	}
	if ctx.Err() != nil {
		err = ctx.Err()
	}
	if msg := strings.Join(strings.Fields(out.String()), " "); msg != "" {
		return fmt.Errorf("%w: %s", err, msg)
	}
	return err
}

// tail keeps the last max bytes written to it.
type tail struct {
	bytes.Buffer
	max int
}

func (t *tail) Write(p []byte) (int, error) {
	n, err := t.Buffer.Write(p)
	if extra := t.Len() - t.max; extra > 0 {
		t.Next(extra)
	}
	return n, err
}
