#!/bin/sh
rm -rf "$HOME/.local/opt/savas-physics-simulator"
rm -f "$HOME/.local/bin/savas-physics-simulator" "$HOME/.local/share/applications/savas-physics-simulator.desktop" "$HOME/.local/share/mime/packages/savas-physics-simulator.xml"
for sz in 16 24 32 48 64 128 256; do
  rm -f "$HOME/.local/share/icons/hicolor/${sz}x${sz}/apps/savas-physics-simulator.png"
done
command -v update-mime-database >/dev/null 2>&1 && update-mime-database "$HOME/.local/share/mime" >/dev/null 2>&1 || true
echo "Removed. (Your projects and settings were not touched.)"
