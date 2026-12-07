// Package gfx2d is moonBASIC's 2D renderer: images, sprites, shapes and
// text drawn with OpenGL 3.3 core into the window the 3D mode uses. Its API
// follows the subset of Ebiten the runtime was written against (premultiplied
// alpha, GeoM, sub-images that share a texture), so the 2D code ports as is.
//
// Draws are batched: vertices pile up until the target, texture, clip or
// blend changes, then go up in one buffer upload and one draw call.
//
// Every GL call runs on the thread that owns the context, after Init.
// Images made earlier keep their pixels on the CPU until first drawn.
package gfx2d

import (
	"fmt"
	"image"
	"image/color"
	"image/draw"
	"os"

	_ "image/jpeg"
	_ "image/png"

	"github.com/go-gl/gl/v3.3-core/gl"
)

type texture struct {
	w, h    int
	id, fbo uint32
	pix     []byte // premultiplied RGBA not yet uploaded
}

// Image is a texture, or a rectangle of one (SubImage). Coordinates are the
// whole texture's: a sub-image keeps its offset.
type Image struct {
	t      *texture
	bounds image.Rectangle
}

func NewImage(w, h int) *Image {
	if w < 1 {
		w = 1
	}
	if h < 1 {
		h = 1
	}
	return &Image{t: &texture{w: w, h: h}, bounds: image.Rect(0, 0, w, h)}
}

// NewImageFromImage copies src (straight or premultiplied) into a new image.
func NewImageFromImage(src image.Image) *Image {
	b := src.Bounds()
	rgba := image.NewRGBA(image.Rect(0, 0, b.Dx(), b.Dy()))
	draw.Draw(rgba, rgba.Bounds(), src, b.Min, draw.Src)
	img := NewImage(b.Dx(), b.Dy())
	img.t.pix = rgba.Pix
	return img
}

// NewImageFromFile loads a PNG or JPEG.
func NewImageFromFile(path string) (*Image, image.Image, error) {
	f, err := os.Open(path)
	if err != nil {
		return nil, nil, err
	}
	defer f.Close()
	m, _, err := image.Decode(f)
	if err != nil {
		return nil, nil, fmt.Errorf("%s: %w", path, err)
	}
	return NewImageFromImage(m), m, nil
}

func (i *Image) Bounds() image.Rectangle { return i.bounds }

// SubImage shares the texture; drawing into it clips to r.
func (i *Image) SubImage(r image.Rectangle) *Image {
	return &Image{t: i.t, bounds: r.Intersect(i.bounds)}
}

// Deallocate frees the GPU texture. The image is empty afterwards.
func (i *Image) Deallocate() {
	t := i.t
	if t.id != 0 && ready {
		flush()
		gl.DeleteTextures(1, &t.id)
		if t.fbo != 0 {
			gl.DeleteFramebuffers(1, &t.fbo)
		}
	}
	t.id, t.fbo, t.pix = 0, 0, nil
}

// Fill replaces the pixels inside the bounds with c.
func (i *Image) Fill(c color.Color) {
	r, g, b, a := premul(c)
	if !ready {
		px := [4]byte{byte(r*255 + 0.5), byte(g*255 + 0.5), byte(b*255 + 0.5), byte(a*255 + 0.5)}
		t := i.cpu()
		for y := i.bounds.Min.Y; y < i.bounds.Max.Y; y++ {
			for x := i.bounds.Min.X; x < i.bounds.Max.X; x++ {
				copy(t.pix[(y*t.w+x)*4:], px[:])
			}
		}
		return
	}
	flush()
	i.bindTarget()
	gl.ClearColor(r, g, b, a)
	gl.Clear(gl.COLOR_BUFFER_BIT)
	gl.Disable(gl.SCISSOR_TEST)
}

func (i *Image) Clear() { i.Fill(color.RGBA{}) }

// cpu is the texture's pixel buffer, before the GL context exists.
func (i *Image) cpu() *texture {
	t := i.t
	if t.pix == nil {
		t.pix = make([]byte, t.w*t.h*4)
	}
	return t
}

// WritePixels replaces the pixels inside the bounds with premultiplied RGBA.
func (i *Image) WritePixels(pix []byte) {
	b := i.bounds
	if len(pix) < b.Dx()*b.Dy()*4 || b.Empty() {
		return
	}
	t := i.t
	if !ready || t.id == 0 {
		t = i.cpu()
		for y := 0; y < b.Dy(); y++ {
			copy(t.pix[((b.Min.Y+y)*t.w+b.Min.X)*4:], pix[y*b.Dx()*4:(y+1)*b.Dx()*4])
		}
		return
	}
	flush()
	gl.BindTexture(gl.TEXTURE_2D, t.id)
	gl.PixelStorei(gl.UNPACK_ALIGNMENT, 1)
	gl.TexSubImage2D(gl.TEXTURE_2D, 0, int32(b.Min.X), int32(b.Min.Y), int32(b.Dx()), int32(b.Dy()), gl.RGBA, gl.UNSIGNED_BYTE, gl.Ptr(pix))
	gl.BindTexture(gl.TEXTURE_2D, 0)
}

