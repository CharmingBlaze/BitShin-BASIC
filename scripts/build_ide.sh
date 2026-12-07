#!/bin/sh
# IDE build for Linux and macOS (scripts/build_ide.ps1 is the Windows one).
set -e
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"

case "$(uname -s)" in
  Darwin) neu_name=neutralino-mac_universal ;;
  *) case "$(uname -m)" in
       aarch64|arm64) neu_name=neutralino-linux_arm64 ;;
       *) neu_name=neutralino-linux_x64 ;;
     esac ;;
esac

echo "1. Building moon and moonsls..."
sh scripts/build.sh

neu="$root/ide/bin/$neu_name"
if [ ! -f "$neu" ]; then
  echo "2. Downloading Neutralino 6.10.0..."
  tmp="$(mktemp -d)"
  curl -fsSL -o "$tmp/neu.zip" https://github.com/neutralinojs/neutralinojs/releases/download/v6.10.0/neutralinojs-v6.10.0.zip
  unzip -q "$tmp/neu.zip" -d "$tmp/neu"
  found="$(find "$tmp/neu" -name "$neu_name" -type f | head -n 1)"
  [ -n "$found" ] || { echo "$neu_name was not in the Neutralino zip" >&2; exit 1; }
  mkdir -p "$root/ide/bin"
  cp "$found" "$neu"
  chmod +x "$neu"
  rm -rf "$tmp"
fi

echo "3. Building IDE frontend..."
cd "$root/ide/frontend"
[ -d node_modules ] || npm ci
npm run build

echo "4. Compiling IDE..."
cd "$root/ide"
go build -o "$root/moonbasic" .
cp "$neu" "$root/$neu_name"
cp "$root/ide/neutralino.config.json" "$root/neutralino.config.json"
echo "Built moonbasic"
