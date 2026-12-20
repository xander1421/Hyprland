#!/usr/bin/env bash
set -euo pipefail

# Build, test, and optionally install xander1421/Hyprland into /usr/local.
# Automatically bootstraps hyprtoolkit-lua / hyprland-protocols into build/.deps/prefix
# when host pkg-config does not satisfy upstream main's minimum versions.

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT_DIR/build}"
DEPS_DIR="$BUILD_DIR/.deps"
DEPS_SRC="$DEPS_DIR/src"
DEPS_PREFIX="$DEPS_DIR/prefix"

DO_INSTALL=0
SKIP_TESTS=0
JOBS="${JOBS:-$(nproc)}"

usage() {
    cat <<'EOF'
Usage: scripts/build-fork.sh [options]

Options:
  --install      Install built fork to /usr/local (uses sudo, adds ldconfig & distro fallback session)
  --skip-tests   Build without running hyprland_gtests / hyprpm_gtests
  -j, --jobs N   Parallel build jobs (default: nproc)
  -h, --help     Show this help
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --install) DO_INSTALL=1; shift ;;
        --skip-tests) SKIP_TESTS=1; shift ;;
        -j|--jobs) JOBS="${2:?missing value for $1}"; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
done

export PKG_CONFIG_PATH="$DEPS_PREFIX/lib/pkgconfig:$DEPS_PREFIX/share/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"

bootstrap_cmake_dep() {
    local pkg="$1" min_ver="$2" repo="$3" name="$4"
    if pkg-config --atleast-version="$min_ver" "$pkg" 2>/dev/null; then
        echo "[deps] $pkg >= $min_ver already satisfied ($(pkg-config --modversion "$pkg"))"
        return 0
    fi
    echo "[deps] Bootstrapping $name ($pkg >= $min_ver) into $DEPS_PREFIX"
    mkdir -p "$DEPS_SRC" "$DEPS_PREFIX"
    if [[ ! -d "$DEPS_SRC/$name/.git" ]]; then
        git clone --depth 1 "$repo" "$DEPS_SRC/$name"
    else
        git -C "$DEPS_SRC/$name" pull --ff-only || true
    fi
    cmake -S "$DEPS_SRC/$name" -B "$DEPS_SRC/$name/build" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX="$DEPS_PREFIX"
    cmake --build "$DEPS_SRC/$name/build" -j"$JOBS"
    cmake --install "$DEPS_SRC/$name/build"
}

cd "$ROOT_DIR"

bootstrap_cmake_dep "hyprland-protocols" "0.8.0" "https://github.com/hyprwm/hyprland-protocols.git" "hyprland-protocols"
bootstrap_cmake_dep "hyprtoolkit-lua" "0.1.0" "https://github.com/hyprwm/hyprtoolkit-lua.git" "hyprtoolkit-lua"

echo "[build] Configuring Release + tests in $BUILD_DIR"
cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_TESTING=ON

echo "[build] Building with $JOBS jobs"
cmake --build "$BUILD_DIR" -j"$JOBS"

if [[ $SKIP_TESTS -eq 0 ]]; then
    echo "[test] Running hyprland_gtests"
    "$BUILD_DIR/hyprland_gtests" --gtest_brief=1
    if [[ -x "$BUILD_DIR/hyprpm/hyprpm_gtests" ]]; then
        echo "[test] Running hyprpm_gtests"
        "$BUILD_DIR/hyprpm/hyprpm_gtests" --gtest_brief=1
    fi
    echo "[test] Verifying example/hyprland.lua"
    "$BUILD_DIR/Hyprland" --verify-config -c "$ROOT_DIR/example/hyprland.lua" | tail -n 5
    if [[ -f "${XDG_CONFIG_HOME:-$HOME/.config}/hypr/hyprland.lua" ]]; then
        echo "[test] Verifying user hyprland.lua"
        "$BUILD_DIR/Hyprland" --verify-config -c "${XDG_CONFIG_HOME:-$HOME/.config}/hypr/hyprland.lua" | tail -n 5
    fi
fi

"$BUILD_DIR/Hyprland" --version

if [[ $DO_INSTALL -eq 1 ]]; then
    echo "[install] Installing fork to /usr/local (requires sudo)"
    sudo install -d /usr/local/lib /etc/ld.so.conf.d /usr/local/share/wayland-sessions
    if compgen -G "$DEPS_PREFIX/lib/libhyprtoolkit-lua.so*" >/dev/null; then
        sudo cp -a "$DEPS_PREFIX"/lib/libhyprtoolkit-lua.so* /usr/local/lib/
        if [[ -d "$DEPS_PREFIX/lib/lua" ]]; then
            sudo cp -a "$DEPS_PREFIX/lib/lua" /usr/local/lib/
        fi
        printf '/usr/local/lib\n' | sudo tee /etc/ld.so.conf.d/local-hyprland.conf >/dev/null
        sudo ldconfig
    fi
    sudo cmake --install "$BUILD_DIR" --strip
    if [[ -x /usr/bin/Hyprland && -x /usr/bin/start-hyprland ]]; then
        sudo tee /usr/local/share/wayland-sessions/hyprland-distro.desktop >/dev/null <<'EOF'
[Desktop Entry]
Name=Hyprland (distro fallback)
Comment=Stock distro Hyprland binary
Exec=/usr/bin/start-hyprland --path /usr/bin/Hyprland
Type=Application
DesktopNames=Hyprland
Keywords=tiling;wayland;compositor;
EOF
    fi
    if ldd /usr/local/bin/Hyprland | grep -q 'not found'; then
        echo "[install] ERROR: missing shared library in /usr/local/bin/Hyprland:" >&2
        ldd /usr/local/bin/Hyprland | grep 'not found' >&2
        exit 1
    fi
    echo "[install] Installed successfully:"
    /usr/local/bin/Hyprland --version
fi
