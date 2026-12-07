package runtime

import (
	"fmt"
	"image"
	"image/color"
	"math"
	"sort"
	"time"

	"github.com/go-gl/gl/v3.3-core/gl"

	"moonbasic/internal/gfx2d"

	"moonbasic/internal/value"
)

type ebiImage struct {
	img   *gfx2d.Image
	src   image.Image
	glTex uint32
	mid   bool
	w, h  int
	path  string // LoadImage file, for hot reload
}

type ebiSprite struct {
	img                 *gfx2d.Image
	id                  int
	x, y                float64
	rot, sx, sy         float64
	visible             bool
	fw, fh              int
	frame               int
	animFrom, animCount int
	animFPS, animT      float64
	flipX, flipY        bool
	alpha               float64
	cr, cg, cb          float64
	layer               int
	order               int     // draw order inside a layer
	pvx, pvy            float64 // pivot offset from the centre, in sprite sizes
	blend               int     // blendAlpha, blendAdd, blendMultiply, blendScreen
	parent              int     // sprite this one is positioned relative to
	ux, uy, uw, uh      int     // source rectangle; uw 0 uses the frame
	occluder            bool    // blocks 2D light
	unlit               bool    // drawn after 2D lighting, at full brightness
	marks               []spriteMark
}

type spriteMark struct {
	frame int
	fn    string
}

type drawOp struct {
	kind           int // 0 image, 1 rect, 2 oval, 3 line, 4 text
	img            *gfx2d.Image
	imgID          int
	glTex          uint32
	texW, texH     int
	x, y, w, h     float32
	x2, y2         float32
	sx, sy, sw, sh int
	r, g, b, a     uint8
	text           string
	filled         bool
	world          bool // x, y are world coordinates seen through the camera
	tm             *tileMap
	layer          int
}

func (w *World) graphics2D(width, height int) (value.Value, error) {
	if width <= 0 {
		width = 800
	}
	if height <= 0 {
		height = 600
	}
	w.scrW, w.scrH = width, height
	w.mode2D = true
	if w.app == nil {
		host, err := startG3N(w.title, width, height)
		if err != nil {
			return value.Value{}, fmt.Errorf("Graphics2D: cannot open a window (%v); on Linux run it with an X display, or headless with -headless", err)
		}
		w.app = host
		w.hookWindow()
		if gw := w.glfwWin(); gw != nil {
			gw.SetShouldClose(false)
			gw.SetSwapInterval(1) // vsync, as the 2D mode always had
		}
		w.app.beforeDestroy = w.destroyExtraWindows
		w.loopFrames = 0
	}
	if err := gl.Init(); err != nil {
		return value.Value{}, fmt.Errorf("Graphics2D: OpenGL: %w", err)
	}
	if err := gfx2d.Init(); err != nil {
		return value.Value{}, fmt.Errorf("Graphics2D: %w", err)
	}
	if gw := w.glfwWin(); gw != nil {
		gw.SetSize(width, height)
	}
	w.ready = true
	if w.runner != nil {
		w.runner.MarkLive()
	}
	return value.Num(0), nil
}

// mouseTo2D maps a window point to the 2D screen, which Present scales and
// letterboxes into the window.
func (w *World) mouseTo2D(x, y float32) (float32, float32) {
	gw := w.glfwWin()
	if gw == nil {
		return x, y
	}
	ww, wh := gw.Window.GetSize()
	sw, sh := w.screenSize2D()
	mx, my := gfx2d.WindowToScreen(float64(x), float64(y), ww, wh, sw, sh)
	return float32(mx), float32(my)
}

// render2D draws one 2D frame into the screen image and scales it into the
// window. The caller swaps buffers.
func (w *World) render2D() {
	w.tickSpriteAnims()
	w.tickCameras2D()
	w.tileClock += w.delta
	p := &w.prof
	p.frameStart()
	p.renderStart = time.Now()
	p.sampleMemory(w.loopFrames)
	sw, sh := w.screenSize2D()
	if s := w.screen2D; s == nil || s.Bounds().Dx() != sw || s.Bounds().Dy() != sh {
		if s != nil {
			s.Deallocate()
		}
		w.screen2D = gfx2d.NewImage(sw, sh)
	}
	scr := w.screen2D
	scr.Fill(color.RGBA{w.clsRGB[0], w.clsRGB[1], w.clsRGB[2], 255})
	w.draw2D(scr)
	p.rend = smooth(p.rend, ms(time.Since(p.renderStart)))
	w.profilerOverlay2D(scr)
	w.captureShot2D(scr)
	fbw, fbh := w.drawableSize(sw, sh)
	gfx2d.Present(scr, fbw, fbh)
	drainGL("render2D")
}

