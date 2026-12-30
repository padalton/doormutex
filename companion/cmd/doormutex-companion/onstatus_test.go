package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func loadString(t *testing.T, extra string) (*Config, error) {
	t.Helper()
	t.Setenv("DOORMUTEX_TOKEN", "")
	p := filepath.Join(t.TempDir(), "companion.yaml")
	if err := os.WriteFile(p, []byte("hub: http://hub.lan:8080\ntoken: t\n"+extra), 0o600); err != nil {
		t.Fatal(err)
	}
	return load(p)
}

func TestOnStatusConfig(t *testing.T) {
	c, err := loadString(t, "on_status:\n  dnd: [true, -d, \"9060\"]\n  default: [doormutex-no-such-program]\n")
	if err != nil {
		t.Fatal(err)
	}
	if got := strings.Join(c.OnStatus["dnd"], " "); got != "true -d 9060" {
		t.Errorf("dnd = %q", got)
	}
	var out strings.Builder
	c.OnStatus.describe(&out)
	if s := out.String(); !strings.Contains(s, "default – program not found") || !strings.Contains(s, "dnd – /") {
		t.Errorf("describe:\n%s", s)
	}
	if c, err := loadString(t, ""); err != nil || len(c.OnStatus) != 0 {
		t.Errorf("without on_status: %v, %v", c, err)
	}
	for _, bad := range []string{"red: [x]", "dnd: []", "dnd:", "dnd: [\"\"]", "dnd: openrgb -m static"} {
		if _, err := loadString(t, "on_status:\n  "+bad+"\n"); err == nil {
			t.Errorf("%q is accepted", bad)
		}
	}
}
