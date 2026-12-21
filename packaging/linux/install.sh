#!/bin/sh
# Installs Sava's Physics Simulator for the current user (no root needed, works on any Linux distribution).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
BIN="$HOME/.local/opt/savas-physics-simulator"
mkdir -p "$BIN" "$HOME/.local/bin" "$HOME/.local/share/applications" "$HOME/.local/share/mime/packages"
cp "$HERE/savas-physics-simulator" "$BIN/savas-physics-simulator"
chmod +x "$BIN/savas-physics-simulator"
ln -sf "$BIN/savas-physics-simulator" "$HOME/.local/bin/savas-physics-simulator"
for sz in 16 24 32 48 64 128 256; do
  if [ -f "$HERE/icons/$sz.png" ]; then
    mkdir -p "$HOME/.local/share/icons/hicolor/${sz}x${sz}/apps"
    cp "$HERE/icons/$sz.png" "$HOME/.local/share/icons/hicolor/${sz}x${sz}/apps/savas-physics-simulator.png"
  fi
done
cat > "$HOME/.local/share/applications/savas-physics-simulator.desktop" <<DESK
[Desktop Entry]
Type=Application
Name=Sava's Physics Simulator
Comment=Offline physics, electronics and math lab
Exec=$BIN/savas-physics-simulator %f
Icon=savas-physics-simulator
Terminal=false
Categories=Education;Science;Physics;
MimeType=application/x-sps;
DESK
cat > "$HOME/.local/share/mime/packages/savas-physics-simulator.xml" <<MIME
<?xml version="1.0" encoding="UTF-8"?>
<mime-info xmlns="http://www.freedesktop.org/standards/shared-mime-info">
  <mime-type type="application/x-sps">
    <comment>Sava's Physics Simulator project</comment>
    <glob pattern="*.sps"/>
  </mime-type>
</mime-info>
MIME
command -v update-mime-database >/dev/null 2>&1 && update-mime-database "$HOME/.local/share/mime" >/dev/null 2>&1 || true
command -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache -q -t -f "$HOME/.local/share/icons/hicolor" >/dev/null 2>&1 || true
command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database "$HOME/.local/share/applications" >/dev/null 2>&1 || true
echo "Installed. Start it from your applications menu, or run: savas-physics-simulator"
echo "(If the command is not found, add ~/.local/bin to your PATH.)"
