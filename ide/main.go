package main

import (
	"embed"
	"fmt"
	"io/fs"
	"net"
	"net/http"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
)

//go:embed all:frontend/dist
var distEmbed embed.FS

func main() {
	app := NewApp()
	app.startLanguageServer()
	defer app.shutdown()

	dist, err := fs.Sub(distEmbed, "frontend/dist")
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
	go func() {
		_ = http.Serve(ln, app.handler(dist))
	}()

	bin, err := findNeutralino()
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
	configDir, err := findNeutralinoConfig()
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
	origin := "http://" + ln.Addr().String() + "/"
	args := []string{"--path=" + configDir, "--url=" + origin, "--load-dir-res", "--document-root=/resources/", "--enable-server", "--enable-native-api"}
	if runtime.GOOS != "windows" {
		// Borderless move/resize is Win32 code (winctrl_windows.go); elsewhere the OS frame does it.
		args = append(args, "--window-borderless=false")
	}
	cmd := exec.Command(bin, args...)
	cmd.Dir = configDir
	cmd.Stdout = os.Stdout
	cmd.Stderr = os.Stderr
	app.neuCmd = cmd
	if err := cmd.Start(); err != nil {
		fmt.Fprintln(os.Stderr, "Neutralino:", err)
		os.Exit(1)
	}
	if err := cmd.Wait(); err != nil {
		fmt.Fprintln(os.Stderr, "Neutralino:", err)
		os.Exit(1)
	}
}

// neutralinoName is the Neutralino release binary for this OS and CPU.
func neutralinoName() string {
	switch runtime.GOOS {
	case "windows":
		return "neutralino-win_x64.exe"
	case "darwin":
		return "neutralino-mac_universal"
	}
	if runtime.GOARCH == "arm64" {
		return "neutralino-linux_arm64"
	}
	return "neutralino-linux_x64"
}

func findNeutralino() (string, error) {
	name := neutralinoName()
	var candidates []string
	if exe, err := os.Executable(); err == nil {
		dir := filepath.Dir(exe)
		candidates = append(candidates,
			filepath.Join(dir, name),
			filepath.Join(dir, "bin", name),
		)
	}
	if root := findRepoRoot(); root != "" {
		candidates = append(candidates, filepath.Join(root, "ide", "bin", name))
	}
	for _, p := range candidates {
		if st, err := os.Stat(p); err == nil && !st.IsDir() {
			return p, nil
		}
	}
	return "", fmt.Errorf("%s not found. Run scripts/build_ide.ps1 (Windows) or scripts/build_ide.sh", name)
}

func findNeutralinoConfig() (string, error) {
	var candidates []string
	if root := findRepoRoot(); root != "" {
		candidates = append(candidates, filepath.Join(root, "ide"))
	}
	if exe, err := os.Executable(); err == nil {
		candidates = append(candidates, filepath.Join(filepath.Dir(exe), "bin"), filepath.Dir(exe))
	}
	for _, dir := range candidates {
		if _, err := os.Stat(filepath.Join(dir, "neutralino.config.json")); err == nil {
			return dir, nil
		}
	}
	return "", fmt.Errorf("neutralino.config.json not found next to the IDE")
}
