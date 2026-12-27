#!/usr/bin/env bash
set -euo pipefail

# Build the fork stack into a staging tree for an isolated /opt install:
#   xander1421/aquamarine -> hyprtoolkit (pinned) -> hyprtoolkit-lua -> this Hyprland fork.
# Every binary gets RUNPATH=$PREFIX/lib and nothing touches ld.so.conf, so the distro
# Hyprland keeps its own /usr/lib libraries and stays usable as a fallback session.
#
# Why hyprtoolkit is built from git: release 0.8.0 lacks upstream ee5b06bd
# (-Bsymbolic-functions). Hyprland exports its symbols for plugins, so 0.8.0's
# internal CShader::destroy() call binds to Hyprland's CShader and aborts on exit.
#
# Then: sudo scripts/install-opt.sh

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PREFIX="${PREFIX:-/opt/hyprland-fork}"
STAGE="${STAGE:-$HOME/.cache/hyprland-fork-stage}"
SRC="${SRC:-$ROOT_DIR/build/.deps/src}"
BUILD_DIR="${BUILD_DIR:-$ROOT_DIR/build-opt}"
JOBS="${JOBS:-$(nproc)}"

# name|repo|ref  (ref: pinned commit; hyprtoolkit must include ee5b06bd)
DEPS=(
    "aquamarine|https://github.com/xander1421/aquamarine.git|761f0546"
    "hyprland-protocols|https://github.com/hyprwm/hyprland-protocols.git|825b713"
    "hyprtoolkit|https://github.com/hyprwm/hyprtoolkit.git|b5cd0442"
    "hyprtoolkit-lua|https://github.com/hyprwm/hyprtoolkit-lua.git|9ecd1bc"
)

CMAKE_ARGS=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" -DCMAKE_INSTALL_RPATH="$PREFIX/lib")
export PKG_CONFIG_PATH="$STAGE$PREFIX/lib/pkgconfig:$STAGE$PREFIX/share/pkgconfig"

# installed .pc files point at $PREFIX; redirect them into the stage for the following builds
fix_pc() {
    local pc
    for pc in "$STAGE$PREFIX"/{lib,share}/pkgconfig/*.pc; do
        [[ -f "$pc" ]] || continue
        sed -i -e "s|^prefix=.*|prefix=$STAGE$PREFIX|" -e "s|^includedir=$PREFIX|includedir=$STAGE$PREFIX|" \
            -e "s|^libdir=$PREFIX|libdir=$STAGE$PREFIX|" -e "s|^datadir=$PREFIX|datadir=$STAGE$PREFIX|" "$pc"
    done
}

rm -rf "$STAGE"
mkdir -p "$STAGE" "$SRC"

for dep in "${DEPS[@]}"; do
    IFS='|' read -r name repo ref <<<"$dep"
    echo "[deps] $name @ $ref"
    [[ -d "$SRC/$name/.git" ]] || git clone -q "$repo" "$SRC/$name"
    git -C "$SRC/$name" remote set-url origin "$repo"
    if [[ "$(git -C "$SRC/$name" rev-parse --is-shallow-repository 2>/dev/null)" == "true" ]]; then
        git -C "$SRC/$name" fetch -q --unshallow origin || git -C "$SRC/$name" fetch -q origin "$ref"
    else
        git -C "$SRC/$name" fetch -q origin
    fi
    if ! git -C "$SRC/$name" rev-parse --verify --quiet "origin/$ref^{commit}" >/dev/null \
        && ! git -C "$SRC/$name" rev-parse --verify --quiet "$ref^{commit}" >/dev/null; then
        git -C "$SRC/$name" fetch -q origin "$ref"
    fi
    git -C "$SRC/$name" checkout -q --detach "origin/$ref" 2>/dev/null || git -C "$SRC/$name" checkout -q --detach "$ref"
    rm -rf "$SRC/$name/build-opt" # cached pkg-config results would point at an old stage
    cmake -S "$SRC/$name" -B "$SRC/$name/build-opt" "${CMAKE_ARGS[@]}" >"$STAGE/$name-cmake.log"
    cmake --build "$SRC/$name/build-opt" -j"$JOBS" >"$STAGE/$name-build.log"
    DESTDIR="$STAGE" cmake --install "$SRC/$name/build-opt" >"$STAGE/$name-install.log"
    fix_pc
done

echo "[build] Hyprland -> $BUILD_DIR"
rm -rf "$BUILD_DIR"
cmake -S "$ROOT_DIR" -B "$BUILD_DIR" "${CMAKE_ARGS[@]}" >"$STAGE/hyprland-cmake.log"
cmake --build "$BUILD_DIR" -j"$JOBS" >"$STAGE/hyprland-build.log"
DESTDIR="$STAGE" cmake --install "$BUILD_DIR" >"$STAGE/hyprland-install.log"

echo "[check] library resolution inside the stage"
LD_LIBRARY_PATH="$STAGE$PREFIX/lib" ldd "$STAGE$PREFIX/bin/Hyprland" | grep -E 'aquamarine|hyprtoolkit|not found'
if readelf -rW "$STAGE$PREFIX/lib/libhyprtoolkit.so.8" | grep -q '_ZN7CShader'; then
    echo "[check] FAIL: libhyprtoolkit still resolves CShader dynamically (missing -Bsymbolic-functions)" >&2
    exit 1
fi
LD_LIBRARY_PATH="$STAGE$PREFIX/lib" "$STAGE$PREFIX/bin/Hyprland" --version | head -3
LD_LIBRARY_PATH="$STAGE$PREFIX/lib" "$STAGE$PREFIX/bin/Hyprland" --verify-config -c "$ROOT_DIR/example/hyprland.lua" | grep -m1 "config ok"
echo "[done] staged in $STAGE$PREFIX; install with: sudo PREFIX=$PREFIX STAGE=$STAGE $ROOT_DIR/scripts/install-opt.sh"
