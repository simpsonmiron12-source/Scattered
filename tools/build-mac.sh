#!/bin/bash
# Build Scattered on a Mac you own (the cloud build does this for you if you don't have one).
# Needs: Xcode command line tools (xcode-select --install) and CMake (brew install cmake).
set -e
cd "$(dirname "$0")/.."

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure

ART=build/Scattered_artefacts/Release
mkdir -p dist/macOS
rm -rf dist/macOS/*
cp -R "$ART/VST3/Scattered.vst3" "$ART/AU/Scattered.component" "$ART/Standalone/Scattered.app" dist/macOS/
for b in dist/macOS/*; do codesign --force --deep --sign - "$b"; done
cp tools/install-mac.command dist/macOS/ && chmod +x dist/macOS/install-mac.command

echo "Built into dist/macOS - double-click install-mac.command to install."
