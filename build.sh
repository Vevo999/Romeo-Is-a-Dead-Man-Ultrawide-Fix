#!/bin/sh
# Builds dist/RomeoUltrawide.zip with MinGW-w64. winmm.dll is Ultimate ASI Loader 7.7.0 (x64).
set -e
cd "$(dirname "$0")"
V=$(cat VERSION); OUT=dist/SevGame/Binaries/Win64
rm -rf dist; mkdir -p "$OUT" dist/tests
CXX="x86_64-w64-mingw32-g++ -std=c++20 -O2 -Wall -Wextra -static -s"
$CXX -shared -DMOD_VERSION="\"$V\"" src/dllmain.cpp -o "$OUT/RomeoUltrawide.asi"
$CXX tests/mock.cpp -o dist/tests/mock.exe
$CXX -municode tests/resolve.cpp -o dist/tests/resolve.exe
cp package/RomeoUltrawide.ini package/winmm.dll "$OUT/"
{ cat LICENSE; printf '\n---- winmm.dll (Ultimate ASI Loader) ----\n\n'; cat licenses/Ultimate-ASI-Loader.txt; } > "$OUT/RomeoUltrawide-LICENSE.txt"
rm -f download/RomeoUltrawide.zip; mkdir -p download
(cd dist && zip -qr ../download/RomeoUltrawide.zip SevGame)
(cd download && sha256sum RomeoUltrawide.zip > SHA256SUMS.txt)
