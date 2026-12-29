#!/bin/bash
# Build the Linux runtime a launcher ships: the engine's own programs, plus the
# games that should work without a download. Needs podman or docker.
# Usage: build.sh OUTPUT-DIRECTORY [GAME-PACKAGE.tar.xz...]
set -eu
here=$(cd -- "$(dirname -- "$0")" && pwd); root=$(cd -- "$here/../.." && pwd)
out=${1:?Usage: build.sh OUTPUT-DIRECTORY [GAME-PACKAGE.tar.xz...]}; shift
for package; do [[ -f $package ]] || { echo "No package $package" >&2; exit 2; }; done
mkdir -p "$out"; out=$(cd -- "$out" && pwd)
engine=$(command -v podman || command -v docker)
"$engine" build -t retroprism-package -f "$here/Containerfile" "$here"
"$engine" run --rm --network none -e COMMIT="${COMMIT:-$(git -C "$root" describe --always --dirty --abbrev=40 --exclude='*')}" \
    -v "$root:/src:ro" -v "$out:/out" retroprism-package bash /src/runtime/package/base.sh
for package; do python3 "$here/pack.py" unpack "$package" "$out/runtime/games"; done
du -sh "$out/runtime"
