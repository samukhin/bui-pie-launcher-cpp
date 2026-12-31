#!/usr/bin/env bash
set -euo pipefail

SELF="$(readlink -f "${BASH_SOURCE[0]}")"
ROOT="$(cd "$(dirname "$SELF")/.." && pwd)"
BUI_REPO="${BUI_REPO:-https://github.com/ppmpreetham/BUI.git}"
BUI_REF="${BUI_REF:-44946768864edc0f58f87c9d980911777ccf979a}"
BUI_DIR="${BUI_DIR:-$ROOT/.deps/BUI}"
BUI_BUILD_DIR="${BUI_BUILD_DIR:-$ROOT/.build/bui}"
DEPS_DIR="${BUI_DEPS_DIR:-$ROOT/.deps}"
WP_VERSION="${WAYLAND_PROTOCOLS_VERSION:-1.45}"
WP_DIR="${WAYLAND_PROTOCOLS_DIR:-$DEPS_DIR/wayland-protocols-$WP_VERSION}"
WP_TAR="$DEPS_DIR/wayland-protocols-$WP_VERSION.tar.xz"
WP_URL="${WAYLAND_PROTOCOLS_URL:-https://gitlab.freedesktop.org/wayland/wayland-protocols/-/releases/$WP_VERSION/downloads/wayland-protocols-$WP_VERSION.tar.xz}"

export PATH="$HOME/.local/bin:$PATH"

if [[ ! -f "$BUI_DIR/CMakeLists.txt" ]]; then
  if [[ -d "$BUI_DIR/.git" ]]; then
    echo "BUI checkout at $BUI_DIR has no CMakeLists.txt; cannot continue." >&2
    exit 1
  fi
  echo "Cloning BUI from $BUI_REPO into $BUI_DIR..."
  mkdir -p "$(dirname "$BUI_DIR")"
  git init -q "$BUI_DIR"
  git -C "$BUI_DIR" remote add origin "$BUI_REPO"
  ref="$BUI_REF"
  [[ -n "$ref" ]] || ref=HEAD
  git -C "$BUI_DIR" fetch --depth 1 origin "$ref"
  git -C "$BUI_DIR" checkout -q --detach FETCH_HEAD
fi

if ! command -v cmake >/dev/null 2>&1 || ! command -v ninja >/dev/null 2>&1; then
  echo "cmake and ninja are required in PATH (for example: pip install --user cmake ninja)." >&2
  exit 1
fi

if ! pkg-config --exists wayland-protocols 2>/dev/null; then
  if [[ ! -f "$WP_DIR/staging/xdg-activation/xdg-activation-v1.xml" ]]; then
    echo "wayland-protocols not installed; downloading $WP_VERSION..."
    mkdir -p "$DEPS_DIR"
    curl -fL --retry 3 --max-time 120 "$WP_URL" -o "$WP_TAR"
    tar -xJf "$WP_TAR" -C "$DEPS_DIR"
    rm -f "$WP_TAR"
  fi
  mkdir -p "$DEPS_DIR/pkgconfig"
  cat > "$DEPS_DIR/pkgconfig/wayland-protocols.pc" <<PC
prefix=$WP_DIR
pkgdatadir=\${prefix}
Name: wayland-protocols
Description: Wayland protocol specifications
Version: $WP_VERSION
PC
  export PKG_CONFIG_PATH="$DEPS_DIR/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
fi

cmake -S "$BUI_DIR" -B "$BUI_BUILD_DIR" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DBUI_BUILD_TESTS=OFF \
  -DBUI_BUILD_PYTHON_BINDINGS=OFF \
  -DBUI_BUILD_IMGUI=OFF \
  -DBUI_IMAGE_PNG=OFF \
  -DBUI_IMAGE_GIF=OFF \
  -DBUI_IMAGE_BMP=OFF \
  -DBUI_IMAGE_TGA=OFF \
  -DBUI_IMAGE_QOI=OFF \
  -DBUI_IMAGE_JPEG=OFF \
  -DBUI_IMAGE_WEBP=OFF \
  -DBUI_IMAGE_HDR=OFF \
  -DBUI_IMAGE_PNM=OFF \
  -DBUI_IMAGE_TIFF=OFF \
  -DBUI_IMAGE_EXR=OFF \
  -DBUI_IMAGE_AVIF=OFF \
  -DBUI_IMAGE_JXL=OFF \
  -DBUI_IMAGE_HEIC=OFF \
  -DBUI_IMAGE_SVG=OFF \
  -DBUI_VIDEO=OFF \
  -DBUI_GPU=OFF \
  -DBUI_SHELL=OFF \
  -DBUI_FILEBROWSER=OFF \
  -DBUI_A11Y=OFF

cmake --build "$BUI_BUILD_DIR" --target bui_kit bui_gpu bui_core -j "$(nproc 2>/dev/null || echo 4)"
echo "Built BUI static libraries in $BUI_BUILD_DIR"
