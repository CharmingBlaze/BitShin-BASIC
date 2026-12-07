package gfx2d

import (
	"fmt"
	"image"
	"strings"

	"github.com/go-gl/gl/v3.3-core/gl"
)

type BlendFactor int

// BlendFactorDefault is One as a source factor, OneMinusSourceAlpha as a
// destination factor: a zero Blend is source-over.
const (
	BlendFactorDefault BlendFactor = iota
	BlendFactorZero
	BlendFactorOne
	BlendFactorSourceColor
	BlendFactorOneMinusSourceColor
	BlendFactorSourceAlpha
	BlendFactorOneMinusSourceAlpha
	BlendFactorDestinationColor
	BlendFactorOneMinusDestinationColor
	BlendFactorDestinationAlpha
	BlendFactorOneMinusDestinationAlpha
)

type BlendOperation int

const (
	BlendOperationAdd BlendOperation = iota
	BlendOperationSubtract
	BlendOperationReverseSubtract
)

// Blend is a blend equation over premultiplied colour.
type Blend struct {
	BlendFactorSourceRGB        BlendFactor
	BlendFactorSourceAlpha      BlendFactor
	BlendFactorDestinationRGB   BlendFactor
	BlendFactorDestinationAlpha BlendFactor
	BlendOperationRGB           BlendOperation
	BlendOperationAlpha         BlendOperation
}

var (
	BlendSourceOver     = Blend{BlendFactorOne, BlendFactorOne, BlendFactorOneMinusSourceAlpha, BlendFactorOneMinusSourceAlpha, BlendOperationAdd, BlendOperationAdd}
	BlendLighter        = Blend{BlendFactorOne, BlendFactorOne, BlendFactorOne, BlendFactorOne, BlendOperationAdd, BlendOperationAdd}
	BlendDestinationOut = Blend{BlendFactorZero, BlendFactorZero, BlendFactorOneMinusSourceAlpha, BlendFactorOneMinusSourceAlpha, BlendOperationAdd, BlendOperationAdd}
)

func glFactor(f BlendFactor, src bool) uint32 {
	switch f {
	case BlendFactorZero:
		return gl.ZERO
	case BlendFactorOne:
		return gl.ONE
	case BlendFactorSourceColor:
		return gl.SRC_COLOR
	case BlendFactorOneMinusSourceColor:
		return gl.ONE_MINUS_SRC_COLOR
	case BlendFactorSourceAlpha:
		return gl.SRC_ALPHA
	case BlendFactorOneMinusSourceAlpha:
		return gl.ONE_MINUS_SRC_ALPHA
	case BlendFactorDestinationColor:
		return gl.DST_COLOR
	case BlendFactorOneMinusDestinationColor:
		return gl.ONE_MINUS_DST_COLOR
	case BlendFactorDestinationAlpha:
		return gl.DST_ALPHA
	case BlendFactorOneMinusDestinationAlpha:
		return gl.ONE_MINUS_DST_ALPHA
	}
	if src {
		return gl.ONE
	}
	return gl.ONE_MINUS_SRC_ALPHA
}

func glOp(o BlendOperation) uint32 {
	switch o {
	case BlendOperationSubtract:
		return gl.FUNC_SUBTRACT
	case BlendOperationReverseSubtract:
		return gl.FUNC_REVERSE_SUBTRACT
	}
	return gl.FUNC_ADD
}

// Vertex is one corner for DrawTriangles: Dst in the target's pixels, Src
// in the source texture's pixels, colour straight (not premultiplied).
type Vertex struct {
	DstX, DstY                     float32
	SrcX, SrcY                     float32
	ColorR, ColorG, ColorB, ColorA float32
}

type DrawImageOptions struct {
	GeoM       GeoM
	ColorScale ColorScale
	Blend      Blend
}

type DrawTrianglesOptions struct {
	Blend Blend
}

const (
	modeTex    = 0
	modeCircle = 1 // uv runs -1..1 across the quad; outside the unit circle fades out
	floatsPerV = 9
)

const vertSrc = `#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUV;
layout(location = 2) in vec4 aColor;
layout(location = 3) in float aMode;
uniform vec2 uSize;
out vec2 vUV;
out vec4 vColor;
flat out float vMode;
void main() {
	vUV = aUV;
	vColor = aColor;
	vMode = aMode;
	gl_Position = vec4(aPos / uSize * 2.0 - 1.0, 0.0, 1.0);
}
` + "\x00"

