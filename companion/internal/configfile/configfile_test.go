package configfile

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

const sample = `# my companion
hub: http://hub.lan:8080

# never count
ignore: [easyeffects, pavucontrol] # effects
notify: true # on every change
poll: 2s

# lights
on_status:
  dnd: [pc-light, red]
  # everything else
  default: [pc-light, back]
# the end
`

func apply1(t *testing.T, text, key string, v any) string {
	t.Helper()
	out, err := Apply([]byte(text), []Setting{{key, v}})
	if err != nil {
		t.Fatal(err)
	}
	return string(out)
}

func TestApply(t *testing.T) {
	same := func(got, want string) {
		t.Helper()
		if got != want {
			t.Errorf("got:\n%s\nwant:\n%s", got, want)
		}
	}
	same(apply1(t, sample, "notify", true), sample) // no change, no touch
	same(apply1(t, sample, "notify", false), strings.Replace(sample, "notify: true", "notify: false", 1))
	same(apply1(t, sample, "ignore", []string{"x y", "9060"}), strings.Replace(sample, "[easyeffects, pavucontrol]", `[x y, "9060"]`, 1))
	same(apply1(t, sample, "poll", nil), strings.Replace(sample, "poll: 2s\n", "", 1))
	same(apply1(t, sample, "gone", nil), sample)
	same(apply1(t, sample, "interval", "30s"), sample+"interval: 30s\n")
	same(apply1(t, "a: 1", "b", "x"), "a: 1\nb: x\n")
	same(apply1(t, "", "hub", "http://h"), "hub: http://h\n")
	same(apply1(t, sample, "on_status", map[string][]string{"free": {"a", "b c"}}),
		strings.Split(sample, "on_status:")[0]+"on_status:\n  free: [a, b c]\n# the end\n")
}

// A layout the splice can't handle is refused, never damaged.
func TestApplyRefuses(t *testing.T) {
	for _, text := range []string{"{hub: a, poll: 2s}\n", "ignore: [a,\n  b\n]\nhub: x\n"} {
		if out, err := Apply([]byte(text), []Setting{{"hub", "b"}, {"ignore", []string{"c"}}}); err == nil {
			t.Errorf("%q became %q", text, out)
		}
	}
	if _, err := Apply([]byte("a: [\n"), []Setting{{"a", 1}}); err == nil {
		t.Error("broken YAML accepted")
	}
}

func TestWrite(t *testing.T) {
	dir := t.TempDir()
	p := filepath.Join(dir, "new", "c.yaml")
	for _, s := range []string{"one", "two", "two"} {
		if err := Write(p, []byte(s)); err != nil {
			t.Fatal(err)
		}
	}
	b, _ := os.ReadFile(p)
	bak, _ := os.ReadFile(p + ".bak")
	if string(b) != "two" || string(bak) != "one" {
		t.Errorf("%q, backup %q", b, bak)
	}
	if fi, _ := os.Stat(p); fi.Mode().Perm() != 0o600 {
		t.Errorf("mode %v", fi.Mode())
	}
	link := filepath.Join(dir, "link.yaml")
	if err := os.Symlink(p, link); err != nil {
		t.Fatal(err)
	}
	if err := Write(link, []byte("three")); err != nil {
		t.Fatal(err)
	}
	if fi, _ := os.Lstat(link); fi.Mode()&os.ModeSymlink == 0 {
		t.Error("the link is gone")
	}
	if b, _ := os.ReadFile(p); string(b) != "three" {
		t.Errorf("target: %q", b)
	}
}
