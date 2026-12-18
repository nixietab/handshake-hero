#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
source ./build-common.sh

generate_assets

log "compiling handshake_hero (system raylib)"
gcc -O2 -Wall -std=c99 -D_DEFAULT_SOURCE -I"$GEN" \
    handshake.c assets.c "$GEN/assets_embedded.c" \
    -o handshake_hero \
    $(pkg-config --cflags --libs raylib) -lGL -lm -lpthread -ldl -lrt -lX11

log "done: handshake_hero"
