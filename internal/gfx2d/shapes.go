package gfx2d

import (
	"bytes"
	_ "embed"
	"image"
	"image/color"
	"math"
)

// The antialias flags are kept for the callers' sake: rectangles are pixel
// aligned already, and circles are always smoothed by the shader.

// FillRect fills an axis-aligned rectangle with c (premultiplied).
func FillRect(dst *Image, x, y, w, h float32, c color.Color, _ bool) {
	if !ready || w <= 0 || h <= 0 {
		return
	}
	use(dst, white.t, BlendSourceOver)
	r, g, b, a := premul(c)
	quad([4][2]float32{{x, y}, {x + w, y}, {x, y + h}, {x + w, y + h}}, [4][2]float32{}, r, g, b, a, modeTex)
}

// StrokeRect outlines a rectangle; the stroke is centred on its edges.
func StrokeRect(dst *Image, x, y, w, h, sw float32, c color.Color, aa bool) {
	o := sw / 2
	FillRect(dst, x-o, y-o, w+sw, sw, c, aa)
	FillRect(dst, x-o, y+h-o, w+sw, sw, c, aa)
	FillRect(dst, x-o, y+o, sw, h-sw, c, aa)
	FillRect(dst, x+w-o, y+o, sw, h-sw, c, aa)
}

// StrokeLine draws a line sw pixels wide with square-cut ends.
func StrokeLine(dst *Image, x0, y0, x1, y1, sw float32, c color.Color, _ bool) {
	dx, dy := float64(x1-x0), float64(y1-y0)
	l := math.Hypot(dx, dy)
	if !ready || l == 0 {
		return
	}
	nx, ny := float32(-dy/l)*sw/2, float32(dx/l)*sw/2
	use(dst, white.t, BlendSourceOver)
	r, g, b, a := premul(c)
	quad([4][2]float32{{x0 + nx, y0 + ny}, {x1 + nx, y1 + ny}, {x0 - nx, y0 - ny}, {x1 - nx, y1 - ny}}, [4][2]float32{}, r, g, b, a, modeTex)
}

// FillCircle fills a disc with a smoothed edge.
func FillCircle(dst *Image, cx, cy, rad float32, c color.Color, _ bool) {
	if !ready || rad <= 0 {
		return
	}
	// The texture is left as it is: circles never sample it, so they do
	// not break a batch of sprites.
	src := curTex
	if src == nil || curTarget != dst.t {
		src = white.t
	}
	use(dst, src, BlendSourceOver)
	r, g, b, a := premul(c)
	e := rad + 1 // one pixel more, for the smoothed edge
	k := e / rad
	quad([4][2]float32{{cx - e, cy - e}, {cx + e, cy - e}, {cx - e, cy + e}, {cx + e, cy + e}},
		[4][2]float32{{-k, -k}, {k, -k}, {-k, k}, {k, k}}, r, g, b, a, modeCircle)
}

//go:embed debugfont.png
var debugFontPNG []byte

var debugFont *Image

// DebugPrintAt draws str in the built-in 6x16 bitmap font (Latin-1), with
// its top-left at (x, y).
func DebugPrintAt(dst *Image, str string, x, y int) {
	if debugFont == nil {
		m, _, err := image.Decode(bytes.NewReader(debugFontPNG))
		if err != nil {
			return
		}
		debugFont = NewImageFromImage(m)
	}
	const cw, ch = 6, 16
	n := debugFont.t.w / cw
	cx, cy := 0, 0
	for _, c := range str {
		if c == '\n' {
			cx, cy = 0, cy+ch
			continue
		}
		if c > 0xff {
			c = '?'
		}
		sx, sy := (int(c)%n)*cw, (int(c)/n)*ch
		var op DrawImageOptions
		op.GeoM.Translate(float64(x+1+cx), float64(y+cy))
		dst.DrawImage(debugFont.SubImage(image.Rect(sx, sy, sx+cw, sy+ch)), &op)
		cx += cw
	}
}
