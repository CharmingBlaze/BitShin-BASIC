package runtime

import (
	"fmt"
	"runtime"
	"time"


	"moonbasic/internal/value"
)

// hopJob is one runtime command sent from a compiled script goroutine to the
// thread that owns the window.
type hopJob struct {
	name string
	args []value.Value
	resp chan hopResult
}

type hopResult struct {
	v   value.Value
	err error
}

// Play runs a compiled program. The script runs beside the window thread so
// Flip, Delay, WaitKey, and WaitTimer present real frames. Graphics calls hop
// onto this thread because OpenGL must run there.
func (w *World) Play(body func(*World)) {
	if w == nil || body == nil {
		return
	}
	w.playing = true
	w.hopCh = make(chan hopJob)
	w.hostDead = make(chan struct{})
	done := make(chan struct{})
	go func() {
		defer close(done)
		defer func() {
			if r := recover(); r != nil {
				fmt.Println("runtime:", r)
			}
		}()
		body(w)
	}()
	defer close(w.hostDead)
	w.serve(done)
}

// Running reports whether a compiled game loop should keep going.
// Window close and EndGraphics clear it.
func (w *World) Running() bool {
	if w == nil {
		return false
	}
	return !w.quitSeen.Load()
}

func (w *World) requestQuit() {
	w.quit = true
	w.quitSeen.Store(true)
}

func (w *World) hopCall(name string, args []value.Value) (value.Value, error) {
	resp := make(chan hopResult, 1)
	job := hopJob{name: name, args: args, resp: resp}
	select {
	case w.hopCh <- job:
	case <-w.hostDead:
		return value.Value{}, fmt.Errorf("graphics host stopped")
	}
	select {
	case r := <-resp:
		return r.v, r.err
	case <-w.hostDead:
		return value.Value{}, fmt.Errorf("graphics host stopped")
	}
}

func (w *World) serve(done <-chan struct{}) {
	runtime.LockOSThread()
	defer w.shutdownGraphics()
	for {
		select {
		case <-done:
			return
		case job := <-w.hopCh:
			w.onHost = true
			v, err := w.callDirect(job.name, job.args)
			w.onHost = false
			reply(job, v, err)
		}
	}
}

func reply(job hopJob, v value.Value, err error) {
	if job.resp == nil {
		return
	}
	job.resp <- hopResult{v: v, err: err}
}

func (w *World) shutdownGraphics() {
	if w.app == nil {
		return
	}
	if w.app.beforeDestroy != nil {
		w.app.beforeDestroy()
	}
	w.app.Destroy()
	w.app = nil
}

// present3DRest renders and swaps one 3D frame. tickDelta and markFlip run first
// so DeltaTime matches the interpreter: the script reads the previous frame's delta.
func (w *World) present3DRest() {
	if w.app == nil || w.quit {
		return
	}
	w.noteMouse()
	w.loopFrames++
	if !w.presentOK {
		w.drainPhantomQuit()
	}
	w.tickFX()
	func() {
		defer func() {
			if r := recover(); r != nil {
				fmt.Println("RenderWorld: panic", r)
			}
		}()
		w.render(w.app.rend)
	}()
	// Poll before the close check. Checking first sees ShouldClose false,
	// arms closeReady, then the first PollEvents sets the creation close
	// flag and the next Flip quits the built game.
	w.app.swapOnce()
	if w.windowWantsClose() {
		w.requestQuit()
		return
	}
	if !w.presentOK {
		w.latchHeldKeys()
		w.drainPhantomQuit()
		if w.heldAtFlip[KeyEscape] || w.keys[KeyEscape] {
			w.escapeLatch = true
			w.clearHeldKey(KeyEscape)
			w.heldAtFlip[KeyEscape] = true
		}
		w.presentOK = true
	}
	w.clearFrameText()
	w.draws = w.draws[:0]
}

func (w *World) pumpDelay(ms int) (value.Value, error) {
	if ms <= 0 {
		return value.Num(0), nil
	}
	deadline := time.Now().Add(time.Duration(ms) * time.Millisecond)
	for time.Now().Before(deadline) && w.Running() {
		w.tickDelta(0)
		w.markFlip()
		w.present3DRest()
	}
	return value.Num(0), nil
}

func (w *World) pumpWaitKey() (value.Value, error) {
	for w.Running() {
		w.tickDelta(0)
		w.markFlip()
		w.present3DRest()
		if code, ok := w.takeKeyHit(); ok {
			return value.Num(float64(code)), nil
		}
	}
	return value.Num(0), nil
}

func (w *World) pumpWaitTimer(id int) (value.Value, error) {
	for w.Running() {
		if v, ok := w.takeTimer(id); ok {
			return value.Num(v), nil
		}
		w.tickDelta(0)
		w.markFlip()
		w.present3DRest()
	}
	return value.Num(0), nil
}

func (w *World) takeKeyHit() (int, bool) {
	for code, hit := range w.hits {
		if !hit || w.heldAtFlip[code] {
			continue
		}
		w.hits[code] = false
		return code, true
	}
	return 0, false
}

func (w *World) takeTimer(id int) (float64, bool) {
	t := w.timers[id]
	if t == nil {
		return 0, true
	}
	total := int64(time.Since(t.start).Seconds() * t.hz)
	pending := total - t.consumed
	if pending <= 0 {
		return 0, false
	}
	t.consumed = total
	return float64(pending), true
}
