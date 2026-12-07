package gfx2d

import (
	"image/color"
	"math"
)

// GeoM is a 2D affine transform, [a b tx; c d ty]. The zero value is the
// identity: a and d are stored minus one.
type GeoM struct {
	a1, b, c, d1, tx, ty float64
}

func (g *GeoM) Reset() { *g = GeoM{} }

func (g *GeoM) elems() (a, b, c, d, tx, ty float64) {
	return g.a1 + 1, g.b, g.c, g.d1 + 1, g.tx, g.ty
}

func (g *GeoM) set(a, b, c, d, tx, ty float64) {
	g.a1, g.b, g.c, g.d1, g.tx, g.ty = a-1, b, c, d-1, tx, ty
}

// Apply maps (x, y).
func (g GeoM) Apply(x, y float64) (float64, float64) {
	a, b, c, d, tx, ty := g.elems()
	return a*x + b*y + tx, c*x + d*y + ty
}

func (g *GeoM) Translate(x, y float64) { g.tx += x; g.ty += y }

func (g *GeoM) Scale(x, y float64) {
	a, b, c, d, tx, ty := g.elems()
	g.set(a*x, b*x, c*y, d*y, tx*x, ty*y)
}

func (g *GeoM) Rotate(theta float64) {
	if theta == 0 {
		return
	}
	s, co := math.Sincos(theta)
	var r GeoM
	r.set(co, -s, s, co, 0, 0)
	g.Concat(r)
}

// Concat applies o after g.
func (g *GeoM) Concat(o GeoM) {
	a, b, c, d, tx, ty := g.elems()
	oa, ob, oc, od, otx, oty := o.elems()
	g.set(oa*a+ob*c, oa*b+ob*d, oc*a+od*c, oc*b+od*d, oa*tx+ob*ty+otx, oc*tx+od*ty+oty)
}

func (g *GeoM) Invert() {
	a, b, c, d, tx, ty := g.elems()
	det := a*d - b*c
	if det == 0 {
		return
	}
	ia, ib, ic, id := d/det, -b/det, -c/det, a/det
	g.set(ia, ib, ic, id, -(ia*tx + ib*ty), -(ic*tx + id*ty))
}

// SetElement sets row i, column j: (0,0) a, (0,1) b, (0,2) tx, (1,0) c, (1,1) d, (1,2) ty.
func (g *GeoM) SetElement(i, j int, v float64) {
	a, b, c, d, tx, ty := g.elems()
	switch i<<2 | j {
	case 0:
		a = v
	case 1:
		b = v
	case 2:
		tx = v
	case 4:
		c = v
	case 5:
		d = v
	case 6:
		ty = v
	}
	g.set(a, b, c, d, tx, ty)
}

// ColorScale multiplies a drawn image's premultiplied colour. The zero
// value is no change.
type ColorScale struct {
	r1, g1, b1, a1 float32
}

func (c ColorScale) rgba() (r, g, b, a float32) { return c.r1 + 1, c.g1 + 1, c.b1 + 1, c.a1 + 1 }

func (c *ColorScale) Scale(r, g, b, a float32) {
	cr, cg, cb, ca := c.rgba()
	c.r1, c.g1, c.b1, c.a1 = cr*r-1, cg*g-1, cb*b-1, ca*a-1
}

// ScaleAlpha fades the whole colour, as it is premultiplied.
func (c *ColorScale) ScaleAlpha(a float32) { c.Scale(a, a, a, a) }

func (c *ColorScale) ScaleWithColor(col color.Color) {
	r, g, b, a := premul(col)
	c.Scale(r, g, b, a)
}

func premul(col color.Color) (r, g, b, a float32) {
	cr, cg, cb, ca := col.RGBA()
	return float32(cr) / 0xffff, float32(cg) / 0xffff, float32(cb) / 0xffff, float32(ca) / 0xffff
}
