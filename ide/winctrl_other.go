//go:build !windows

package main

import "os/exec"

func (a *App) WindowMinimise()          {}
func (a *App) WindowToggleMaximise()    {}
func (a *App) WindowStartResize(string) {}
func (a *App) WindowStartMove()         {}
func (a *App) WindowClose()             {}

func raiseProcessWindows(int) {}

func killProcessTree(pid int) {}

func noConsole(*exec.Cmd) {}

// winRect matches the Windows one so App can hold a saved window rectangle.
type winRect struct {
	Left, Top, Right, Bottom int32
}
