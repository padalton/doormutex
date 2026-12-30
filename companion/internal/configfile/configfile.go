// Package configfile changes single settings in a YAML file and leaves the
// rest of it – comments, order, spacing – as its owner wrote it.
package configfile

import (
	"bytes"
	"errors"
	"fmt"
	"io/fs"
	"os"
	"path/filepath"
	"reflect"
	"strings"

	"gopkg.in/yaml.v3"
)

// Setting is a top-level key and its new value; a nil Value removes it.
type Setting struct {
	Key   string
	Value any
}

// Apply returns the text with the settings changed. Settings that already
// have their value are not touched.
func Apply(text []byte, settings []Setting) ([]byte, error) {
	for _, s := range settings {
		var err error
		if text, err = apply(text, s); err != nil {
			return nil, fmt.Errorf("%s: %w", s.Key, err)
		}
	}
	return text, nil
}

func apply(text []byte, s Setting) ([]byte, error) {
	before, err := values(text)
	if err != nil {
		return nil, err
	}
	want := make(map[string]any, len(before)+1)
	for k, v := range before {
		want[k] = v
	}
	var block []byte
	if s.Value == nil {
		delete(want, s.Key)
	} else {
		if block, err = encode(s); err != nil {
			return nil, err
		}
		one, err := values(block)
		if err != nil {
			return nil, err
		}
		want[s.Key] = one[s.Key]
	}
	if reflect.DeepEqual(before, want) {
		return text, nil
	}
	out, err := splice(text, s.Key, block)
	if err != nil {
		return nil, err
	}
	// Whatever unusual layout the file has: nothing else may change.
	if got, err := values(out); err != nil || !reflect.DeepEqual(got, want) {
		return nil, errors.New("cannot be changed here without touching other settings, please edit the file by hand")
	}
	return out, nil
}

func values(text []byte) (map[string]any, error) {
	m := map[string]any{}
	if err := yaml.Unmarshal(text, &m); err != nil {
		return nil, err
	}
	return m, nil
}

func encode(s Setting) ([]byte, error) {
	var n yaml.Node
	if err := n.Encode(s.Value); err != nil {
		return nil, err
	}
	flowLists(&n)
	var b bytes.Buffer
	enc := yaml.NewEncoder(&b)
	enc.SetIndent(2)
	root := yaml.Node{Kind: yaml.MappingNode, Content: []*yaml.Node{{Kind: yaml.ScalarNode, Value: s.Key}, &n}}
	if err := enc.Encode(&root); err != nil {
		return nil, err
	}
	return b.Bytes(), enc.Close()
}

// flowLists writes lists as [a, b], like the example config.
func flowLists(n *yaml.Node) {
	if n.Kind == yaml.SequenceNode {
		n.Style = yaml.FlowStyle
	}
	for _, c := range n.Content {
		flowLists(c)
	}
}

// splice replaces the lines of key with block, or appends block.
func splice(text []byte, key string, block []byte) ([]byte, error) {
	var doc yaml.Node
	if err := yaml.Unmarshal(text, &doc); err != nil {
		return nil, err
	}
	if len(doc.Content) == 1 && doc.Content[0].Kind == yaml.MappingNode {
		m := doc.Content[0]
		for i := 0; i+1 < len(m.Content); i += 2 {
			k, v := m.Content[i], m.Content[i+1]
			if k.Value != key {
				continue
			}
			lines := strings.SplitAfter(string(text), "\n")
			from, to := k.Line-1, max(k.Line, lastLine(v))
			new := string(block)
			if v.LineComment != "" && strings.Count(new, "\n") == 1 {
				new = strings.TrimSuffix(new, "\n") + " " + v.LineComment + "\n"
			}
			return []byte(strings.Join(lines[:from], "") + new + strings.Join(lines[to:], "")), nil
		}
	}
	if len(text) > 0 && !bytes.HasSuffix(text, []byte("\n")) {
		text = append(bytes.Clone(text), '\n')
	}
	return append(bytes.Clone(text), block...), nil
}

func lastLine(n *yaml.Node) int {
	l := n.Line
	for _, c := range n.Content {
		l = max(l, lastLine(c))
	}
	return l
}

// Write replaces the file in one step, readable by its owner only. The
// version before is kept as path.bak.
func Write(path string, b []byte) error {
	if err := os.MkdirAll(filepath.Dir(path), 0o700); err != nil {
		return err
	}
	old, err := os.ReadFile(path)
	switch {
	case err == nil && bytes.Equal(old, b):
		return nil
	case err == nil:
		if err := replace(path+".bak", old); err != nil {
			return err
		}
	case !errors.Is(err, fs.ErrNotExist):
		return err
	}
	return replace(path, b)
}

func replace(path string, b []byte) error {
	// A link (dotfiles kept elsewhere) stays one; its target is replaced.
	if p, err := filepath.EvalSymlinks(path); err == nil {
		path = p
	}
	f, err := os.CreateTemp(filepath.Dir(path), ".doormutex-*") // 0600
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
