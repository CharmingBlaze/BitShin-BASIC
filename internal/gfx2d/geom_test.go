package gfx2d

import (
	"math"
	"testing"
)

func near(a, b float64) bool { return math.Abs(a-b) < 1e-9 }

func TestGeoMOrder(t *testing.T) {
	var g GeoM
	if x, y := g.Apply(3, 4); x != 3 || y != 4 {
		t.Fatalf("zero GeoM moved the point to %v,%v", x, y)
	}
	// Each call applies after the ones before: scale, turn a quarter, move.
	g.Scale(2, 3)
	g.Rotate(math.Pi / 2)
	g.Translate(10, 20)
	if x, y := g.Apply(1, 1); !near(x, 7) || !near(y, 22) {
		t.Fatalf("got %v,%v want 7,22", x, y)
	}
	inv := g
	inv.Invert()
	if x, y := inv.Apply(7, 22); !near(x, 1) || !near(y, 1) {
		t.Fatalf("inverse got %v,%v want 1,1", x, y)
	}
	var m GeoM
	m.Translate(5, 0)
	c := g
	c.Concat(m)
	if x, y := c.Apply(1, 1); !near(x, 12) || !near(y, 22) {
		t.Fatalf("concat got %v,%v want 12,22", x, y)
	}
}

func TestGeoMSetElementSwapsAxes(t *testing.T) {
	var d GeoM
	d.SetElement(0, 0, 0)
	d.SetElement(0, 1, 1)
	d.SetElement(1, 0, 1)
	d.SetElement(1, 1, 0)
	if x, y := d.Apply(2, 5); x != 5 || y != 2 {
		t.Fatalf("got %v,%v want 5,2", x, y)
	}
}

func TestColorScale(t *testing.T) {
	var c ColorScale
	if r, g, b, a := c.rgba(); r != 1 || g != 1 || b != 1 || a != 1 {
		t.Fatal("zero ColorScale must be no change")
	}
	c.Scale(0.5, 1, 1, 1)
	c.ScaleAlpha(0.5)
	if r, g, b, a := c.rgba(); r != 0.25 || g != 0.5 || b != 0.5 || a != 0.5 {
		t.Fatalf("got %v %v %v %v", r, g, b, a)
	}
}
