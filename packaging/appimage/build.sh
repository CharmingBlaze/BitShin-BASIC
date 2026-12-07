#!/bin/sh
# AppImage of the Linux SDK: one file that runs on most x86_64 distros.
#
#   sh scripts/package_sdk.sh -notar
#   sh packaging/appimage/build.sh dist/moonBASIC-*-linux-amd64
#
# Writes dist/moonBASIC-x86_64.AppImage. Needs appimagetool on PATH or in
# $APPIMAGETOOL; without it, it downloads the current release.
#
# The IDE window is Neutralino on the host's WebKitGTK (libwebkit2gtk-4.1),
# and games use the host's GL, X11 and ALSA, as with the tarball.
#
#   ./moonBASIC-x86_64.AppImage              the IDE
#   ./moonBASIC-x86_64.AppImage moon run x.mb  the command line
set -eu
sdk=${1:?usage: build.sh <linux SDK folder> [output]}
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-dist/moonBASIC-x86_64.AppImage}
id=io.github.CharmingBlaze.moonBASIC

app=$(mktemp -d)/moonBASIC.AppDir
mkdir -p "$app/usr/lib/moonbasic"
cp -r "$sdk"/. "$app/usr/lib/moonbasic/"
cp "$here/../flatpak/$id.desktop" "$here/../flatpak/$id.png" "$app/"
ln -s "$id.png" "$app/.DirIcon"
cat > "$app/AppRun" <<'EOF'
#!/bin/sh
d="$APPDIR/usr/lib/moonbasic"
case "${1:-}" in
  moon|moonsls) t=$1; shift; exec "$d/bin/$t" "$@" ;;
esac
exec "$d/moonbasic" "$@"
EOF
chmod +x "$app/AppRun"

tool=${APPIMAGETOOL:-$(command -v appimagetool || true)}
if [ -z "$tool" ]; then
  tool=$(dirname "$app")/appimagetool
  curl -fsSL -o "$tool" https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage
  chmod +x "$tool"
fi
mkdir -p "$(dirname "$out")"
# Extract-and-run: CI runners and containers often have no FUSE.
ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$tool" "$app" "$out"
echo "wrote $out"
