#!/bin/sh
# Release packaging for Linux and macOS (scripts/package_sdk.ps1 is the Windows one).
#
#   sh scripts/package_sdk.sh          # SDK + standalone games, folders and .tar.gz, into dist/
#   sh scripts/package_sdk.sh -notar   # folders only
#
# dist/moonBASIC-<version>-<os>-<arch>/
#   moonbasic            the IDE (macOS: moonBASIC.app, with bin/ inside it)
#   Start Here.html  LICENSE.txt  docs/  examples/  games/  extras/vscode/
#   bin/                 moon, moonsls, Neutralino and its config
#
# Needs Go with a C compiler, Node.js, Python with markdown, curl and unzip.
# Linux also needs the X11/GL/ALSA dev packages (see docs/RELEASE.md).
set -e
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"

version="$(sed -n 's/^const version = "\(.*\)"/\1/p' cmd/moon/main.go)"
os="$(go env GOOS)"
arch="$(go env GOARCH)"
sdk="$root/dist/moonBASIC-$version-$os-$arch"
bin="$sdk/bin"
rm -rf "$sdk"
mkdir -p "$bin"

echo "1. IDE, compiler and language server..."
sh scripts/build_ide.sh
ld="-s -w"
CGO_ENABLED=1 go build -trimpath -ldflags "$ld" -o "$bin/moon" ./cmd/moon
CGO_ENABLED=1 go build -trimpath -ldflags "$ld" -o "$bin/moonsls" ./cmd/moonsls
(cd ide && go build -trimpath -ldflags "$ld" -o "$sdk/moonbasic" .)
cp ide/bin/neutralino-* "$bin/"
cp ide/neutralino.config.json "$bin/"

if [ "$os" = darwin ]; then
  echo "   moonBASIC.app..."
  app="$sdk/moonBASIC.app"
  mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
  mv "$sdk/moonbasic" "$bin" "$app/Contents/MacOS/"
  bin="$app/Contents/MacOS/bin"
  icons="$(mktemp -d)/moonBASIC.iconset"
  mkdir -p "$icons"
  for px in 16 32 128 256 512; do
    sips -z $px $px ide/build/appicon.png --out "$icons/icon_${px}x${px}.png" >/dev/null
    sips -z $((px * 2)) $((px * 2)) ide/build/appicon.png --out "$icons/icon_${px}x${px}@2x.png" >/dev/null
  done
  iconutil -c icns "$icons" -o "$app/Contents/Resources/moonBASIC.icns"
  cat > "$app/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleExecutable</key><string>moonbasic</string>
	<key>CFBundleName</key><string>moonBASIC</string>
	<key>CFBundleIdentifier</key><string>io.github.CharmingBlaze.moonBASIC</string>
	<key>CFBundlePackageType</key><string>APPL</string>
	<key>CFBundleShortVersionString</key><string>$version</string>
	<key>CFBundleVersion</key><string>$version</string>
	<key>CFBundleIconFile</key><string>moonBASIC.icns</string>
	<key>NSHighResolutionCapable</key><true/>
	<key>LSMinimumSystemVersion</key><string>12.0</string>
</dict>
</plist>
PLIST
  # Ad-hoc signature: not notarized, so a downloaded copy still needs right-click > Open once
  codesign --force --deep -s - "$app"
fi

echo "2. Pages, examples, games, extras..."
python3 scripts/docs_to_html.py docs "$sdk"
skip="--exclude=shots/ --exclude=node_modules/ --exclude=dist/ --exclude=*.flag --exclude=run.out.txt --exclude=run.err.txt --exclude=*.log --exclude=imgui.ini --exclude=.moonbasic_run.mb"
rsync -a $skip examples/ "$sdk/examples/"
rsync -a $skip games/ "$sdk/games/"
mkdir -p "$sdk/extras"
rsync -a $skip editors/vscode/ "$sdk/extras/vscode/"
cp LICENSE "$sdk/LICENSE.txt"

echo "3. Standalone games, packaged by the SDK's own moon (no Go)..."
outputs="$sdk"
for g in "hunter:Greenwood" "black_veil:TheBlackVeil"; do
  dir="games/${g%%:*}"
  out="$root/dist/${g##*:}-$version-$os-$arch"
  rm -rf "$out"
  MOON_BUILD_PREBUILT=1 "$bin/moon" build "$dir/main.mb" -o "$out" -profile release
  [ -f "$dir/HOW_TO_PLAY.txt" ] && cp "$dir/HOW_TO_PLAY.txt" "$out/"
  outputs="$outputs $out"
done

if [ "$1" != "-notar" ]; then
  echo "4. Archives..."
  for o in $outputs; do
    COPYFILE_DISABLE=1 tar -C "$(dirname "$o")" -czf "$o.tar.gz" "$(basename "$o")"
  done
fi
echo "Done:"
for o in $outputs; do echo "  $o"; done
