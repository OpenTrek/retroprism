#!/bin/bash
set -eu
root=$(cd "$(dirname "$0")" && pwd)
run="$root/.local/dominion-wars-usa"
if [[ ! -f "$run/rs/bolts/ds9blt.blt" ]]; then
    name="Star Trek - Deep Space Nine - Dominion Wars (USA)"
    python3 "$root/games/dominion-wars/prepare.py" "${DW_BIN:-$root/../$name/$name.bin}" "$run"
fi
if [[ ! -x "$run/model-viewer" || ! -x "$run/renderer" ||
      "$root/games/dominion-wars/src/material.cpp" -nt "$run/model-viewer" ||
      "$root/games/dominion-wars/src/material.hpp" -nt "$run/model-viewer" ||
      "$root/games/dominion-wars/src/bake.cpp" -nt "$run/model-viewer" ||
      "$root/src/visual/hull.hpp" -nt "$run/model-viewer" ||
      "$root/src/visual/hull-shader.hpp" -nt "$run/model-viewer" ||
      "$root/games/dominion-wars/src/sabre-hull.cpp" -nt "$run/model-viewer" ||
      "$root/games/dominion-wars/src/sabre-hull.hpp" -nt "$run/model-viewer" ||
      "$root/src/visual/ship-shader.hpp" -nt "$run/model-viewer" ||
      "$root/src/visual/post.cpp" -nt "$run/model-viewer" ||
      "$root/src/visual/post.hpp" -nt "$run/model-viewer" ||
      "$root/games/dominion-wars/src/sabre-lights.hpp" -nt "$run/model-viewer" ||
      "$root/src/visual/material-shader.hpp" -nt "$run/model-viewer" ||
      "$root/src/visual/mods.cpp" -nt "$run/model-viewer" ||
      "$root/src/visual/mods.hpp" -nt "$run/model-viewer" ||
      "$root/src/visual/gl.cpp" -nt "$run/model-viewer" ||
      "$root/games/dominion-wars/src/viewer.cpp" -nt "$run/model-viewer" ||
      "$root/games/dominion-wars/src/renderer.cpp" -nt "$run/renderer" ||
      "$root/src/visual/orbit-shader.hpp" -nt "$run/model-viewer" ||
      "$root/src/visual/orbit-gpu.hpp" -nt "$run/model-viewer" ||
      "$root/src/visual/gl.hpp" -nt "$run/model-viewer" ||
      "$root/games/dominion-wars/src/orbit.hpp" -nt "$run/model-viewer" ||
      "$root/src/visual/planet-shader.hpp" -nt "$run/model-viewer" ||
      "$root/games/dominion-wars/src/planet-filter.hpp" -nt "$run/model-viewer" ||
      "$root/games/dominion-wars/src/planet-mesh.hpp" -nt "$run/model-viewer" ]]; then
    cmake -S "$root" -B "$root/build-viewer" -DCMAKE_BUILD_TYPE=Release
    cmake --build "$root/build-viewer" --target model-viewer renderer -j4
    install -m755 "$root/build-viewer/model-viewer" "$run/model-viewer"
    install -m755 "$root/build-viewer/renderer" "$run/renderer"
fi
export DW_MODS="${DW_MODS:-$root/games/dominion-wars/mods}"
cd "$run"
exec ./model-viewer "$@"
