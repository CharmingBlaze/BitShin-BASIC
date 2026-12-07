# go-gl/glfw v3.3, renamed

A copy of `github.com/go-gl/glfw/v3.3/glfw@v0.0.0-20210410170116-ea3d685f79fb`
(go.mod `replace`) with every C symbol it defines prefixed: `glfw*` and `_glfw*` became `gogl_…`,
the `go…CB` callbacks `gogl_go…CB`, and the Cocoa classes `GLFW…` `GoglGLFW…`.
The Go API is unchanged. The prefixes let it link beside Ebiten's own GLFW;
2D no longer uses Ebiten, so they are no longer needed, but they do no harm.
The copy stays for the two fixes below; once upstream has them (or they are
not needed), G3N can use upstream go-gl/glfw again and this folder can go.

Two fixes on top, marked `moonBASIC:` in the source:
- `glfw/src/nsgl_context.m`: when macOS has no hardware-accelerated OpenGL
  pixel format (a VM, a remote session), retry without that requirement so
  Apple's software renderer can serve.
- `window.go`: `CreateWindow` returns `FormatUnavailable` as an error instead
  of printing "Please report this bug in the Go package".

To redo it on a new version, copy the module here and run the same renames
(`\b(_glfw\w*|glfw[A-Z]\w*|go\w+CB)\b` and the `@interface GLFW…` classes)
over its .c, .h, .m, and .go files.
