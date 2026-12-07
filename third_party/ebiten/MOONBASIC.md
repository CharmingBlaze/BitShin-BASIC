# Ebiten v2.9.9, patched

A copy of `github.com/hajimehoshi/ebiten/v2@v2.9.9` (go.mod `replace`),
without its `examples/`, tests, and `testdata/`.

One change, in `internal/ui/ui.go` and `internal/ui/run.go`: Ebiten opens GLFW
in a package `init`, and upstream panics when that fails. On Linux with no X
display (a server, CI, SSH) that killed every moonBASIC program at startup,
including `moon build`, `moon -headless`, and `moonsls`. Here the error is kept
in `UserInterface.initErr` and `Run` returns it, so only opening a 2D window
fails. `moonbasic.go` adds `ebiten.InitError()`, which moonBASIC checks before
it opens a 2D window. Search for `moonBASIC` to find the lines.

To move to a new Ebiten version, copy it here the same way and repeat that patch.
