#!/bin/bash
set -eu
root=$(cd "$(dirname "$0")" && pwd)
run="$root/.local/dominion-wars-usa"
if [[ ! -f "$run/rs/bolts/ds9blt.blt" ]]; then
    name="Star Trek - Deep Space Nine - Dominion Wars (USA)"
    python3 "$root/games/dominion-wars/prepare.py" "${DW_BIN:-$root/../$name/$name.bin}" "$run"
fi
if [[ ! -x "$run/model-viewer" ]]; then
    cmake -S "$root" -B "$root/build-viewer" -DCMAKE_BUILD_TYPE=Release
    cmake --build "$root/build-viewer" --target model-viewer renderer -j4
    install -m755 "$root/build-viewer/model-viewer" "$run/model-viewer"
    install -m755 "$root/build-viewer/renderer" "$run/renderer"
fi
export DW_MODS="${DW_MODS:-$root/games/dominion-wars/mods}"
cd "$run"
exec ./model-viewer "$@"