const fragSrc = `#version 330 core
in vec2 vUV;
in vec4 vColor;
flat in float vMode;
uniform sampler2D uTex;
out vec4 fragColor;
void main() {
	if (vMode > 0.5) {
		float d = length(vUV);
		float aa = max(fwidth(d), 1e-4);
		fragColor = vColor * (1.0 - smoothstep(1.0 - aa, 1.0, d));
		return;
	}
	fragColor = texture(uTex, vUV) * vColor;
}
` + "\x00"

var (
	ready          bool
	prog, vao, vbo uint32
	uSize          int32
	verts          []float32

	// The batch's state: a draw that changes any of it flushes first.
	curTarget *texture
	curClip   image.Rectangle
	curTex    *texture
	curBlend  Blend

	white *Image
)

// Init builds the shader and buffers. Call it once the GL context is
// current and go-gl's gl.Init has run.
func Init() error {
	if ready {
		return nil
	}
	p, err := link(vertSrc, fragSrc)
	if err != nil {
		return err
	}
	prog = p
	uSize = gl.GetUniformLocation(prog, gl.Str("uSize\x00"))
	gl.GenVertexArrays(1, &vao)
	gl.GenBuffers(1, &vbo)
	gl.BindVertexArray(vao)
	gl.BindBuffer(gl.ARRAY_BUFFER, vbo)
	stride := int32(floatsPerV * 4)
	gl.EnableVertexAttribArray(0)
	gl.VertexAttribPointerWithOffset(0, 2, gl.FLOAT, false, stride, 0)
	gl.EnableVertexAttribArray(1)
	gl.VertexAttribPointerWithOffset(1, 2, gl.FLOAT, false, stride, 2*4)
	gl.EnableVertexAttribArray(2)
	gl.VertexAttribPointerWithOffset(2, 4, gl.FLOAT, false, stride, 4*4)
	gl.EnableVertexAttribArray(3)
	gl.VertexAttribPointerWithOffset(3, 1, gl.FLOAT, false, stride, 8*4)
	gl.BindVertexArray(0)
	gl.BindBuffer(gl.ARRAY_BUFFER, 0)
	white = NewImage(1, 1)
	white.t.pix = []byte{255, 255, 255, 255}
	ready = true
	return nil
}

// Ready reports whether Init has run.
func Ready() bool { return ready }

func link(vs, fs string) (uint32, error) {
	compile := func(kind uint32, src string) (uint32, error) {
		s := gl.CreateShader(kind)
		cs, free := gl.Strs(src)
		gl.ShaderSource(s, 1, cs, nil)
		free()
		gl.CompileShader(s)
		var ok int32
		gl.GetShaderiv(s, gl.COMPILE_STATUS, &ok)
		if ok == gl.FALSE {
			var n int32
			gl.GetShaderiv(s, gl.INFO_LOG_LENGTH, &n)
			log := strings.Repeat("\x00", int(n+1))
			gl.GetShaderInfoLog(s, n, nil, gl.Str(log))
			gl.DeleteShader(s)
			return 0, fmt.Errorf("gfx2d shader: %s", strings.TrimRight(log, "\x00"))
		}
		return s, nil
	}
	v, err := compile(gl.VERTEX_SHADER, vs)
	if err != nil {
		return 0, err
	}
	f, err := compile(gl.FRAGMENT_SHADER, fs)
	if err != nil {
		return 0, err
	}
	p := gl.CreateProgram()
	gl.AttachShader(p, v)
	gl.AttachShader(p, f)
	gl.LinkProgram(p)
	gl.DeleteShader(v)
	gl.DeleteShader(f)
	var ok int32
	gl.GetProgramiv(p, gl.LINK_STATUS, &ok)
	if ok == gl.FALSE {
		return 0, fmt.Errorf("gfx2d shader: link failed")
	}
	return p, nil
}

// use makes (dst, src, blend) the batch's state, flushing if it changes.
func use(dst *Image, src *texture, b Blend) {
	if curTarget == dst.t && curClip == dst.bounds && curTex == src && curBlend == b {
		return
	}
	flush()
	curTarget, curClip, curTex, curBlend = dst.t, dst.bounds, src, b
}

