#!/bin/sh
set -eu
cd "$(dirname "$0")"
./test.sh
./build.sh
out="$PWD/VitaShade.zip"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
cp build/VitaShade.skprx build/VitaShadeAudio.suprx "$temp/"
(
 cd "$temp"
 shasum -a 256 VitaShade.skprx VitaShadeAudio.suprx > SHA256SUMS
 zip -q VitaShade.zip VitaShade.skprx VitaShadeAudio.suprx SHA256SUMS
)
zip -q "$temp/VitaShade.zip" README.md preview.png more.png config-snippet.txt tools/Lato-OFL.txt
unzip -tq "$temp/VitaShade.zip"
mv "$temp/VitaShade.zip" "$out"
