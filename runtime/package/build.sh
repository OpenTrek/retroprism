#!/bin/bash
# Build the Linux runtime a launcher ships: everything Dominion Wars needs but
# the game itself. Usage: build.sh OUTPUT-DIRECTORY (needs podman or docker)
set -eu
here=$(cd -- "$(dirname -- "$0")" && pwd); root=$(cd -- "$here/../.." && pwd)
out=${1:?Usage: build.sh OUTPUT-DIRECTORY}; mkdir -p "$out"; out=$(cd -- "$out" && pwd)
engine=$(command -v podman || command -v docker)
"$engine" build -t retroprism-package -f "$here/Containerfile" "$here"
"$engine" run --rm --network none -e COMMIT="$(git -C "$root" rev-parse HEAD)" \
    -v "$root:/src:ro" -v "$out:/out" retroprism-package bash /src/runtime/package/assemble.sh
du -sh "$out/runtime"
