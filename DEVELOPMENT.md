# Development

Public name: **moonBASIC**. Module path: `moonbasic`. CLI binary: `moon` (`moon.exe` on Windows), built from `./cmd/moon`. Language server: `moonsls`, built from `./cmd/moonsls`. Go 1.25+ (see `go.mod`).

## Prerequisites

- Go toolchain
- For `go build ./cmd/moon`: a C compiler (MinGW-w64 `gcc` on Windows) and an OpenGL driver. G3N, Ebiten, cimgui-go, and Flecs use CGO.
- Optional: `golangci-lint` for the config in `.golangci.yml`

### Windows

MinGW `gcc` on `PATH`. Dist copies `libc++.dll` and `libunwind.dll` (ImGui) from `third_party/windows/`. Audio is Oto — no OpenAL DLL.

`moon build game.mb -o dist` copies `third_party/windows` DLLs into `dist\`. Zip `dist` and run from that folder. See [docs/RELEASE.md](docs/RELEASE.md). OpenGL, UCRT, and `dbghelp.dll` come from Windows.

### Linux

A C compiler plus OpenGL headers (`gcc`, `libgl1-mesa-dev`, `xorg-dev`, `libasound2-dev` on Ubuntu). Audio is Oto — no `libopenal1`. `sh scripts/build.sh` builds `moon` and `moonsls`; `sh scripts/build_ide.sh` adds the IDE (needs Node 22, `curl` and `unzip`); `sh scripts/package_sdk.sh` makes the SDK.

Jolt's static libraries are built with GCC 13 link-time optimization, so link with GCC 13 (Ubuntu 24.04's default). GCC 14 and later refuse those objects: install `gcc-13` and set `CC=gcc-13 CXX=g++-13`, or build with `-tags nojolt`. `go run ./internal/joltstage/cmd/stagejolt` (part of `build.sh`) copies the libraries into `third_party/jolt/<os>_<arch>`. Linux arm64 is not supported yet: cimgui-go ships no library for it.

With no display, run under a virtual one (`xvfb-run -a ./moon examples/bounce.mb`), or use `./moon run -headless game.mb` for no window at all. `MOON_SMOKE_FRAMES=10` runs ten frames and exits non-zero on GL errors, as CI does.

### macOS

Xcode command-line tools. Audio is Oto — no `brew install openal-soft`. Same scripts as Linux; `package_sdk.sh` wraps the IDE in `moonBASIC.app`, and `moon build` makes a `.app` for each game. Apple silicon links Jolt; Intel Macs use the software physics fallback (jolt-go has no `darwin_amd64` library). OpenGL is Apple's 4.1 core: deprecated, but present.

## Test (no window)

`go test ./internal/...` does not open a display. `internal/runtime` tests need CGO (same as `go build ./cmd/moon`). Language packages do not.

```powershell
go test ./internal/...
go vet  ./internal/lex ./internal/parse ./internal/interp ./internal/value ./internal/ast ./internal/geo ./internal/phys2d ./internal/phys3d ./internal/netenet ./internal/lsp
```

Or:

```powershell
.\scripts\test.ps1
```

```sh
./scripts/test.sh
```

## Smoke test the examples (needs a GPU)

`moon smoke` runs every program in `examples/` (or the folder or file you name) for 180 frames each. The 3D window is hidden and never takes focus. It reports GL errors, crashes, and programs still running at the time limit, and exits 1 if any did. "ended" means a program finished on its own first. CI has no GPU, so run it locally after a rendering change.

```powershell
go build -o moon.exe ./cmd/moon
.\moon.exe smoke
.\moon.exe smoke -run water -frames 300
```

Under the hood it sets environment switches you can use yourself, for example for a benchmark that shares the desktop:

| Variable | Effect |
| --- | --- |
| `MOON_SMOKE_FRAMES=n` | Stop after `n` frames. Exit 0 clean, 3 if any GL error was seen |
| `MOON_SHOT=n:path` | Save frame `n` as a PNG (2D, 3D, and the scene editor) |
| `MOON_EDITOR_SELECT=name` | `moon edit` selects that entity at start |
| `MOON_HIDDEN=1` | Create the 3D window hidden and unfocused |
| `MOON_NO_GRAB=1` | `HidePointer`, `MoveMouse`, `SetCursorMode`, free look, and `FocusWindow` leave the pointer and focus alone |
| `MOON_DEBUG=1` | `DebugLog` prints without `-debug` (the IDE sets it for every run) |

Texture units for the hand-bound samplers live in `internal/runtime/texunits.go`. `TestTextureUnitsDoNotClash` fails if a shader declares a sampler without a unit there, or if two samplers in one program share a unit.

## Build the CLI

```powershell
go build -o moon.exe ./cmd/moon
Copy-Item third_party\windows\*.dll .
.\moon.exe examples\hello_console.mb
.\moon.exe examples\spinning_cube.mb
.\moon.exe examples\platform2d.mb
```

```powershell
.\scripts\build.ps1
```

`scripts/build.ps1` builds `moon.exe` and copies `third_party/windows/*.dll` beside it.

## IDE

The IDE window is [Neutralino](https://neutralino.js.org/). The Go process in `ide/` serves the Svelte app and the editor API. It does not use Wails.

```powershell
.\scripts\build_ide.ps1
.\moonbasic.exe
```

`go build -o moonbasic.exe .` from `ide/` is a normal Go build. The Neutralino binary is `ide/bin/neutralino-win_x64.exe`.

Ctrl+F5 debugs: the IDE runs `moon.exe <file> -debug -debugjson -break ...`, reads one `@debug {json}` line per pause from stderr, and writes `c` / `n` / `s` / `o` / `p expr` / `b line` / `q` to its stdin. See [docs/LANGUAGE.md](docs/LANGUAGE.md#debugging).

```powershell
.\moon.exe build examples\hello_console.mb -o dist
```

`dist\` then has `moon.exe`, the `.mb`, and `libc++.dll` + `libunwind.dll`. Run from `dist\`.

## Optional build tags

| Tag | Effect |
| --- | --- |
| (default) | 3D physics: native Jolt on Windows, Linux amd64/arm64, and macOS ARM. Other OS/arch: software fallback. Net: UDP. |
| `nojolt` | Software 3D physics fallback (`PhysicsBackend$()` = `fallback`; no Jolt CGO) |
| `enet` | Link [go-enet](https://github.com/codecat/go-enet). On Windows this needs `libenet` (the module ships `enet.lib` for MSVC, not MinGW). |

```powershell
go build -tags enet -o moon.exe ./cmd/moon
```

## Layout

```
cmd/moon              CLI source. Binary is moon.exe (`moon lsp` = language server)
cmd/moonsls            Language server only (stdio, no CGO)
internal/lsp        JSON-RPC LSP (diagnostics, hover, completion, symbols)
internal/lex        lexer
internal/parse      parser
internal/ast        syntax tree
internal/interp     tree-walk + Flip yield
internal/value      dynamic values
internal/runtime    Blitz commands, G3N, Ebiten
internal/phys3d     Jolt / fallback
internal/phys2d     Chipmunk (jakecoffman/cp)
internal/netenet    UDP host; ENet with -tags enet. Lobby and LAN beacons are internal/runtime
examples            .mb programs
docs                language, commands, architecture
scripts             PowerShell / sh helpers
```

## Adding a command

1. Implement the handler in `internal/runtime` (`commands.go`, `commands_2d.go`, `commands_phys.go`, `commands_net.go`, `net_session.go`, `commands_anim.go`, `commands_fx.go`, `commands_tiles.go`).
2. Register the lowercase name in that file’s map and merge it from `commandTable()`.
3. Document it in `docs/COMMANDS.md`. Network commands also go in `docs/NETWORK.md`.
4. Prefer a tiny `examples/*.mb` if the command is user-visible.
5. Regenerate the IDE's command data with `go run tools/gen_commands_json.go`. It rebuilds `ide/frontend/src/lib/data/commands.json` (completion, hover, and command search) from `docs/COMMANDS.md`; rebuild the IDE to ship it. The language server reads `docs/COMMANDS.md` directly.
6. Tick the feature in [docs/ROADMAP.md](docs/ROADMAP.md) if it closes an item there, then `go run tools/roadmap_counts.go` to recount it.
