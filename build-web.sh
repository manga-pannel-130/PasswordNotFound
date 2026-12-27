#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${RAYLIB_SRC:?Set RAYLIB_SRC to the Raylib 6.2 src directory after activating Emscripten}"
make -C "$RAYLIB_SRC" PLATFORM=PLATFORM_WEB -j4
mkdir -p web
em++ -std=c++17 main.cpp "$RAYLIB_SRC/libraylib.web.a" -I"$RAYLIB_SRC" -DPLATFORM_WEB -O2 -sUSE_GLFW=3 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=134217728 -sSTACK_SIZE=4194304 -sASSERTIONS=0 --preload-file music@music --preload-file Art@Art --exclude-file '*fafa_backup.png' -o web/game.js
cp cover.png web/cover.png
cp shell.html web/index.html
cp "$RAYLIB_SRC/../LICENSE" web/raylib-license.txt
(cd web && zip -q -9 -FS ../PasswordNotFound-itch.zip index.html cover.png game.js game.wasm game.data raylib-license.txt)
