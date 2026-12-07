package gfx2d

import (
	"image"
	"image/draw"
	"math"

	"golang.org/x/image/font"
	"golang.org/x/image/font/opentype"
	"golang.org/x/image/math/fixed"
)

// FontSource is a parsed TrueType or OpenType font.
type FontSource struct {
	f     *opentype.Font
	faces map[float64]*Face
}

func NewFontSource(raw []byte) (*FontSource, error) {
	f, err := opentype.Parse(raw)
	if err != nil {
		return nil, err
	}
	return &FontSource{f: f, faces: map[float64]*Face{}}, nil
}

// Face is a font at one pixel size. Glyphs are drawn once into an atlas
// texture and then drawn as quads from it.
type Face struct {
	face   font.Face
	ascent float64
	atlas  *Image
	glyphs map[rune]glyph
	px, py int // next free spot on the current shelf
	shelfH int
}

type glyph struct {
	rect     image.Rectangle // in the atlas
	ox, oy   int             // top-left relative to the dot
	advance  float64
	drawable bool
}

const atlasSize = 1024

// Face returns the source at size pixels, made once.
func (s *FontSource) Face(size float64) (*Face, error) {
	if f := s.faces[size]; f != nil {
		return f, nil
	}
	ff, err := opentype.NewFace(s.f, &opentype.FaceOptions{Size: size, DPI: 72, Hinting: font.HintingNone})
	if err != nil {
		return nil, err
	}
	f := &Face{face: ff, ascent: fix(ff.Metrics().Ascent), glyphs: map[rune]glyph{}}
	s.faces[size] = f
	return f, nil
}

func fix(v fixed.Int26_6) float64 { return float64(v) / 64 }

func (f *Face) glyph(r rune) glyph {
	if g, ok := f.glyphs[r]; ok {
		return g
	}
	g := glyph{}
	adv, ok := f.face.GlyphAdvance(r)
	if ok {
		g.advance = fix(adv)
	}
	dr, mask, mp, _, ok := f.face.Glyph(fixed.Point26_6{}, r)
	if ok && !dr.Empty() {
		w, h := dr.Dx(), dr.Dy()
		if f.atlas == nil {
			f.atlas = NewImage(atlasSize, atlasSize)
		}
		if f.px+w+1 > atlasSize {
			f.px, f.py, f.shelfH = 0, f.py+f.shelfH+1, 0
		}
		// shortcut: a full atlas stops adding glyphs; one 1024px page holds
		// thousands at text sizes, so a second page waits for a real need.
		if f.py+h <= atlasSize {
			rgba := image.NewRGBA(image.Rect(0, 0, w, h))
			draw.DrawMask(rgba, rgba.Bounds(), image.White, image.Point{}, mask, mp, draw.Src)
			g.rect = image.Rect(f.px, f.py, f.px+w, f.py+h)
			f.atlas.SubImage(g.rect).WritePixels(rgba.Pix)
			g.ox, g.oy, g.drawable = dr.Min.X, dr.Min.Y, true
			f.px += w + 1
			f.shelfH = max(f.shelfH, h)
		}
	}
	f.glyphs[r] = g
	return g
}

// DrawText draws s with the top of its line at (x, y), tinted by cs.
func DrawText(dst *Image, s string, f *Face, x, y float64, cs ColorScale) {
	if f == nil {
		return
	}
	pen, base := x, y+f.ascent
	prev := rune(-1)
	for _, r := range s {
		if r == '\n' {
			pen, base, prev = x, base+fix(f.face.Metrics().Height), -1
			continue
		}
		if prev >= 0 {
			pen += fix(f.face.Kern(prev, r))
		}
		g := f.glyph(r)
		if g.drawable {
			op := DrawImageOptions{ColorScale: cs}
			op.GeoM.Translate(math.Round(pen)+float64(g.ox), math.Round(base)+float64(g.oy))
			dst.DrawImage(f.atlas.SubImage(g.rect), &op)
		}
		pen += g.advance
		prev = r
	}
}
