#!/bin/bash
# Digitally sign the program and installer with a REAL code-signing certificate (Authenticode).
# Needs: osslsigncode (apt install osslsigncode) and your certificate as a .pfx file.
#   usage: tools/sign.sh path/to/certificate.pfx 'pfx-password'
# Sign the .exe FIRST, rebuild the installer (it embeds the signed exe), then sign the installer.
set -e
PFX="$1"; PASS="$2"; TS=http://timestamp.digicert.com
cd "$(dirname "$0")/.."
sign() { osslsigncode sign -pkcs12 "$PFX" -pass "$PASS" -n "Sava's Physics Simulator" -i "https://example.com" -ts "$TS" -h sha256 -in "$1" -out "$1.signed" && mv "$1.signed" "$1"; }
sign build-win/SavasPhysicsSimulator.exe
cp build-win/SavasPhysicsSimulator.exe dist/
(cd installer && makensis -V1 installer.nsi)
sign installer/SavasPhysicsSimulator-Setup.exe
cp installer/SavasPhysicsSimulator-Setup.exe dist/
echo "signed OK"
