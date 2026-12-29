# A shared Linux compatibility layer for classic Win32 games

## Scope

RetroPrism targets Linux x86-64 systems with i386 support and x86 games that use DirectDraw and fixed-function Direct3D. The original game runs the simulation. The graphics host receives the scene before rasterization, so it can render at a higher internal resolution. Running x86 code on ARM remains outside the current scope.

Dominion Wars is the first adapter. The proposed design separates system services, legacy DirectX translation and visual enhancements into libraries. Each game or release supplies a profile and, where necessary, a small code adapter. The current tests cover a single release of one game. A second title must validate each shared component before we can consider it reusable.

## Game modules

A game is a module: one folder with everything RetroPrism needs to know about it. The engine names no game, and a module can live anywhere. Ours share one repository, [retroprism-games](https://github.com/OpenTrek/retroprism-games). [runtime/registry.py](../runtime/registry.py) is the only code that looks for them, and both the shortcuts and the launcher interface use it.

| Setting | Meaning |
| --- | --- |
| `RETROPRISM_GAMES` | Folders to search first, separated by `:`. Each is a module or a folder of modules. The first module with an id wins, and `../retroprism-games` comes next. Last comes the newer of the copy in `games/`, which only a package has, and the one [downloaded](#catalog-and-downloads). |
| `RETROPRISM_ENGINE` | The engine folder. The shortcuts and the CLI set it for every module script. In retroprism-games, a script run directly falls back to a checkout of the engine beside that repository. |
| `RETROPRISM_GAME_DIRS` | CMake list of modules to compile. The default is every stable module the registry finds. An empty value builds the engine alone. |

A module contains these files.

| File | Purpose |
| --- | --- |
| `profile.json` | Facts only. `schema` is the version of this file and `engine` the version of the contract described here. Both are 1. A module that asks for another one is skipped with a message. `version` is the module's own, as `1.2.3`: raise it with every change that players should get. |
| `runtime.py` | `status`, `prepare`, `play` and `view` for the launcher. |
| `launch.sh`, `viewer.sh` | Executable entry points for the shortcuts. The viewer is optional. Both receive the remaining arguments and the caller's working directory. |
| `src/CMakeLists.txt` | The compiled adapter, if there is one. It links `RetroPrism::visual` and `RetroPrism::overlay`. |
| `package.sh` | Fills a folder with what players download, compiled programs included. Without it the game works from a checkout only. |
| `tests/` | Checks that belong to the game. Register them in its CMake file. |

To add a game, follow these steps.

1. Create the folder, in retroprism-games or anywhere else, and choose a stable `id`. Never change `id` or `install` later, because saved games live in the `install` folder.
2. Keep installation, disc checks, mods, switches, texts and documentation in the module. Resolve its resources relative to the script and user paths relative to the caller. Take engine files from `RETROPRISM_ENGINE`.
3. Set `experimental` to `true` until the game is ready. It stays listed and selectable, but the shortcuts never pick it by themselves and the default build leaves it out. With several stable games, supply `--game ID`.
4. Give CMake targets unique names. Shared code for the 32-bit side, such as the PCM mixer, is in [src/host](../src/host/). Never include files from another game.
5. When an option needs another game, name that game in the option's `requires`. The option is offered only when its module is present, and `context.dependency(id)` returns where that game is installed.
6. Never write inside the module. An update replaces the whole folder, and in a package it is read-only.
7. Run `bash tests/dispatch.sh`, `bash tests/cli.sh` and `python3 -B tests/catalog.py`. None needs a game or a display. [The demo module](../tests/fixtures/demo-game/) is the smallest working example.

## Launcher interface

[runtime/cli.py](../runtime/cli.py) is the entry point for a launcher or any other program. `list`, `status`, `prepare`, `play` and `view` answer with one JSON object per line on stdout; a disc reader, a build and the game itself write to stderr, so the two streams never mix. Exit codes separate a malformed request, an unknown profile, a game that is not prepared, a missing disc image, an unsupported release, a missing dependency, a failed step, no connection, a refused download and a game that is still running. A caller never passes environment variables or paths inside the installation: it names a game, its options and its disc image.

`RETROPRISM_HOME` moves every installation out of `.local/`, and `RETROPRISM_RUNTIME` points at prepared binaries. The shell shortcuts honour `RETROPRISM_HOME` as well, so a developer and a launcher share one installation.

A profile answers the CLI with two files beside its scripts.

- `profile.json` holds only facts: the release it supports, the file extensions of its disc image, its options and the commands and libraries it needs. It also names the title, the series, a sentence in `about` and the art a launcher shows, as files inside the profile. Say where that art comes from in a README beside it. `translations` holds the same texts in other languages, by language code: `about`, `disc` for the hint about the disc image, and `options` with a `name` and `summary` for each id. A launcher needs no text of its own for a new game.
- `runtime.py` holds the logic: `status`, `prepare`, `play` and `view`. `status` reports what is installed, whether the profile kept the release executable and what is missing. `prepare` reports its progress through `context.stage`. `play` and `view` return the command to run, so starting a game stays with the profile's own entry points.

## Adapter templates

[dominion-wars/src/link.py](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/src/link.py) assembles the adapter from [usa-slots.csv](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/src/usa-slots.csv), the committed import table of the release, and leaves every byte that belongs to the game as zero. [fill.py](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/src/fill.py) completes that template on the owner's machine once the executable's SHA-256 matches, so a build can be shared while the release cannot. `prepare` keeps the executable inside the installation, and a later adapter is rebuilt without the disc.

## Catalog and downloads

[runtime/catalog.py](../runtime/catalog.py) adds games without a new version of the engine. The catalog is one `index.json` published with the packages: for each game, what `profile.json` says about it, the cover, and the address, size and SHA-256 of its package.

| Command | Effect |
| --- | --- |
| `cli.py catalog` | The catalog as it was last fetched, and which games are here or have an update. No network. |
| `cli.py catalog --refresh` | Fetch the index and the covers that are missing. |
| `cli.py install --game ID` | Add a game, or bring it up to date. |
| `cli.py remove --game ID` | Take a downloaded game away. What it prepared stays, saved games included. |

Everything lives in `.modules/` inside `RETROPRISM_HOME`. A module runs code, so there is only one index, addresses must be HTTPS, a package must match its size and hash, and an archive with links or paths outside its folder is refused. A module appears complete or not at all, and one that is running is never replaced. `RETROPRISM_INDEX` points at another index for tests; plain HTTP is accepted from this computer only.

## Linux packages

Two kinds of package let people play without a compiler. Both are built with podman or docker on Ubuntu 22.04, for glibc 2.35 and later, and neither sees a disc.

- `runtime/package/module.sh GAME OUTPUT` builds one game into `<id>-<version>.tar.xz`. It runs the game's `package.sh` in the container, without a network. The functions in [bundle.sh](../runtime/package/bundle.sh) copy the libraries a desktop may lack, the 32-bit side and their licences. Each module carries its own copies, so a new package cannot break an older one. The C library, the display, the graphics driver and fontconfig stay the player's own.
- `runtime/package/build.sh OUTPUT [PACKAGE...]` builds what a launcher ships: Python, the command line interface and the games in those packages, which then work without a download.

`python3 runtime/package/pack.py index PACKAGES OUTPUT --previous INDEX` writes the index. It keeps the games of the previous one, and refuses a package that changed without a new version.

Dominion Wars puts its programs in `prebuilt/`. When that folder exists, the profile completes the adapter template instead of compiling and links to the packaged programs on every start.

## Design references

| Source | Design choice | Rationale |
| --- | --- | --- |
| win32_layer [SDL](https://github.com/borancar/win32_layer/blob/master/src/sdl.cpp), [DirectDraw](https://github.com/borancar/win32_layer/blob/master/src/ddraw.cpp) and [sound](https://github.com/borancar/win32_layer/blob/master/src/dsound.cpp) | Separate host services from the game API and use a controlled clock for tests. | Its 8-bit and 16-bit surface presentation and mixer provide comparisons for palettes, transparency, cursors and audio. The [README](https://github.com/borancar/win32_layer) describes Army Men II and a custom Commandos loader that reaches the menu. |
| WINS [library registry](https://github.com/DannyBaanks/WINS/blob/master/native/wins_libs.zig) and [coverage](https://github.com/DannyBaanks/WINS/blob/master/libs/GAPS.md) | Track imports by DLL and release. Record symbol resolution and verified behavior separately. | A coverage report exposes gaps before bringing up another title. The Zig PE loaders could eventually replace the release-specific linker. |
| WINS [DirectDraw](https://github.com/DannyBaanks/WINS/blob/master/native/wins_ddraw.zig), [D3D9 on OpenGL](https://github.com/DannyBaanks/WINS/blob/master/native/wins_d3d9_gl.zig) and [D3D11](https://github.com/DannyBaanks/WINS/blob/master/native/wins_d3d11_gl.zig) | Study state tracking, per-program caches and texture updates after Unlock. Keep the existing legacy D3D adapter. | The reviewed D3D9 implementation listed flexible vertex formats and fixed-function processing as pending. Dominion Wars needs both. DirectDraw handles 2D surfaces and D3D11 targets a later shader generation. |
| Local ps2-native checkout, including `include/ps2native/opengl.hpp`, `modules.hpp`, `src/material24.cpp`, `shader_modules.cpp` and `integration/` | Use a shared rendering library, per-title material rules, an F1 menu, effect status and pixel tests. | VRAM, palette, GS register and 24-specific signature rules belong to PS2. The reviewed files provided no general-purpose PC model loader. |

The comparison covered source and documentation. The other projects' games were never run during the review. [win32_layer](https://github.com/borancar/win32_layer#license) declares GPL v2 or later. [WINS](https://github.com/DannyBaanks/WINS/blob/master/LICENSE) and the local ps2-native license declare MIT. Check file-level notices and dependencies before importing any code.

The prototype uses none of those three projects' code. It builds the OpenGL implementation from earlier work as a local library without linking Nova Low. Maintaining separate copies can lead to divergence.

## First mission evidence

The clean build from the BIN and the development build produced identical renderer executables. CMake builds `retro_visual` with SDL2, OpenGL, libpng and OpenSSL. The build requires neither ARM Engine nor Zig. The original review left the previous launcher and local reference projects unchanged.

| Initial test on a GTX 1070 at 1920 × 1080 | Observation |
| --- | --- |
| Baseline, OpenGL 4.6 | The mission entered simulation and averaged 57.8 FPS over 360 frames. |
| Background replacement, 4.6 | A 1024 × 1024 grid replaced a 256 × 256 background strip. The original F1 shortcut enabled the detail filter. |
| Six diagnostic textures, 3.3 | The hull, interface elements and background were distinguishable. The run averaged 58.1 FPS over 360 frames. |
| Hull only, 4.6 | A yellow 1024 × 1024 PNG replaced the 256 × 256 Sabre texture on both the hull and thumbnail. The run averaged 57.7 FPS over 360 frames. |

All four runs used a hidden window, a dummy audio driver and scripted navigation. The loop limits the frame rate to about 60 FPS. The captures verify resource selection. They do not measure artistic quality or performance in large battles. All four runs recorded the same 130 unique texture keys along this route, excluding the menu and text layer. The [texture inventory](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/mission-1-textures.csv) also identifies the first mission moon and cloud layer by matching the decoded RGB555 uploads.

## Component boundaries

1. **Game adapter.** Move the executable fingerprint, sections, entry point, CD files, state and pointer addresses, camera thresholds and HUD regions into a profile. These details currently span `prepare.py`, `link.py`, `build.sh`, `main.c`, `bridge.h`, `geometry.h`, `renderer.cpp` and `window.h`. Store numbers and paths as data. Reserve per-game functions for logic and transformations.
2. **Win32 services.** The [USA import inventory](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/usa-imports.csv) lists 188 entries. Static analysis found 103 explicit cases in `main.c` and 85 generic responses. Some explicit implementations are partial. A default success response can hide errors. Log each missing call once, define its correct result and add a strict test mode before reuse. The inventory excludes virtual COM methods.
3. **Graphics translation.** Preserve surface management, formats, transparency keys, state, matrices and draw order. Add protocol versioning, resource sizes and lifetime tracking. Distinguish the world, radar, preview, text and HUD passes. After changing resolution, apply the inverse transform to pointer coordinates and verify selection targets.
4. **Texture replacement.** Keys combine dimensions with the SHA-256 of normalized RGBA8 data. The renderer substitutes PNGs during GPU upload and leaves the game files untouched. A key can have multiple uses. Targeting only the ship in flight will require the pass and material as well. Hot reload, memory budgets and mixed atlas rules remain open.
5. **Shaders and overlays.** `RetroPrism::overlay` implements F1, F2 and F3 with Cairo, OpenGL timer queries and Linux hardware sensors. The profile identifies the main view and eligible draws. Seven material controls and nine scene effects run before the HUD. More precise material and impact identification will require game-specific simulation data.
6. **Models.** The current packet carries screen position, depth, reciprocal W, color and UVs. It loses the original normals and mesh identity. Capture data before `processVB` and `vertex` in `geometry.h`, along with indices, transforms and material in `gfx.inc`. Trace pretransformed draws back to object loading. The local inventory lists 18 `VM_Sabr` entries in group 55 of `DS9BLT.BLT`. Their mapping to draws remains unverified. Test one rigid GLB mesh with a verified pivot, scale, axes and attachment points. Preserve original collisions and selection.

## Recommended sequence

Establish a repeatable route with checks for the HUD, radar, clicks and color. Extract the Dominion Wars constants and import registry, then validate a second release or title using the same library. For visual improvements, prioritize a finished hull texture and per-pass selection. Before replacing a model, isolate one stable Sabre mesh from two camera positions.

## Graphics module tests

Run the full test suite from the repository root with a display and an OpenGL 4.6 GPU. On a 3.3-only system, select the compatible test with `ctest --test-dir build -R modules33 --output-on-failure`.

```bash
cmake -S . -B build -DRETROPRISM_TESTS=ON
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

The tests use synthetic geometry and an in-memory texture. They navigate menu rows with keyboard events, verify each mask and compare pixels before, during and after activation. They also check page navigation, impact preview state and the global toggle. A synthetic flare drives the shield and particle tests. The adapter's contact detection is tested separately.

## Planet rendering

The viewer and game share the settings in `planet-filter.hpp`, sphere reconstruction in `planet-mesh.hpp` and the OpenGL material in `src/visual/planet-shader.hpp`. The adapter identifies known planet textures by their original content hash before PNG replacement. The original cloud layer has a separate key. Only depth-tested world geometry receives the new surface shader. The fleet, HUD and F1 menu keep their existing paths.

The legacy draw contains projected triangles with reciprocal W. For a complete sphere, the adapter undoes perspective, estimates the center and radii from its bounds and packs normals into the unused vertex field. Optional CPU subdivision projects edge midpoints back onto the sphere and preserves UV seams. The level depends on screen size. Invalid geometry or an excessive vertex count falls back to the original draw. This approach assumes a single globe per draw. It needs no hardware tessellation. Both OpenGL 3.3 and 4.6 use the same effects.

The shader estimates elevation from luminance and water from color. It integrates six density samples per fragment for moving clouds. The halo uses the far side of an expanded mesh with depth testing. These are visual approximations. They leave game physics and selection unchanged.

| Reference | Adaptation |
| --- | --- |
| ARM Engine `2b35d38`, `modules/scene3d/include/nlow/planet.glsl` | Apply the daylight curve and material-dependent haze to mesh normals instead of a flat disk. |
| ps2-native `0b1d905`, `src/shader_modules.cpp` and `include/ps2native/modules.hpp` | Combine independent material switches and adapt the GGX visibility term for water. |
| umk3-3d `9a66c3c`, `engine/visor.c`, `engine/render/light3.c` and `tools/bake_material.py` | Compare lighting on the same mesh and estimate height from luminance in the shader, without offline baking. |

These projects are development references. Building and running RetroPrism requires none of their files.

## HD material path

The Dominion Wars adapter matches Badland Moon, Earth and Sabre using hashes of the unmodified game uploads. The viewer uses their catalog groups. Only opaque depth-tested world draws are eligible. Material selection follows the approach in ps2-native's material24.cpp. A complete pack is validated before GPU upload. The color, tangent normal, packed roughness/metallic/occlusion/height and emission textures occupy four extra texture units. An optional external color variant replaces the first binding. The viewer binds the same shader only on side B.

The shader adapts the derivative tangent frame from umk3-3d's skinshader.c and guards degenerate UVs. The viewer supplies vertex normals. The game reconstructs Sabre face normals from projected triangles. Earth and Badland Moon use the shared sphere fit. The height gradient follows ARM Engine's mesh.frag, and night lights adapt planetShade to a fixed UV mask. The GGX visibility term and animated water phases come from ps2-native's shader_modules.cpp. The glowing pixels also feed the existing emission buffer for bloom. No extra geometry passes or compute shaders are required.

The baker preserves the original color alpha at nearest-neighbor coordinates. It estimates cavity occlusion from texture height rather than tracing mesh visibility. City lights are procedural. The external color map changes neither collision geometry nor the UV layout.

Badland Moon uses the group 106 surface and the separate group 126 additive layer. The mineral mask controls warm reflection from exposed rock and the emission map approximates thermal fissures. The optional 4K cloud map is uploaded as one channel and replicated into RGB. It changes only the cloud color, preserving the original alpha and blend mode. The viewer keeps original clouds on side A.

## Per-world rendering

The viewer selects groups 106 and 102 by catalog ID. The game identifies the original upload before any PNG substitution. Both use the same profile loader, sphere fit and Canvas draw path. Per-world settings follow the game profile directory. The global lighting angle applies until a per-world module is enabled. A per-world replacement takes precedence over overlapping global effects (regolith over sunlight, ocean over water reflection, scattering over atmosphere, volume over clouds, GPU displacement over CPU relief and subdivision). Group 126 is still an independent additive shell. Ships and other planets keep their existing paths.

The GLSL ports in `src/visual/orbit-shader.hpp` and `orbit-gpu.hpp` adapt the following WGSL sources from `fable-space-program` at `9490cae5`, under `src/render`.

| Source | Adaptation |
| --- | --- |
| `terrain/shaders/lighting.ts` | Hapke opposition, phase and multiple scattering with fixed soil parameters |
| `ocean/shaders/waterBrdf.ts` | Wind-dependent slope variance and dielectric reflection, assuming 6 m/s |
| `atmosphere/shaders/model.ts` | Density profiles, phase functions and analytic segment integration in globe units |
| `atmosphere/shaders/clouds.ts` | Periodic gradient noise and inverted Worley cells with fewer octaves, sampled along eight steps |
| `core/post/tonemap.ts` | AgX matrices, contrast polynomial and saturation applied locally to the planet |

The 3.3 path renders a 48³ RGBA8 volume one slice at a time into a temporary framebuffer. The 4.6 path can dispatch a compute shader to populate a 96³ immutable volume with extra high-frequency erosion. Each volume is generated on first use, mipmapped and cached per canvas. F9 uses the high-resolution volume for a second layer and any enabled lower clouds or shadows. The sampler uses unit 5.

F10 evaluates equal-spaced triangle patches with a shared even level of 2, 4 or 6 based on the projected radius. The evaluation shader interpolates the archive UVs, projects interpolated normals onto the sphere and displaces screen positions using the height map or color luminance. This preserves the guest depth convention. The displayed triangle count is calculated from the patch level. Compute and tessellation are optional features introduced after 3.3. RetroPrism selects them together only on its 4.6 path.

With tests enabled, `ctest` checks independent profiles, fallback and resets. The viewer's `--check PREFIX` runs per-switch pixel comparisons, checks that the archive side and full original view stay unchanged, and writes comparison images without saving preferences.

## Sabre lighting

The viewer selects the Sabre by catalog group 55. The game matches its source texture before any mod and tracks the texture handle only until the next upload. Lighting applies to opaque depth-tested world triangles. The adapter sets the light uniforms immediately before the Sabre draw and clears them immediately afterward. The shader uses the repeating 256-unit UV atlas and color differences to separate the two nacelle regions from hull markings. The original texture remains the mask source when a material pack supplies the color. Window groups use a stable UV hash. The three shader classes replace the existing highlights within their masks to limit clipping.

For selective bloom, the renderer attaches a third RGBA16F color target on demand. Opaque fragments write either the selected radiance or zero, so nearer geometry occludes the emitters. Additive objects use the existing global emission target. The lighting pass samples three scales of the selected texture's mip chain and reduces the halo on highlights. The effect runs before the HUD. The viewer copies its background into the scene attachment and restricts the resolve to side B. No compute dispatch, global bloom setting or external texture is required.

The GPU tests check that a separate additive marker stays unchanged and that the halo disappears after the feature is disabled. The viewer's `--check` also checks the individual switches, animated regions, intensity controls, archive isolation and switching to another ship.

## Sabre geometry and diffuse transfer

The adapter reads the four intact Sabre sections from the installation. It groups vertices at identical model-space positions for adjacency and retains separate UVs at texture seams. A shared quadratic offset bends each eligible edge according to its endpoint normals. Boundaries, edges with more than two incident faces and creases sharper than 60 degrees remain linear. The viewer rebuilds on level changes. The game builds once for the configured level. A static vertex buffer stores the result with precomputed light transfer attributes. The guest's 32-byte vertex packet stays unchanged.

The game can reorder sections. The adapter identifies unambiguous triangles by their original UV triples and fits the four affine rows of the model-to-clip transform by least squares. It verifies screen coordinates, depth and reciprocal W against every submitted corner. Only a complete matching opaque draw with a uniform mission tint can use the new buffer. Failed fits use the submitted geometry. The viewer has a separate depth convention and uses its own vertex lighting. The renderer counts the replacement triangles in the overlay.

Each receiving vertex integrates area, direction and facing over nearby triangular surfaces approximated as finite disks. The first directional moment is transformed into view space for a diffuse bounce estimate. Coverage attenuates ambient illumination. Separately, atlas samples are mapped to points on the original triangles and clustered by emitter type and model-space cell. Their distance and facing weights feed three light spill channels. The shader combines these with the current Sabre lighting settings before applying emitter highlights and selective bloom. This approximation omits visibility rays, multiple bounces and external occluders. All operations use CPU preprocessing and GLSL 3.30 vertex and fragment shaders.