// draw2D draws the frame. With only camera 0 it keeps the old order: the
// queued draws, HudPrint, particles, fog, then sprites. With more cameras,
// each viewport gets the world (tiles, particles, sprites) and the
// screen-space draws go on top once.
func (w *World) draw2D(screen *gfx2d.Image) {
	views := w.views2D()
	lit := w.lighting2DOn()
	if !lit && len(views) == 1 && views[0].id == 0 && views[0].vw == 0 {
		c := views[0]
		w.drawOps2D(screen, c, true, true)
		w.drawHudPrint2D(screen)
		w.drawParticles2D(screen, c)
		w.drawFog2D(screen)
		w.drawSprites2D(screen, c, spritesAll)
		return
	}
	for _, c := range views {
		x, y, vw, vh := c.viewport(w)
		dst := screen.SubImage(rectXYWH(x, y, vw, vh))
		w.drawOps2D(dst, c, true, false)
		w.drawParticles2D(dst, c)
		if lit {
			w.drawSprites2D(dst, c, spritesLit)
			w.renderLight2D(dst, c)
			w.drawSprites2D(dst, c, spritesUnlit)
			continue
		}
		w.drawSprites2D(dst, c, spritesAll)
	}
	w.drawOps2D(screen, nil, false, true)
	w.drawHudPrint2D(screen)
	w.drawFog2D(screen)
}

// drawOps2D draws the queued draws in order: world ones through camera c,
// screen ones as given.
func (w *World) drawOps2D(dst *gfx2d.Image, c *camera2D, world, scr bool) {
	var cm gfx2d.GeoM
	var x0, y0, x1, y1 float64
	if c != nil {
		cm = c.geoM(w)
		x0, y0, x1, y1 = c.worldRect(w)
	}
	for _, op := range w.draws {
		if op.world && !world || !op.world && !scr {
			continue
		}
		switch op.kind {
		case 0:
			if op.img == nil {
				continue
			}
			if op.world && (float64(op.x+op.w) < x0 || float64(op.x) > x1 || float64(op.y+op.h) < y0 || float64(op.y) > y1) {
				continue
			}
			src := op.img
			if op.sw > 0 && op.sh > 0 {
				src = op.img.SubImage(rectXYWH(op.sx, op.sy, op.sw, op.sh))
			}
			opt := &gfx2d.DrawImageOptions{}
			b := src.Bounds()
			if op.w > 0 && op.h > 0 && (int(op.w) != b.Dx() || int(op.h) != b.Dy()) {
				opt.GeoM.Scale(float64(op.w)/float64(b.Dx()), float64(op.h)/float64(b.Dy()))
			}
			opt.GeoM.Translate(float64(op.x), float64(op.y))
			if op.world {
				opt.GeoM.Concat(cm)
			}
			dst.DrawImage(src, opt)
		case 1:
			if op.world {
				// A world rect turns and zooms with the camera: a scaled white pixel.
				if op.filled {
					opt := &gfx2d.DrawImageOptions{}
					opt.GeoM.Scale(float64(op.w), float64(op.h))
					opt.GeoM.Translate(float64(op.x), float64(op.y))
					opt.GeoM.Concat(cm)
					opt.ColorScale.Scale(float32(op.r)/255, float32(op.g)/255, float32(op.b)/255, 1)
					dst.DrawImage(w.whitePixel(), opt)
				}
				continue
			}
			c := color.RGBA{op.r, op.g, op.b, 255}
			if op.filled {
				gfx2d.FillRect(dst, op.x, op.y, op.w, op.h, c, true)
			} else {
				gfx2d.StrokeRect(dst, op.x, op.y, op.w, op.h, 1, c, true)
			}
		case 2:
			c := color.RGBA{op.r, op.g, op.b, 255}
			gfx2d.FillCircle(dst, op.x+op.w/2, op.y+op.h/2, op.w/2, c, true)
		case 3:
			c := color.RGBA{op.r, op.g, op.b, 255}
			gfx2d.StrokeLine(dst, op.x, op.y, op.x2, op.y2, 1, c, true)
		case 5:
			if c != nil {
				w.drawTileLayer(dst, c, op.tm, op.tm.layer(op.layer), float64(op.x), float64(op.y))
			}
		case 4:
			if !w.drawFont(dst, op) {
				gfx2d.DebugPrintAt(dst, op.text, int(op.x), int(op.y))
			}
		}
	}
}

