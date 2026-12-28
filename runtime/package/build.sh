#!/bin/bash
# Build the Linux runtime a launcher ships: everything Dominion Wars needs but
# the game itself. Needs podman or docker, and the games repository, which is
# looked for beside this one. Usage: build.sh OUTPUT-DIRECTORY [GAMES-DIRECTORY]
set -eu
here=$(cd -- "$(dirname -- "$0")" && pwd); root=$(cd -- "$here/../.." && pwd)
games=$(cd -- "${2:-$root/../retroprism-games}" && pwd)
out=${1:?Usage: build.sh OUTPUT-DIRECTORY [GAMES-DIRECTORY]}; mkdir -p "$out"; out=$(cd -- "$out" && pwd)
engine=$(command -v podman || command -v docker)
"$engine" build -t retroprism-package -f "$here/Containerfile" "$here"
"$engine" run --rm --network none -e COMMIT="$(git -C "$root" rev-parse HEAD)" \
    -e GAMES_COMMIT="$(git -C "$games" rev-parse HEAD)" -v "$games:/games:ro" \
    -v "$root:/src:ro" -v "$out:/out" retroprism-package bash /src/runtime/package/assemble.sh
du -sh "$out/runtime"