// ReadPixels copies the pixels inside the bounds, top row first.
func (i *Image) ReadPixels(pix []byte) {
	b := i.bounds
	if len(pix) < b.Dx()*b.Dy()*4 || b.Empty() {
		return
	}
	t := i.t
	if !ready || t.id == 0 {
		t = i.cpu()
		for y := 0; y < b.Dy(); y++ {
			copy(pix[y*b.Dx()*4:(y+1)*b.Dx()*4], t.pix[((b.Min.Y+y)*t.w+b.Min.X)*4:])
		}
		return
	}
	flush()
	i.bindTarget()
	gl.PixelStorei(gl.PACK_ALIGNMENT, 1)
	gl.ReadPixels(int32(b.Min.X), int32(b.Min.Y), int32(b.Dx()), int32(b.Dy()), gl.RGBA, gl.UNSIGNED_BYTE, gl.Ptr(pix))
	gl.Disable(gl.SCISSOR_TEST)
}

// texID uploads the texture on first use.
func (t *texture) texID() uint32 {
	if t.id != 0 {
		return t.id
	}
	if t.pix == nil {
		t.pix = make([]byte, t.w*t.h*4)
	}
	gl.GenTextures(1, &t.id)
	gl.BindTexture(gl.TEXTURE_2D, t.id)
	gl.TexParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST)
	gl.TexParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST)
	gl.TexParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE)
	gl.TexParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE)
	gl.PixelStorei(gl.UNPACK_ALIGNMENT, 1)
	gl.TexImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, int32(t.w), int32(t.h), 0, gl.RGBA, gl.UNSIGNED_BYTE, gl.Ptr(t.pix))
	gl.BindTexture(gl.TEXTURE_2D, 0)
	t.pix = nil
	return t.id
}

func (t *texture) fboID() uint32 {
	if t.fbo != 0 {
		return t.fbo
	}
	id := t.texID()
	gl.GenFramebuffers(1, &t.fbo)
	gl.BindFramebuffer(gl.FRAMEBUFFER, t.fbo)
	gl.FramebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, id, 0)
	return t.fbo
}

// bindTarget binds the image's framebuffer, clipped to its bounds. Row 0 of
// the texture is the top of the image, so nothing is flipped until Present.
func (i *Image) bindTarget() {
	t := i.t
	gl.BindFramebuffer(gl.FRAMEBUFFER, t.fboID())
	gl.Viewport(0, 0, int32(t.w), int32(t.h))
	b := i.bounds
	gl.Enable(gl.SCISSOR_TEST)
	gl.Scissor(int32(b.Min.X), int32(b.Min.Y), int32(b.Dx()), int32(b.Dy()))
}

// Present draws screen into the window's framebuffer (fbw x fbh),
// letterboxed to keep its shape. The caller swaps buffers.
func Present(screen *Image, fbw, fbh int) {
	if !ready || fbw < 1 || fbh < 1 {
		return
	}
	flush()
	s := screen.t
	sw, sh := s.w, s.h
	k := min(float64(fbw)/float64(sw), float64(fbh)/float64(sh))
	dw, dh := int(float64(sw)*k+0.5), int(float64(sh)*k+0.5)
	dx, dy := (fbw-dw)/2, (fbh-dh)/2
	gl.BindFramebuffer(gl.READ_FRAMEBUFFER, s.fboID())
	gl.BindFramebuffer(gl.DRAW_FRAMEBUFFER, 0)
	gl.Disable(gl.SCISSOR_TEST)
	gl.Viewport(0, 0, int32(fbw), int32(fbh))
	gl.ClearColor(0, 0, 0, 1)
	gl.Clear(gl.COLOR_BUFFER_BIT)
	filter := uint32(gl.LINEAR)
	if dw == sw && dh == sh {
		filter = gl.NEAREST
	}
	// Destination rows swapped: the window's row 0 is its bottom.
	gl.BlitFramebuffer(0, 0, int32(sw), int32(sh), int32(dx), int32(fbh-dy), int32(dx+dw), int32(fbh-dy-dh), gl.COLOR_BUFFER_BIT, filter)
	gl.BindFramebuffer(gl.FRAMEBUFFER, 0)
}

// WindowToScreen maps a window point to the screen image Present drew, for
// the mouse. ww, wh is the window in the cursor's units.
func WindowToScreen(x, y float64, ww, wh, sw, sh int) (float64, float64) {
	if ww < 1 || wh < 1 || sw < 1 || sh < 1 {
		return x, y
	}
	k := min(float64(ww)/float64(sw), float64(wh)/float64(sh))
	dx, dy := (float64(ww)-float64(sw)*k)/2, (float64(wh)-float64(sh)*k)/2
	return (x - dx) / k, (y - dy) / k
}