const (
	spritesAll = iota
	spritesLit
	spritesUnlit
)

func (w *World) drawSprites2D(dst *gfx2d.Image, c *camera2D, which int) {
	list := make([]*ebiSprite, 0, len(w.sprites))
	for _, s := range w.sprites {
		if s == nil || !s.visible || s.img == nil {
			continue
		}
		if which == spritesLit && s.unlit || which == spritesUnlit && !s.unlit {
			continue
		}
		list = append(list, s)
	}
	sort.SliceStable(list, func(i, j int) bool {
		if list[i].layer != list[j].layer {
			return list[i].layer < list[j].layer
		}
		if list[i].order != list[j].order {
			return list[i].order < list[j].order
		}
		return list[i].id < list[j].id
	})
	cm := c.geoM(w)
	x0, y0, x1, y1 := c.worldRect(w)
	for _, s := range list {
		src, bw, bh := s.frameImage()
		x, y, rot, sx, sy := w.spriteWorld(s, 0)
		if r := float64(bw)*math.Abs(sx) + float64(bh)*math.Abs(sy); x+r < x0 || x-r > x1 || y+r < y0 || y-r > y1 {
			continue
		}
		opt := &gfx2d.DrawImageOptions{}
		opt.GeoM.Translate(-float64(bw)*(0.5+s.pvx), -float64(bh)*(0.5+s.pvy))
		if s.flipX {
			sx = -sx
		}
		if s.flipY {
			sy = -sy
		}
		opt.GeoM.Scale(sx, sy)
		opt.GeoM.Rotate(rot * math.Pi / 180)
		opt.GeoM.Translate(x, y)
		opt.GeoM.Concat(cm)
		opt.ColorScale.Scale(float32(s.cr), float32(s.cg), float32(s.cb), float32(s.alpha))
		opt.Blend = spriteBlend(s.blend)
		dst.DrawImage(src, opt)
	}
}

func (w *World) tickSpriteAnims() {
	dt := w.delta
	if dt <= 0 {
		return
	}
	for _, s := range w.sprites {
		if s == nil || s.animCount <= 1 || s.animFPS <= 0 {
			continue
		}
		s.animT += dt
		step := 1 / s.animFPS
		for s.animT >= step {
			s.animT -= step
			prev := s.frame
			s.frame++
			if s.frame < s.animFrom || s.frame >= s.animFrom+s.animCount {
				s.frame = s.animFrom
			}
			if s.frame != prev {
				w.fireSpriteMarks(s)
			}
		}
	}
}

func (w *World) fireSpriteMarks(s *ebiSprite) {
	if s == nil || w.runner == nil {
		return
	}
	for _, m := range s.marks {
		if m.frame == s.frame && m.fn != "" {
			_, _ = w.runner.CallNamed(m.fn, []value.Value{value.Num(float64(s.frame))})
		}
	}
}

func rectXYWH(x, y, w, h int) image.Rectangle {
	return image.Rect(x, y, x+w, y+h)
}

func (w *World) drawHudPrint2D(screen *gfx2d.Image) {
	if len(w.hudLines) == 0 {
		return
	}
	lineH := float32(16)
	if f := w.fonts[w.curFont]; f != nil && f.size > 0 {
		lineH = float32(f.size) + 4
	}
	for i := 0; i < len(w.hudLines); i++ {
		op := drawOp{kind: 4, x: 0, y: float32(i) * lineH, text: w.hudLines[i]}
		if !w.drawFont(screen, op) {
			gfx2d.DebugPrintAt(screen, w.hudLines[i], 0, int(op.y))
		}
	}
}

func (w *World) drawFont(screen *gfx2d.Image, op drawOp) bool {
	f := w.fonts[w.curFont]
	if f == nil || f.src == nil {
		return false
	}
	face, err := f.src.Face(f.size)
	if err != nil {
		return false
	}
	var cs gfx2d.ColorScale
	cs.ScaleWithColor(color.RGBA{w.drawRGB[0], w.drawRGB[1], w.drawRGB[2], 255})
	gfx2d.DrawText(screen, op.text, face, float64(op.x), float64(op.y), cs)
	return true
}

func (w *World) solidImage(ww, hh int, r, g, b uint8) *gfx2d.Image {
	img := gfx2d.NewImage(ww, hh)
	img.Fill(color.RGBA{r, g, b, 255})
	return img
}
