#!/usr/bin/env bash
# Install the stack staged by scripts/build-opt.sh into /opt/hyprland-fork
# and add two SDDM session entries. Distro Hyprland is left untouched as fallback.
# No ld.so.conf change: fork binaries find /opt/hyprland-fork/lib via RUNPATH only,
# so /usr/bin/Hyprland keeps loading the distro /usr/lib/libaquamarine.so.15.
#
# Uninstall: sudo rm -rf /opt/hyprland-fork /opt/hyprland-fork.old \
#            /usr/local/share/wayland-sessions/hyprland-fork{,-uwsm}.desktop
set -euo pipefail
[ "$(id -u)" = 0 ] || { echo "run with sudo" >&2; exit 1; }

ST="${STAGE:-$(getent passwd "${SUDO_USER:-root}" | cut -d: -f6)/.cache/hyprland-fork-stage}"
P="${PREFIX:-/opt/hyprland-fork}"
SESS=/usr/local/share/wayland-sessions

[ -x "$ST$P/bin/Hyprland" ] && [ -x "$ST$P/bin/start-hyprland" ] || { echo "staged build missing under $ST$P" >&2; exit 1; }

# copy to a root-owned tree first, then swap; previous install kept as $P.old
rm -rf "$P.new"
cp -a "$ST$P" "$P.new"
# build-opt.sh pointed the .pc files at the stage; point them back at the real prefix
find "$P.new" -name '*.pc' -exec sed -i -E "s|/[^=[:space:]]*$P|$P|g" {} +
chown -R root:root "$P.new"
chmod -R go-w "$P.new"
rm -rf "$P.old"
[ -d "$P" ] && mv "$P" "$P.old"
mv "$P.new" "$P"

install -d -m 0755 "$SESS"
cat > "$SESS/hyprland-fork.desktop" <<'EOF'
[Desktop Entry]
Name=Hyprland fork
Comment=xander1421/Hyprland + aquamarine forks from /opt/hyprland-fork
Exec=/opt/hyprland-fork/bin/start-hyprland --path /opt/hyprland-fork/bin/Hyprland
Type=Application
DesktopNames=Hyprland
Keywords=tiling;wayland;compositor;
EOF
cat > "$SESS/hyprland-fork-uwsm.desktop" <<'EOF'
[Desktop Entry]
Name=Hyprland fork (uwsm-managed)
Comment=xander1421/Hyprland + aquamarine forks from /opt/hyprland-fork
Exec=uwsm start -e -D Hyprland hyprland-fork.desktop
TryExec=uwsm
DesktopNames=Hyprland
Type=Application
EOF
chmod 0644 "$SESS"/hyprland-fork*.desktop

"$P/bin/Hyprland" --version | head -3
echo "installed $P; pick 'Hyprland fork (uwsm-managed)' in SDDM"
