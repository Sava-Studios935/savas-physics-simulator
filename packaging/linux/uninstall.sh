#!/bin/sh
rm -rf "$HOME/.local/opt/savas-physics-simulator"
rm -f "$HOME/.local/bin/savas-physics-simulator" "$HOME/.local/share/applications/savas-physics-simulator.desktop" "$HOME/.local/share/icons/hicolor/256x256/apps/savas-physics-simulator.png" "$HOME/.local/share/mime/packages/savas-physics-simulator.xml"
command -v update-mime-database >/dev/null 2>&1 && update-mime-database "$HOME/.local/share/mime" >/dev/null 2>&1 || true
echo "Removed. (Your projects and settings were not touched.)"
