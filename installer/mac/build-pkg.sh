#!/bin/bash
# Builds Scattered-<version>-macOS.pkg from a folder containing Scattered.vst3, Scattered.component, Scattered.app.
# Usage: installer/mac/build-pkg.sh <folder-with-built-plugins> <output-dir>
# Runs in the cloud build; also works on any Mac with Xcode command line tools.
set -euo pipefail
cd "$(dirname "$0")/../.."

SRC="${1:-dist/macOS}"
OUT="${2:-dist/Installers}"
VERSION=$(grep -m1 -oE 'project\(Scattered VERSION [0-9.]+' CMakeLists.txt | awk '{print $3}')
WORK=$(mktemp -d)
mkdir -p "$OUT"

make_component () {   # name  source-bundle  install-location  identifier  [scripts-dir]
    local name="$1" bundle="$2" location="$3" ident="$4" scripts="${5:-}"
    mkdir -p "$WORK/$name/root"
    cp -R "$bundle" "$WORK/$name/root/"
    # Stop macOS from "relocating" the install if a copy of the bundle exists elsewhere on disk
    pkgbuild --analyze --root "$WORK/$name/root" "$WORK/$name/component.plist"
    plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/$name/component.plist"
    local extra=()
    if [ -n "$scripts" ]; then chmod +x "$scripts"/*; extra=(--scripts "$scripts"); fi
    pkgbuild --root "$WORK/$name/root" --component-plist "$WORK/$name/component.plist" \
             --identifier "$ident" --version "$VERSION" --install-location "$location" \
             ${extra[@]+"${extra[@]}"} "$WORK/Scattered-$name.pkg"
}

make_component VST3 "$SRC/Scattered.vst3"      "/Library/Audio/Plug-Ins/VST3"       com.ocraudio.scattered.vst3
make_component AU   "$SRC/Scattered.component" "/Library/Audio/Plug-Ins/Components" com.ocraudio.scattered.au installer/mac/scripts
make_component App  "$SRC/Scattered.app"       "/Applications"                      com.ocraudio.scattered.app

productbuild --distribution installer/mac/distribution.xml \
             --resources installer/mac/resources \
             --package-path "$WORK" \
             --version "$VERSION" \
             "$OUT/Scattered-$VERSION-macOS.pkg"

# Optional: sign the installer if a Developer ID Installer identity is available
if [ -n "${MAC_INSTALLER_IDENTITY:-}" ]; then
    productsign --sign "$MAC_INSTALLER_IDENTITY" "$OUT/Scattered-$VERSION-macOS.pkg" "$OUT/Scattered-$VERSION-macOS-signed.pkg"
    mv "$OUT/Scattered-$VERSION-macOS-signed.pkg" "$OUT/Scattered-$VERSION-macOS.pkg"
fi

rm -rf "$WORK"
echo "Built $OUT/Scattered-$VERSION-macOS.pkg"
