//go:build linux && amd64

// Package demo exercises the Go definition.
package demo

import (
	"fmt"
	"strings"
)

/* A block comment
   over two lines. FIXME: nothing to fix */

type Pair[K comparable, V any] struct {
	Key   K      `json:"key"`
	Value V
	next  *Pair[K, V]
}

type (
	ID    uint64
	Names []string
)

const (
	Small   = 0b1010_1010
	Octal   = 0o755 + 0755
	Hex     = 0xFF_FF
	HexF    = 0x1.8p-2
	Big     = 1_000_000
	Ratio   = 3.25e-4
	Imag    = 2.5i
	Leading = .5
	Bad     = 08
)

func (p *Pair[K, V]) String() string {
	return fmt.Sprintf("%v=%-8.3f %[1]q %% %d", p.Key, 1.5, 'x')
}

func Map[T, U any](items []T, f func(T) U) []U {
	result := make([]U, 0, len(items))
	for _, item := range items {
		result = append(result, f(item))
	}
	return result
}

func main() {
	defer recover()
	var r rune = '\n'
	escapes := "tab\t, unicode é, octal \101, bad \q"
	raw := `raw \n string
spanning lines`
	switch x := interface{}(r).(type) {
	case int:
		goto done
	default:
		_ = x
	}
	if strings.HasPrefix(raw, escapes) && iota == 0 || nil != nil {
		fallthrough
	}
done:
	println(true, false, Map[int, int](nil, nil))
	ch := make(chan int)
	go func() { ch <- 1 }()
	select {}
}
