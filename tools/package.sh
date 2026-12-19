#!/bin/bash
# Builds the release folder: dist/ (exe, installer, README) and the all-in-one zip (source + exe + installer).
set -e
cd "$(dirname "$0")/.."
ROOT="$(pwd)"
V=1.0
cp build-win/SavasPhysicsSimulator.exe dist/
cp README.md dist/README.txt
(cd installer && makensis -V1 installer.nsi)
cp installer/SavasPhysicsSimulator-Setup.exe dist/
rm -f dist/SavasPhysicsSimulator-v$V.zip dist/SavasPhysicsSimulator-source.zip
(cd dist && zip -q SavasPhysicsSimulator-v$V.zip SavasPhysicsSimulator.exe README.txt)
STAGE=$(mktemp -d)/SavasPhysicsSimulator-v$V
mkdir -p "$STAGE/source" "$STAGE/compiled"
tar --exclude='./build-*' --exclude='./dist' --exclude='./*.whl' --exclude='./imgui.ini' --exclude='./installer/*Setup.exe' --exclude='./.git' -cf - . | tar -xf - -C "$STAGE/source"
cp dist/SavasPhysicsSimulator.exe dist/SavasPhysicsSimulator-Setup.exe dist/README.txt "$STAGE/compiled/"
cp SIGNING.md "$STAGE/"
(cd "$(dirname "$STAGE")" && zip -qr "$ROOT/dist/SavasPhysicsSimulator-v$V-full.zip" "SavasPhysicsSimulator-v$V")
ls -la dist/*.zip dist/*.exe
