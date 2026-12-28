# Sourced inside the build container by a game's package.sh. It copies what a
# player's desktop may lack beside the game's own binaries, with its licences.
# A module carries all it needs, so no other package can break it.

# The C library, the display, the graphics driver and the font system must be
# the player's own. libGL is present on every desktop; libOpenGL is not.
RP_OWN='^(linux-vdso|ld-linux|lib(c|m|dl|rt|pthread|gcc_s|stdc\+\+|GL|GLX|GLdispatch|EGL|X11|X11-xcb|xcb|Xext|Xrender|Xau|Xdmcp|xcb-render|xcb-shm|bsd|md|z|expat|fontconfig|freetype|uuid|brotlidec|brotlicommon))\.so'

# bundle_licences MODULE PACKAGE...
bundle_licences() {
    local module=$1 package; shift
    mkdir -p "$module/licenses"
    for package; do cp "/usr/share/doc/$package/copyright" "$module/licenses/$package"; done
}

# bundle_libraries MODULE: what MODULE/prebuilt/bin links to, into prebuilt/lib.
bundle_libraries() {
    local module=$1 pre=$1/prebuilt binary library name path package
    mkdir -p "$pre/lib" "$module/licenses"
    for binary in "$pre"/bin/*; do
        ldd "$binary" 2>/dev/null | awk '$2=="=>"{print $1, $3}' | grep -vE "$RP_OWN" || true
    done | sort -u | while read -r name path; do
        [[ -f $path ]] || { echo "$name was not found" >&2; return 1; }
        cp -L "$path" "$pre/lib/$name"
        package=$(dpkg -S "$(readlink -f "$path")" "$path" 2>/dev/null | head -1 | cut -d: -f1) || true
        [[ -z $package ]] || bundle_licences "$module" "$package"
        [[ $name != libSDL2-* ]] || cp /deps/SDL2-*/LICENSE.txt "$module/licenses/sdl2"
    done
    for binary in "$pre"/bin/*; do
        if patchelf --print-needed "$binary" >/dev/null 2>&1; then patchelf --set-rpath '$ORIGIN/../lib' "$binary"; fi
    done
    for library in "$pre"/lib/*; do patchelf --set-rpath '$ORIGIN' "$library"; done
}

# bundle_i386 MODULE: a self-contained 32-bit side with X11, loader included.
bundle_i386() {
    local module=$1 pre=$1/prebuilt name
    mkdir -p "$pre/i386"
    for name in ld-linux.so.2 libc.so.6 libm.so.6 libgcc_s.so.1 libX11.so.6 libxcb.so.1 libXau.so.6 libXdmcp.so.6 libbsd.so.0 libmd.so.0; do
        cp -L "/lib/i386-linux-gnu/$name" "$pre/i386/$name" 2>/dev/null || cp -L "/usr/lib/i386-linux-gnu/$name" "$pre/i386/$name"
    done
    bundle_licences "$module" libc6 libgcc-s1 libx11-6 libxcb1 libxau6 libxdmcp6 libbsd0 libmd0
}
