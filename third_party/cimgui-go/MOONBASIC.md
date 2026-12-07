# cimgui-go v1.6.0, built from source

A trimmed copy of `github.com/AllenDang/cimgui-go@v1.6.0` (go.mod `replace`):
only the packages moonBASIC imports (`imgui`, `imguizmo`, `impl/opengl3`,
`internal`, `utils`) and the C++ sources they need under `cwrappers/`.
Upstream links a prebuilt `lib/<os>/<arch>/cimgui.a` and has none for Linux
arm64; this copy compiles Dear ImGui, cimgui, ImGuizmo and the OpenGL 3
backend through cgo instead, on every platform, so it adds no binaries.

Changes from upstream:
- The `LDFLAGS` lines in each `cflags.go` are gone. `imgui/cimgui_src.cpp`,
  `imguizmo/cimguizmo_src.cpp` and `impl/opengl3/impl_src.cpp` include the
  sources `lib/CMakeLists.txt` built into `cimgui.a` (minus implot, imnodes,
  markdown, ColorTextEdit, and the GLFW and SDL backends, which moonBASIC does
  not use). `imguizmo` and `impl/opengl3` get `-I` for `cwrappers/imgui`.
- `internal.WrapString` and `WrapStringList` take `~int8 | ~uint8`: C `char`
  is unsigned on arm64 Linux.
- `go.mod` has no requirements; `imgui/dummy.go` and the test are dropped.

To redo it on a new version, copy the same files from the module and repeat
these changes.