// Flush draws the batched vertices. Present and pixel reads call it.
func Flush() { flush() }

func flush() {
	if len(verts) == 0 || curTarget == nil {
		verts = verts[:0]
		return
	}
	t := curTarget
	(&Image{t: t, bounds: curClip}).bindTarget()
	gl.Disable(gl.DEPTH_TEST)
	gl.Disable(gl.CULL_FACE)
	gl.Disable(gl.STENCIL_TEST)
	gl.ColorMask(true, true, true, true)
	gl.Enable(gl.BLEND)
	b := curBlend
	gl.BlendFuncSeparate(glFactor(b.BlendFactorSourceRGB, true), glFactor(b.BlendFactorDestinationRGB, false),
		glFactor(b.BlendFactorSourceAlpha, true), glFactor(b.BlendFactorDestinationAlpha, false))
	gl.BlendEquationSeparate(glOp(b.BlendOperationRGB), glOp(b.BlendOperationAlpha))
	gl.UseProgram(prog)
	gl.Uniform2f(uSize, float32(t.w), float32(t.h))
	gl.ActiveTexture(gl.TEXTURE0)
	gl.BindTexture(gl.TEXTURE_2D, curTex.texID())
	gl.BindVertexArray(vao)
	gl.BindBuffer(gl.ARRAY_BUFFER, vbo)
	gl.BufferData(gl.ARRAY_BUFFER, len(verts)*4, gl.Ptr(verts), gl.STREAM_DRAW)
	gl.DrawArrays(gl.TRIANGLES, 0, int32(len(verts)/floatsPerV))
	gl.BindVertexArray(0)
	gl.BindBuffer(gl.ARRAY_BUFFER, 0)
	gl.UseProgram(0)
	gl.Disable(gl.SCISSOR_TEST)
	verts = verts[:0]
}

func push(x, y, u, v, r, g, b, a, mode float32) {
	verts = append(verts, x, y, u, v, r, g, b, a, mode)
}

// quad pushes two triangles; p are the corners top-left, top-right,
// bottom-left, bottom-right, uv the same corners of the source.
func quad(p [4][2]float32, uv [4][2]float32, r, g, b, a, mode float32) {
	for _, k := range [6]int{0, 1, 2, 2, 1, 3} {
		push(p[k][0], p[k][1], uv[k][0], uv[k][1], r, g, b, a, mode)
	}
}

// DrawImage draws src's bounds with opt.GeoM placing src's top-left corner.
func (i *Image) DrawImage(src *Image, opt *DrawImageOptions) {
	if !ready || src == nil || src.bounds.Empty() || i.bounds.Empty() {
		return
	}
	if opt == nil {
		opt = &DrawImageOptions{}
	}
	use(i, src.t, opt.Blend)
	sb := src.bounds
	w, h := float64(sb.Dx()), float64(sb.Dy())
	var p [4][2]float32
	for k, c := range [4][2]float64{{0, 0}, {w, 0}, {0, h}, {w, h}} {
		x, y := opt.GeoM.Apply(c[0], c[1])
		p[k] = [2]float32{float32(x), float32(y)}
	}
	tw, th := float32(src.t.w), float32(src.t.h)
	u0, v0 := float32(sb.Min.X)/tw, float32(sb.Min.Y)/th
	u1, v1 := float32(sb.Max.X)/tw, float32(sb.Max.Y)/th
	r, g, b, a := opt.ColorScale.rgba()
	quad(p, [4][2]float32{{u0, v0}, {u1, v0}, {u0, v1}, {u1, v1}}, r, g, b, a, modeTex)
}

// DrawTriangles draws indexed triangles textured from src.
func (i *Image) DrawTriangles(vs []Vertex, is []uint16, src *Image, opt *DrawTrianglesOptions) {
	if !ready || src == nil || i.bounds.Empty() {
		return
	}
	if opt == nil {
		opt = &DrawTrianglesOptions{}
	}
	use(i, src.t, opt.Blend)
	tw, th := float32(src.t.w), float32(src.t.h)
	for _, k := range is {
		if int(k) >= len(vs) {
			continue
		}
		v := vs[k]
		push(v.DstX, v.DstY, v.SrcX/tw, v.SrcY/th, v.ColorR*v.ColorA, v.ColorG*v.ColorA, v.ColorB*v.ColorA, v.ColorA, modeTex)
	}
}
