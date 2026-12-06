//go:build ignore

// Writes the third-party licence notices that ship with the release files:
// hub/LICENSE-THIRD-PARTY.txt and companion/LICENSE-THIRD-PARTY.txt.
//
//	go run packaging/notices.go           (from the repository root)
//	go run packaging/notices.go -check    compare instead of writing
//
// For every release binary it asks `go list` which packages are linked in on
// each platform the binary is built for, and copies the licence and notice
// files of the modules those packages come from, plus Go's own for the
// standard library. Run it after changing dependencies: CI and the release
// workflow run it with -check and fail when the files in the repository
// differ from what it would write.
package main

import (
	"bytes"
	"encoding/json"
	"flag"
	"fmt"
	"io"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"sort"
	"strings"
)

type target struct{ goos, goarch string }

type command struct {
	pkg     string
	targets []target
}

type component struct {
	dir      string // module directory; the notices are written into it
	name     string
	commands []command
}

var (
	linux   = []target{{"linux", "amd64"}, {"linux", "arm64"}}
	desktop = []target{{"linux", "amd64"}, {"linux", "arm64"}, {"darwin", "amd64"}, {"darwin", "arm64"}, {"windows", "amd64"}}
)

// The release binaries and their platforms, as built by .goreleaser.yaml,
// hub/Dockerfile and streamdeck/build.sh. Keep them in step with those files.
var components = []component{
	{dir: "hub", name: "DoorMutex hub", commands: []command{
		{"./cmd/doormutex-hub", linux},
	}},
	{dir: "companion", name: "DoorMutex companion and Stream Deck plugin", commands: []command{
		{"./cmd/doormutex-companion", linux},
		{"./cmd/doormutex-streamdeck", desktop},
	}},
}

const output = "LICENSE-THIRD-PARTY.txt"

// Files a module ships its terms in: LICENSE, LICENCE.md, COPYING, NOTICE,
// PATENTS, LICENSE-3RD-PARTY.md, and Eclipse's edl-v10 and epl-v20. A Go
// source file with such a name (license.go) is not one of them.
var licenceFile = regexp.MustCompile(`(?i)^(licen[sc]e|copying|copyright|notice|patents|unlicense|e[dp]l-v[0-9]+)([-._].*)?$`)

// Terms that sit where the search does not look: the packages they apply to
// and the file in their module. The file has to exist, so an update that
// moves it does not pass unnoticed.
var extraTerms = []struct{ pkg, file string }{
	// The Go fonts are copyright Bigelow & Holmes. Their notice is kept with
	// the font files, not with the packages that embed them.
	{"golang.org/x/image/font/gofont/", "font/gofont/ttfs/README"},
}

type module struct {
	title string
	dir   string
	files map[string]bool // paths relative to dir
}

func main() {
	check := flag.Bool("check", false, "compare with the files in the repository instead of writing them")
	flag.Parse()
	if _, err := os.Stat("hub/go.mod"); err != nil {
		fail("run from the repository root: go run packaging/notices.go")
	}
	stale := false
	for _, c := range components {
		// Asked in the module directory: its go.mod decides the toolchain.
		goroot := strings.TrimSpace(run(c.dir, nil, "go", "env", "GOROOT"))
		mods := map[string]*module{}
		for _, cmd := range c.commands {
			for _, t := range cmd.targets {
				collect(mods, c.dir, cmd.pkg, t)
			}
		}
		text := render(c, goroot, mods)
		path := filepath.Join(c.dir, output)
		if *check {
			old, err := os.ReadFile(path)
			if err != nil || !bytes.Equal(bytes.ReplaceAll(old, []byte("\r\n"), []byte("\n")), text) {
				fmt.Fprintf(os.Stderr, "notices: %s is missing or out of date\n", path)
				stale = true
			}
			continue
		}
		if err := os.WriteFile(path, text, 0o644); err != nil {
			fail("%v", err)
		}
		fmt.Printf("%s: Go and %d modules\n", path, len(mods))
	}
	if stale {
		fail("run `go run packaging/notices.go` and commit the result")
	}
}

