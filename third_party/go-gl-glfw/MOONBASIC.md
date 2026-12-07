# go-gl/glfw v3.3, renamed

A copy of `github.com/go-gl/glfw/v3.3/glfw@v0.0.0-20210410170116-ea3d685f79fb`
(go.mod `replace`) with every C symbol it defines prefixed, so it links beside
Ebiten's own GLFW on Linux and macOS: `glfw*` and `_glfw*` became `gogl_…`, the
`go…CB` callbacks `gogl_go…CB`, and the Cocoa classes `GLFW…` `GoglGLFW…`.
The Go API is unchanged.

To redo it on a new version, copy the module here and run the same renames
(`\b(_glfw\w*|glfw[A-Z]\w*|go\w+CB)\b` and the `@interface GLFW…` classes)
over its .c, .h, .m, and .go files.
