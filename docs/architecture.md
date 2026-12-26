# A shared Linux compatibility layer for classic Win32 games

## Scope

RetroPrism targets Linux x86-64 systems with i386 support and x86 games that use DirectDraw and fixed-function Direct3D. The original game runs the simulation. The graphics host receives the scene before rasterization, so it can render at a higher internal resolution. Running x86 code on ARM remains outside the current scope.

Dominion Wars is the first adapter. The proposed design separates system services, legacy DirectX translation and visual enhancements into libraries. Each game or release supplies a profile and, where necessary, a small code adapter. The current tests cover a single release of one game. A second title must validate each shared component before we can consider it reusable.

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

All four runs used a hidden window, a dummy audio driver and scripted navigation. The loop limits the frame rate to about 60 FPS. The captures verify resource selection. They do not measure artistic quality or performance in large battles. All four runs recorded the same 130 unique texture keys along this route, excluding the menu and text layer. The [texture inventory](../games/dominion-wars/mission-1-textures.csv) also identifies the first mission moon and cloud layer by matching the decoded RGB555 uploads.

## Component boundaries

1. **Game adapter.** Move the executable fingerprint, sections, entry point, CD files, state and pointer addresses, camera thresholds and HUD regions into a profile. These details currently span `prepare.py`, `link.py`, `build.sh`, `main.c`, `bridge.h`, `geometry.h`, `renderer.cpp` and `window.h`. Store numbers and paths as data. Reserve per-game functions for logic and transformations.
2. **Win32 services.** The [USA import inventory](../games/dominion-wars/usa-imports.csv) lists 188 entries. Static analysis found 103 explicit cases in `main.c` and 85 generic responses. Some explicit implementations are partial. A default success response can hide errors. Log each missing call once, define its correct result and add a strict test mode before reuse. The inventory excludes virtual COM methods.
3. **Graphics translation.** Preserve surface management, formats, transparency keys, state, matrices and draw order. Add protocol versioning, resource sizes and lifetime tracking. Distinguish the world, radar, preview, text and HUD passes. After changing resolution, apply the inverse transform to pointer coordinates and verify selection targets.
4. **Texture replacement.** Keys combine dimensions with the SHA-256 of normalized RGBA8 data. The renderer substitutes PNGs during GPU upload and leaves the game files untouched. A key can have multiple uses. Targeting only the ship in flight will require the pass and material as well. Hot reload, memory budgets and mixed atlas rules remain open.
5. **Shaders and overlays.** `RetroPrism::overlay` implements F1, F2 and F3 with Cairo, OpenGL timer queries and Linux hardware sensors. The profile identifies the main view and eligible draws. Seven material controls and nine scene effects run before the HUD. More precise material and impact identification will require game-specific simulation data.
6. **Models.** The current packet carries screen position, depth, reciprocal W, color and UVs. It loses the original normals and mesh identity. Capture data before `processVB` and `vertex` in `geometry.h`, along with indices, transforms and material in `gfx.inc`. Trace pretransformed draws back to object loading. The local inventory lists 18 `VM_Sabr` entries in group 55 of `DS9BLT.BLT`. Their mapping to draws remains unverified. Test one rigid GLB mesh with a verified pivot, scale, axes and attachment points. Preserve original collisions and selection.

## Recommended sequence

Establish a repeatable route with checks for the HUD, radar, clicks and color. Extract the Dominion Wars constants and import registry, then validate a second release or title using the same library. For visual improvements, prioritize a finished hull texture and per-pass selection. Before replacing a model, isolate one stable Sabre mesh from two camera positions.

## Graphics module tests

Run both tests from the repository root with a display and an OpenGL 4.6 GPU. On a 3.3-only system, select the compatible test with `ctest --test-dir build -R modules33 --output-on-failure`.

```bash
cmake -S . -B build -DRETROPRISM_DOMINION=ON -DRETROPRISM_TESTS=ON
cmake --build build --target test_modules
ctest --test-dir build --output-on-failure
```

The tests use synthetic geometry and an in-memory texture. They navigate menu rows with keyboard events, verify each mask and compare pixels before, during and after activation. They also check page navigation, impact preview state and the global toggle. A synthetic flare drives the shield and particle tests. The adapter's contact detection is tested separately.
