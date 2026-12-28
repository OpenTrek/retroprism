#!/bin/bash
# Runs inside the build container: /src is the engine, /games the games, /out the package.
set -eu
out=/out/runtime; pre="$out/prebuilt"; game=games/dominion-wars
export RETROPRISM_ENGINE=/src
[[ ! -e "$out" ]] || { echo "$out already exists" >&2; exit 1; }
mkdir -p "$pre"/{bin,lib,i386} "$out/runtime" "$out/$game"/{src,mods/textures} "$out/licenses"

# The adapter, with every byte of the game left empty.
mkdir -p /tmp/adapter && cd /tmp/adapter
bash "/$game/src/build.sh" /tmp/adapter --template-only
install -m755 build/dominion.template "$pre/dominion.template"

# Graphics. libGL is present on every desktop; libOpenGL is not.
cmake -S /src -B /tmp/graphics -DCMAKE_BUILD_TYPE=Release -DOpenGL_GL_PREFERENCE=LEGACY \
    -DRETROPRISM_GAME_DIRS="/$game" \
    -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc" >/dev/null
cmake --build /tmp/graphics --target renderer model-viewer -j6
gcc -std=gnu11 -O2 -DRP_AUDIO_TITLE='"Dominion Wars"' /src/src/host/audio-output.c -o "$pre/bin/audio-output" -lSDL2
install -m755 /tmp/graphics/{renderer,model-viewer} /deps/ffmpeg "$(command -v unshield)" "$pre/bin/"
strip "$pre"/bin/*

# Bundle what a desktop may lack. The C library, the display, the graphics
# driver and the font system must be the player's own.
own='^(linux-vdso|ld-linux|lib(c|m|dl|rt|pthread|gcc_s|stdc\+\+|GL|GLX|GLdispatch|EGL|X11|X11-xcb|xcb|Xext|Xrender|Xau|Xdmcp|xcb-render|xcb-shm|bsd|md|z|expat|fontconfig|freetype|uuid|brotlidec|brotlicommon))\.so'
for binary in "$pre"/bin/*; do
    ldd "$binary" | awk '$2=="=>"{print $1, $3}' | grep -vE "$own" || true
done | sort -u | while read -r name path; do
    cp -L "$path" "$pre/lib/$name"
    package=$(dpkg -S "$(readlink -f "$path")" "$path" 2>/dev/null | head -1 | cut -d: -f1)
    [[ -z $package ]] || cp "/usr/share/doc/$package/copyright" "$out/licenses/$package"
done
for binary in "$pre"/bin/{renderer,model-viewer,audio-output,unshield}; do patchelf --set-rpath '$ORIGIN/../lib' "$binary"; done
for library in "$pre"/lib/*; do patchelf --set-rpath '$ORIGIN' "$library"; done

# The 32-bit side is self-contained, loader included.
for name in ld-linux.so.2 libc.so.6 libm.so.6 libgcc_s.so.1 libX11.so.6 libxcb.so.1 libXau.so.6 libXdmcp.so.6 libbsd.so.0 libmd.so.0; do
    cp -L "/lib/i386-linux-gnu/$name" "$pre/i386/$name" 2>/dev/null || cp -L "/usr/lib/i386-linux-gnu/$name" "$pre/i386/$name"
done
for package in libc6 libgcc-s1 libx11-6 libxcb1 libxau6 libxdmcp6 libbsd0 libmd0 unshield; do cp "/usr/share/doc/$package/copyright" "$out/licenses/$package"; done
cp /deps/COPYING.LGPLv2.1 "$out/licenses/ffmpeg"; cp /deps/SDL2-2.32.10/LICENSE.txt "$out/licenses/sdl2"

mkdir -p "$out/python"
lib=python/lib/python3.12
tar -C /deps --exclude='__pycache__' --exclude=python/{include,share} --exclude='python/lib/'{tcl,tk,itcl,thread}'*' --exclude=python/lib/pkgconfig \
    --exclude=$lib/{test,idlelib,tkinter,ensurepip,lib2to3} --exclude="$lib/site-packages/pip*" -cf - python | tar -C "$out" -xf -
cp /deps/$lib/LICENSE.txt "$out/licenses/python"
cp /src/runtime/{cli,registry}.py "$out/runtime/"
cp /$game/{profile.json,runtime.py,prepare.py,runtime.sh,launch.sh,viewer.sh} "$out/$game/"
cp /$game/src/{release.py,fill.py,usa-slots.csv} "$out/$game/src/"
cp /src/LICENSE "$out/licenses/retroprism"
cp -r "/$game/art" "$out/$game/"; touch "$out/$game/mods/textures/.gitkeep"
cat > "$out/licenses/README" <<'N'
The files here are the licences of the software bundled in prebuilt/ and python/.
It was built from the unmodified sources of Ubuntu 22.04, SDL 2.32.10, FFmpeg
7.1.1 and python-build-standalone 20261215. runtime/package/ in the RetroPrism
repository rebuilds this package and names each source.
N
printf '{"commit": "%s", "games": "%s", "adapter": "%s"}\n' "$COMMIT" "$GAMES_COMMIT" "$(sha256sum "$pre/dominion.template" | cut -d' ' -f1)" > "$out/version.json"
