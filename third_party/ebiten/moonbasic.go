package ebiten

import "github.com/hajimehoshi/ebiten/v2/internal/ui"

// InitError is why Ebiten could not start its window system, such as no X
// display on Linux, or nil. moonBASIC checks it before opening a 2D window.
func InitError() error {
	return ui.Get().InitError()
}
