#!/usr/bin/env bash
set -euo pipefail
export PATH="/usr/bin:/clangarm64/bin:/ucrt64/bin:/c/msys64/usr/bin:/c/msys64/clangarm64/bin:/c/msys64/ucrt64/bin:${PATH}"

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

read_json_field() {
  local key="$1"
  sed -n "s/.*\"${key}\"[[:space:]]*:[[:space:]]*\"\([^\"]*\)\".*/\1/p" app.config.json | head -n 1
}

APP_TARGET="$(read_json_field appTarget)"
APP_NAME="$(read_json_field appName)"
APP_VERSION="$(read_json_field version)"
ORG_NAME="$(read_json_field orgName)"
CONTACT_EMAIL="$(read_json_field contactEmail)"

ARCH_TAG="windows-x64"
MSYS_ENV_BIN="C:/msys64/ucrt64/bin"
CORE_RUNTIME_DLLS="libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll"
if command -v objdump >/dev/null 2>&1 && objdump -f "$ROOT_DIR/.build/windows/${APP_TARGET}.exe" 2>/dev/null | grep -qi "arm64\|aarch64"; then
  ARCH_TAG="windows-arm64"
  MSYS_ENV_BIN="C:/msys64/clangarm64/bin"
  CORE_RUNTIME_DLLS="libc++.dll libunwind.dll libwinpthread-1.dll"
fi

BUILD_EXE="${ROOT_DIR}/.build/windows/${APP_TARGET}.exe"
DIST_DIR="${ROOT_DIR}/dist/windows"
STAGE_DIR="${ROOT_DIR}/.build/windows/.pkg-stage"
OUT_INSTALLER="${DIST_DIR}/${APP_TARGET}-${ARCH_TAG}-setup.exe"

WINDEPLOYQT="${MSYS_ENV_BIN}/windeployqt6.exe"
STRIP_BIN="${MSYS_ENV_BIN}/strip.exe"
LDD_BIN="C:/msys64/usr/bin/ldd.exe"
MAKENSIS="${MSYS_ENV_BIN}/makensis.exe"
if [ ! -f "$MAKENSIS" ]; then
  MAKENSIS="C:/Program Files (x86)/NSIS/makensis.exe"
fi

if [ ! -f "$BUILD_EXE" ]; then
  echo "Error: $BUILD_EXE not found. Run 'make build' first." >&2
  exit 1
fi

if [ ! -f "$MAKENSIS" ]; then
  echo "Error: makensis.exe not found at $MAKENSIS" >&2
  exit 1
fi

echo "[1/5] Preparing staging directory: $STAGE_DIR"
rm -rf "$DIST_DIR" "$STAGE_DIR"
mkdir -p "$DIST_DIR" "$STAGE_DIR"
cp "$BUILD_EXE" "$STAGE_DIR/"

echo "[2/5] Running windeployqt6..."
PATH="${MSYS_ENV_BIN}:${PATH}" "$WINDEPLOYQT" \
  --release \
  --no-translations \
  "$STAGE_DIR/${APP_TARGET}.exe"

echo "[3/5] Collecting MSYS2 runtime DLLs (${ARCH_TAG})..."
for core_dll in $CORE_RUNTIME_DLLS; do
  if [ -f "${MSYS_ENV_BIN}/${core_dll}" ] && [ ! -f "${STAGE_DIR}/${core_dll}" ]; then
    cp "${MSYS_ENV_BIN}/${core_dll}" "${STAGE_DIR}/${core_dll}"
  fi
done

copy_ucrt_deps() {
  local target="$1"
  PATH="${MSYS_ENV_BIN}:${PATH}" "$LDD_BIN" "$target" 2>/dev/null \
    | awk '/=>/ { print $1 }' \
    | sort -u \
    | while read -r dll_name; do
        local src="${MSYS_ENV_BIN}/${dll_name}"
        if [ -f "$src" ] && [ ! -f "$STAGE_DIR/$dll_name" ]; then
          cp "$src" "$STAGE_DIR/$dll_name"
        fi
      done
}

# Initial pass on main executable + deployed Qt DLLs
copy_ucrt_deps "$STAGE_DIR/${APP_TARGET}.exe"
for f in "$STAGE_DIR"/*.dll; do
  [ -f "$f" ] && copy_ucrt_deps "$f"
done
# Second pass for transitive dependencies of newly copied DLLs
for f in "$STAGE_DIR"/*.dll; do
  [ -f "$f" ] && copy_ucrt_deps "$f"
done

echo "[4/5] Stripping debug symbols from staged binaries..."
if [ -f "$STRIP_BIN" ]; then
  find "$STAGE_DIR" -type f \( -name "*.exe" -o -name "*.dll" \) -exec "$STRIP_BIN" --strip-unneeded {} +
fi

echo "[5/5] Building NSIS installer: $OUT_INSTALLER"
"$MAKENSIS" \
  -DAPP_TARGET="$APP_TARGET" \
  -DAPP_NAME="$APP_NAME" \
  -DAPP_VERSION="$APP_VERSION" \
  -DORG_NAME="$ORG_NAME" \
  -DCONTACT_EMAIL="$CONTACT_EMAIL" \
  -DSTAGE_DIR="$(cygpath -w "$STAGE_DIR")" \
  -DOUT_FILE="$(cygpath -w "$OUT_INSTALLER")" \
  -DEULA_FILE="$(cygpath -w "${ROOT_DIR}/resources/installer/EULA.txt")" \
  -DICON_FILE="$(cygpath -w "${ROOT_DIR}/resources/icons/app_logo.ico")" \
  "$(cygpath -w "${ROOT_DIR}/resources/installer/installer.nsi")"

rm -rf "$STAGE_DIR"
echo "[OK] Installer created: $OUT_INSTALLER"
