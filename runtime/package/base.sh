#!/bin/bash
# Runs inside the build container: /src is the engine and /out the package.
set -eu
out=/out/runtime
[[ ! -e "$out" ]] || { echo "$out already exists" >&2; exit 1; }
mkdir -p "$out"/{runtime,games,licenses}
lib=python/lib/python3.12
tar -C /deps --exclude='__pycache__' --exclude=python/{include,share} --exclude='python/lib/'{tcl,tk,itcl,thread}'*' --exclude=python/lib/pkgconfig \
    --exclude=$lib/{test,idlelib,tkinter,ensurepip,lib2to3} --exclude="$lib/site-packages/pip*" -cf - python | tar -C "$out" -xf -
cp /src/runtime/{cli,registry,catalog}.py "$out/runtime/"
cp /deps/$lib/LICENSE.txt "$out/licenses/python"
cp /src/LICENSE "$out/licenses/retroprism"
cat > "$out/licenses/README" <<'N'
The files here are the licences of RetroPrism and of the Python in python/,
from python-build-standalone 20261215. Each game in games/ carries the licences
of what it brings. runtime/package/ in the RetroPrism repository rebuilds it all.
N
printf '{"commit": "%s"}\n' "$COMMIT" > "$out/version.json"
