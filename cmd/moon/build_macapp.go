package main

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"html"
	"image"
	"image/png"
	"os"
	"path/filepath"

	xdraw "golang.org/x/image/draw"
)

// A macOS build is a Name.app: the binary, scripts, and assets go in
// Contents/MacOS (the runtime reads them beside the binary), Info.plist and
// the icon in Contents.

// macAppDirs returns the .app folder and the Contents/MacOS folder inside it.
func macAppDirs(outDir, exeName string) (app, macOS string) {
	app = filepath.Join(outDir, exeName+".app")
	return app, filepath.Join(app, "Contents", "MacOS")
}

func writeMacAppInfo(app string, o buildOpts) error {
	res := filepath.Join(app, "Contents", "Resources")
	if err := os.MkdirAll(res, 0o755); err != nil {
		return err
	}
	iconKey := ""
	if o.icon != "" {
		icns, err := icnsFromImage(o.icon)
		if err != nil {
			return fmt.Errorf("icon %s: %w", o.icon, err)
		}
		if err := os.WriteFile(filepath.Join(res, "icon.icns"), icns, 0o644); err != nil {
			return err
		}
		iconKey = "\t<key>CFBundleIconFile</key><string>icon.icns</string>\n"
	}
	esc := html.EscapeString
	version := firstNonEmpty(o.version, "1.0.0")
	plist := `<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleExecutable</key><string>` + esc(o.exeName) + `</string>
	<key>CFBundleName</key><string>` + esc(firstNonEmpty(o.appName, o.exeName)) + `</string>
	<key>CFBundleIdentifier</key><string>com.moonbasic.` + esc(bundleIDPart(o.exeName)) + `</string>
	<key>CFBundlePackageType</key><string>APPL</string>
	<key>CFBundleShortVersionString</key><string>` + esc(version) + `</string>
	<key>CFBundleVersion</key><string>` + esc(version) + `</string>
	<key>NSHighResolutionCapable</key><true/>
	<key>LSMinimumSystemVersion</key><string>12.0</string>
` + iconKey + `</dict>
</plist>
`
	return os.WriteFile(filepath.Join(app, "Contents", "Info.plist"), []byte(plist), 0o644)
}

// bundleIDPart keeps the letters, digits, and dashes a bundle identifier allows.
func bundleIDPart(name string) string {
	out := []rune{}
	for _, r := range name {
		if r >= 'a' && r <= 'z' || r >= 'A' && r <= 'Z' || r >= '0' && r <= '9' || r == '-' {
			out = append(out, r)
		}
	}
	if len(out) == 0 {
		return "game"
	}
	return string(out)
}

// icnsFromImage makes an .icns with PNG entries at 256 (ic08) and 512 (ic09)
// pixels, which macOS scales for every other size.
func icnsFromImage(path string) ([]byte, error) {
	if filepath.Ext(path) == ".icns" {
		return os.ReadFile(path)
	}
	f, err := os.Open(path)
	if err != nil {
		return nil, err
	}
	defer f.Close()
	src, _, err := image.Decode(f)
	if err != nil {
		return nil, err
	}
	var body bytes.Buffer
	for _, e := range []struct {
		kind string
		size int
	}{{"ic08", 256}, {"ic09", 512}} {
		dst := image.NewRGBA(image.Rect(0, 0, e.size, e.size))
		xdraw.CatmullRom.Scale(dst, dst.Bounds(), src, src.Bounds(), xdraw.Over, nil)
		var p bytes.Buffer
		if err := png.Encode(&p, dst); err != nil {
			return nil, err
		}
		body.WriteString(e.kind)
		_ = binary.Write(&body, binary.BigEndian, uint32(8+p.Len()))
		body.Write(p.Bytes())
	}
	var out bytes.Buffer
	out.WriteString("icns")
	_ = binary.Write(&out, binary.BigEndian, uint32(8+body.Len()))
	out.Write(body.Bytes())
	return out.Bytes(), nil
}
