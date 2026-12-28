#!/bin/bash
# Build one game into the package that players download: OUTPUT/<id>-<version>.tar.xz
# Its package.sh runs in the container, without a network, and never sees a disc.
# Usage: module.sh GAME-DIRECTORY OUTPUT-DIRECTORY
set -eu
here=$(cd -- "$(dirname -- "$0")" && pwd); root=$(cd -- "$here/../.." && pwd)
usage='Usage: module.sh GAME-DIRECTORY OUTPUT-DIRECTORY'
game=$(cd -- "${1:?$usage}" && pwd); out=${2:?$usage}
[[ -f "$game/package.sh" ]] || { echo "$game has no package.sh, so it cannot be packaged" >&2; exit 2; }
mkdir -p "$out"; out=$(cd -- "$out" && pwd)
commit() { git -C "$1" describe --always --dirty --abbrev=40 --exclude='*'; }
engine=$(command -v podman || command -v docker)
"$engine" build -t retroprism-package -f "$here/Containerfile" "$here"
"$engine" run --rm --network none -e COMMIT="${COMMIT:-$(commit "$root")}" -e GAME_COMMIT="${GAME_COMMIT:-$(commit "$game")}" \
    -v "$game:/game:ro" -v "$root:/src:ro" -v "$out:/out" retroprism-package bash -eu -c '
        export RETROPRISM_ENGINE=/src PYTHONDONTWRITEBYTECODE=1
        mkdir /tmp/module
        bash /game/package.sh /tmp/module
        printf "{\"engine\": \"%s\", \"game\": \"%s\"}\n" "$COMMIT" "$GAME_COMMIT" > /tmp/module/build.json
        python3 /src/runtime/package/pack.py pack /tmp/module /out'
