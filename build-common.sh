#!/usr/bin/env bash
# Shared helpers for the handshake build scripts.
# Source this from a script that has already cd'd into the repository root.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DIST="$ROOT/dist"
BUILD="$ROOT/build"
GEN="$BUILD/gen"
RAYLIB_VERSION="${RAYLIB_VERSION:-5.5}"
RAYLIB_SRC="$ROOT/raylibtemp/raylib"
CMAKE_DIR="$ROOT/raylibtemp/cmake"
EMSDK_DIR="$ROOT/raylibtemp/emsdk"

log() { printf '==> %s\n' "$*"; }
warn() { printf 'warning: %s\n' "$*" >&2; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }

job_count() {
    nproc 2>/dev/null || getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4
}

download_file() {
    local url="$1" dest="$2"
    mkdir -p "$(dirname "$dest")"
    if command -v curl >/dev/null 2>&1; then
        curl -fL "$url" -o "$dest.part"
    elif command -v wget >/dev/null 2>&1; then
        wget -O "$dest.part" "$url"
    else
        die "curl or wget is required to download $url"
    fi
    mv "$dest.part" "$dest"
}

ensure_cmake() {
    if command -v cmake >/dev/null 2>&1; then
        return
    fi

    if [ -x "$CMAKE_DIR/bin/cmake" ]; then
        export PATH="$CMAKE_DIR/bin:$PATH"
        return
    fi

    log "cmake not found, downloading a local copy into $CMAKE_DIR"
    local arch
    arch="$(uname -m)"
    case "$arch" in
        x86_64|aarch64) ;;
        *) die "unsupported architecture for automatic cmake download: $arch (install cmake manually)" ;;
    esac

    local version="3.31.6"
    local package="cmake-${version}-linux-${arch}"
    local archive="$ROOT/raylibtemp/${package}.tar.gz"
    download_file "https://github.com/Kitware/CMake/releases/download/v${version}/${package}.tar.gz" "$archive"
    tar -xzf "$archive" -C "$ROOT/raylibtemp"
    rm -rf "$CMAKE_DIR"
    mv "$ROOT/raylibtemp/${package}" "$CMAKE_DIR"
    rm -f "$archive"
    export PATH="$CMAKE_DIR/bin:$PATH"
}

ensure_raylib_source() {
    if [ -f "$RAYLIB_SRC/src/raylib.h" ]; then
        return
    fi

    log "downloading raylib $RAYLIB_VERSION into $RAYLIB_SRC"
    rm -rf "$RAYLIB_SRC"
    git clone --depth 1 --branch "$RAYLIB_VERSION" https://github.com/raysan5/raylib.git "$RAYLIB_SRC"
}

ensure_python() {
    command -v python3 >/dev/null 2>&1 || die "python3 is required to generate embedded assets and icons"
}

generate_assets() {
    ensure_python
    mkdir -p "$GEN"
    log "embedding assets"
    python3 "$ROOT/tools/gen_assets.py" "$ROOT/assets" "$GEN"
}

generate_icons() {
    ensure_python
    mkdir -p "$GEN"
    log "generating icons from assets/icon.png"
    python3 "$ROOT/tools/gen_icons.py" "$ROOT/assets/icon.png" "$GEN"
}

prepare_output() {
    local dir="$1"
    mkdir -p "$dir"
    printf '%s\n' "$dir"
}

# Add a base64 favicon (and a sensible title) to a generated web page.
inject_web_icon() {
    local page="$1" icon="$2"
    ensure_python
    python3 - "$page" "$icon" <<'PY'
import base64
import re
import sys

page, icon = sys.argv[1], sys.argv[2]
with open(page, "r", encoding="utf-8") as handle:
    html = handle.read()
with open(icon, "rb") as handle:
    data = base64.b64encode(handle.read()).decode("ascii")

link = '<link rel="icon" type="image/png" href="data:image/png;base64,%s">' % data
html = html.replace(
    "New raylib web videogame, developed using raylib videogames library",
    "This is a game about handshakes",
)
html = re.sub(r'<title>.*?</title>', '<title>HANDSHAKE HERO</title>', html, count=1, flags=re.S)
html = re.sub(r'<link[^>]+rel="(?:shortcut )?icon"[^>]*>', link, html, count=1, flags=re.I)
if link not in html:
    html = html.replace("</head>", "  " + link + "\n  </head>", 1)

with open(page, "w", encoding="utf-8") as handle:
    handle.write(html)
PY
}

appimage_arch() {
    case "$(uname -m)" in
        x86_64|aarch64|armv7l) uname -m ;;
        *) echo "" ;;
    esac
}

# build_appimage <binary> <desktop-template> <output-dir>
build_appimage() {
    local binary="$1" output_dir="$2"
    local arch
    arch="$(appimage_arch)"
    if [ -z "$arch" ]; then
        warn "AppImage is not available for architecture $(uname -m); skipping"
        return
    fi

    echo "$arch" | grep -Eq '^(x86_64|aarch64)$' || {
        warn "appimagetool has no $arch build in this script; skipping AppImage"
        return
    }

    local tool="$ROOT/raylibtemp/appimagetool-${arch}.AppImage"
    if [ ! -x "$tool" ]; then
        log "downloading appimagetool for $arch"
        download_file "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-${arch}.AppImage" "$tool"
        chmod +x "$tool"
    fi

    local appdir="$BUILD/AppDir-${arch}"
    rm -rf "$appdir"
    mkdir -p "$appdir/usr/bin"
    cp "$binary" "$appdir/usr/bin/handshake"
    chmod +x "$appdir/usr/bin/handshake"
    cp "$GEN/handshake.png" "$appdir/handshake.png"
    cp "$GEN/handshake.png" "$appdir/.DirIcon"

    cat > "$appdir/handshake.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=Handshake Hero
Comment=This is a game about handshakes
Exec=handshake
Icon=handshake
Terminal=false
Categories=Game;
EOF

    cat > "$appdir/AppRun" <<'EOF'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
exec "$HERE/usr/bin/handshake" "$@"
EOF
    chmod +x "$appdir/AppRun"

    log "packing AppImage"
    ARCH="$arch" "$tool" --appimage-extract-and-run "$appdir" "$output_dir/Handshake-${arch}.AppImage"
}