// collect adds the modules linked into one command on one platform.
func collect(mods map[string]*module, dir, pkg string, t target) {
	env := []string{"GOOS=" + t.goos, "GOARCH=" + t.goarch, "CGO_ENABLED=0"}
	out := run(dir, env, "go", "list", "-deps", "-json=ImportPath,Dir,Standard,Module", pkg)
	dec := json.NewDecoder(strings.NewReader(out))
	for {
		var p struct {
			ImportPath string
			Dir        string
			Standard   bool
			Module     *struct {
				Path, Version, Dir string
				Main               bool
				Replace            *struct{ Path, Version string }
			}
		}
		if err := dec.Decode(&p); err == io.EOF {
			return
		} else if err != nil {
			fail("go list %s (%s/%s): %v", pkg, t.goos, t.goarch, err)
		}
		if p.Standard || p.Module == nil || p.Module.Main {
			continue
		}
		title := p.Module.Path + " " + p.Module.Version
		if r := p.Module.Replace; r != nil {
			title = strings.TrimSpace(p.Module.Path + " => " + r.Path + " " + r.Version)
		}
		m := mods[title]
		if m == nil {
			m = &module{title: title, dir: p.Module.Dir, files: map[string]bool{}}
			mods[title] = m
		}
		// A package can carry terms of its own (a font, vendored code): take
		// what is in its directory and in every one above it, up to the module.
		for d := p.Dir; strings.HasPrefix(d, m.dir); d = filepath.Dir(d) {
			entries, err := os.ReadDir(d)
			if err != nil {
				fail("%v", err)
			}
			for _, e := range entries {
				if !e.IsDir() && licenceFile.MatchString(e.Name()) && !strings.EqualFold(filepath.Ext(e.Name()), ".go") {
					rel, _ := filepath.Rel(m.dir, filepath.Join(d, e.Name()))
					m.files[filepath.ToSlash(rel)] = true
				}
			}
			if d == m.dir {
				break
			}
		}
		for _, x := range extraTerms {
			if strings.HasPrefix(p.ImportPath, x.pkg) {
				if _, err := os.Stat(filepath.Join(m.dir, filepath.FromSlash(x.file))); err != nil {
					fail("%s: %v", title, err)
				}
				m.files[x.file] = true
			}
		}
	}
}

func render(c component, goroot string, mods map[string]*module) []byte {
	titles := make([]string, 0, len(mods))
	for t, m := range mods {
		if len(m.files) == 0 {
			fail("%s: no licence file found in %s", t, m.dir)
		}
		titles = append(titles, t)
	}
	sort.Strings(titles)

	const std = "Go standard library and runtime"
	var b bytes.Buffer
	head := "Third-party software in the " + c.name
	fmt.Fprintf(&b, "%s\n%s\n\n", head, strings.Repeat("=", len(head)))
	b.WriteString("The release files contain the software listed below. Each part comes under\n" +
		"its own licence, reproduced here as its authors ship it. DoorMutex itself is\n" +
		"licensed under Apache-2.0: the LICENSE file of the release files and of\n" +
		"https://github.com/padalton/doormutex.\n\n" +
		"This file is generated by packaging/notices.go from what is linked into the\n" +
		"release binaries. Do not edit it: run `go run packaging/notices.go` after\n" +
		"changing dependencies.\n\n" +
		"Contents\n\n")
	fmt.Fprintf(&b, "  %s\n", std)
	for _, t := range titles {
		fmt.Fprintf(&b, "  %s\n", t)
	}

	section(&b, std, goroot, []string{"LICENSE", "PATENTS"})
	for _, t := range titles {
		m := mods[t]
		files := make([]string, 0, len(m.files))
		for f := range m.files {
			files = append(files, f)
		}
		sort.Strings(files)
		section(&b, t, m.dir, files)
	}
	return b.Bytes()
}

func section(b *bytes.Buffer, title, dir string, files []string) {
	rule := strings.Repeat("=", 78)
	fmt.Fprintf(b, "\n%s\n%s\n%s\n", rule, title, rule)
	for _, f := range files {
		text, err := os.ReadFile(filepath.Join(dir, filepath.FromSlash(f)))
		if err != nil {
			fail("%s: %v", title, err)
		}
		text = bytes.TrimPrefix(text, []byte("\xef\xbb\xbf"))
		text = bytes.ReplaceAll(text, []byte("\r\n"), []byte("\n"))
		fmt.Fprintf(b, "\n--- %s ---\n\n%s\n", f, bytes.TrimSpace(text))
	}
}

func run(dir string, env []string, name string, args ...string) string {
	cmd := exec.Command(name, args...)
	cmd.Dir = dir
	cmd.Env = append(os.Environ(), env...)
	cmd.Stderr = os.Stderr
	out, err := cmd.Output()
	if err != nil {
		fail("%s %s (%s): %v", name, strings.Join(args, " "), strings.Join(env, " "), err)
	}
	return string(out)
}

func fail(format string, args ...any) {
	fmt.Fprintf(os.Stderr, "notices: "+format+"\n", args...)
	os.Exit(1)
}
