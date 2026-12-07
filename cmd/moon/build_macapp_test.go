package main

import (
	"encoding/binary"
	"image"
	"image/png"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestMacAppBundle(t *testing.T) {
	dir := t.TempDir()
	iconPath := filepath.Join(dir, "icon.png")
	f, err := os.Create(iconPath)
	if err != nil {
		t.Fatal(err)
	}
	if err := png.Encode(f, image.NewRGBA(image.Rect(0, 0, 64, 64))); err != nil {
		t.Fatal(err)
	}
	f.Close()

	app, macOS := macAppDirs(dir, "Star Game")
	if macOS != filepath.Join(dir, "Star Game.app", "Contents", "MacOS") {
		t.Fatalf("MacOS dir %s", macOS)
	}
	o := buildOpts{exeName: "Star Game", appName: "Star & Game", version: "1.2.0", icon: iconPath}
	if err := writeMacAppInfo(app, o); err != nil {
		t.Fatal(err)
	}
	plist, _ := os.ReadFile(filepath.Join(app, "Contents", "Info.plist"))
	for _, want := range []string{"<string>Star Game</string>", "Star &amp; Game", "com.moonbasic.StarGame", "1.2.0", "icon.icns"} {
		if !strings.Contains(string(plist), want) {
			t.Errorf("Info.plist lacks %q", want)
		}
	}
	icns, _ := os.ReadFile(filepath.Join(app, "Contents", "Resources", "icon.icns"))
	if string(icns[:4]) != "icns" || int(binary.BigEndian.Uint32(icns[4:8])) != len(icns) || string(icns[8:12]) != "ic08" {
		t.Fatalf("bad icns header % x", icns[:12])
	}
}

func TestBootSidecar(t *testing.T) {
	bootScript, bootProfile, bootHeadless = "", "", ""
	defer func() { bootScript, bootProfile, bootHeadless = "", "", "" }()
	parseBootPayload("script=main.mb\nprofile=release\nheadless=1\n")
	if bootScript != "main.mb" || bootProfile != "release" || bootHeadless != "1" {
		t.Fatalf("got %q %q %q", bootScript, bootProfile, bootHeadless)
	}
}
