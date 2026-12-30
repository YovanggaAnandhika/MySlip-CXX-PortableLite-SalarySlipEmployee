#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

read_json_field() {
  local key="$1"
  sed -n "s/.*\"${key}\"[[:space:]]*:[[:space:]]*\"\([^\"]*\)\".*/\1/p" app.config.json | head -n 1
}

APP_TARGET="$(read_json_field appTarget)"
APP_NAME="$(read_json_field appName)"
RAW_ARCH="$(uname -m)"
if [ "$RAW_ARCH" = "arm64" ]; then
  OS_ARCH="macos-silicon"
else
  OS_ARCH="macos-intel"
fi

BUILD_APP="${ROOT_DIR}/.build/macos/${APP_TARGET}.app"
DIST_DIR="${ROOT_DIR}/dist/macos"
DMG_STAGE="${ROOT_DIR}/.build/macos/.dmg-stage"
STAGE_APP="${DMG_STAGE}/${APP_NAME}.app"
OUT_DMG="${DIST_DIR}/${APP_TARGET}-${OS_ARCH}.dmg"

MACDEPLOYQT="$(command -v macdeployqt || true)"
if [ -z "$MACDEPLOYQT" ] && [ -x "/opt/homebrew/opt/qt/bin/macdeployqt" ]; then
  MACDEPLOYQT="/opt/homebrew/opt/qt/bin/macdeployqt"
fi

if [ ! -d "$BUILD_APP" ]; then
  echo "Error: $BUILD_APP not found. Run 'make build' first." >&2
  exit 1
fi

if [ -z "$MACDEPLOYQT" ]; then
  echo "Error: macdeployqt not found in PATH or /opt/homebrew/opt/qt/bin." >&2
  exit 1
fi

echo "[1/4] Preparing staging app bundle..."
rm -rf "$DIST_DIR" "$DMG_STAGE"
mkdir -p "$DIST_DIR" "$DMG_STAGE"
cp -R "$BUILD_APP" "$STAGE_APP"

# Pre-stage transitive Homebrew dylibs so macdeployqt resolves all @rpath entries cleanly
if [ -f "/opt/homebrew/opt/brotli/lib/libbrotlicommon.1.dylib" ]; then
  mkdir -p "$STAGE_APP/Contents/lib"
  cp /opt/homebrew/opt/brotli/lib/libbrotlicommon.1.dylib "$STAGE_APP/Contents/lib/"
fi

echo "[2/4] Bundling Qt & dylib frameworks with macdeployqt..."
"$MACDEPLOYQT" "$STAGE_APP" -always-overwrite -no-plugins
rm -rf "$STAGE_APP/Contents/lib"

QT_PLUGINS_DIR="/opt/homebrew/share/qt/plugins"
if [ -d "$QT_PLUGINS_DIR" ]; then
  for rel in \
    platforms/libqcocoa.dylib \
    styles/libqmacstyle.dylib \
    imageformats/libqjpeg.dylib \
    imageformats/libqsvg.dylib \
    imageformats/libqico.dylib \
    iconengines/libqsvgicon.dylib \
    tls/libqopensslbackend.dylib
  do
    if [ -f "$QT_PLUGINS_DIR/$rel" ]; then
      mkdir -p "$STAGE_APP/Contents/PlugIns/$(dirname "$rel")"
      cp "$QT_PLUGINS_DIR/$rel" "$STAGE_APP/Contents/PlugIns/$rel"
    fi
  done
fi

echo "[3/4] Ad-hoc signing app bundle..."
codesign --force --deep --sign - "$STAGE_APP" 2>&1 | grep -v "replacing existing signature" || true

echo "[4/4] Creating DMG image: $OUT_DMG"
ln -s /Applications "$DMG_STAGE/Applications"
diskutil image create from "$DMG_STAGE" --volumeName "$APP_NAME" --format UDZO "$OUT_DMG" >/dev/null
rm -rf "$DMG_STAGE"

echo "[DIST] macOS dmg : $OUT_DMG"
