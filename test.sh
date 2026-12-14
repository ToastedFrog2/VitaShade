#!/bin/sh
set -eu
cd "$(dirname "$0")"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
   -Isrc tests/check.c src/shade.c src/render.c -o "$temp/check"
"$temp/check"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc tests/wifi.c -o "$temp/wifi"
"$temp/wifi"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc tests/music.c -o "$temp/music"
"$temp/music"
if [ "${1:-}" = preview ]; then
    "$temp/check" capture | "${PYTHON:-python3}" tools/preview.py
fi
