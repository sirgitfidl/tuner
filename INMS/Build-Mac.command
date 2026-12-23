#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
cmake -S . -B build-mac -DCMAKE_BUILD_TYPE=Release '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build-mac --config Release --parallel 3
ctest --test-dir build-mac --output-on-failure
plugin="build-mac/NeedSpace_artefacts/Release/VST3/I Need My Space.vst3"
lipo "$plugin/Contents/MacOS/I Need My Space" -verify_arch arm64 x86_64
codesign --force --sign - "$plugin"
codesign --verify --strict "$plugin"
mkdir -p Output
ditto "$plugin" "Output/I Need My Space.vst3"
echo 'Build complete. See Output.'
