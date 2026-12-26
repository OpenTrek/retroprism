# RetroPrism

RetroPrism runs classic Windows games on Linux and lets you change how they look. The first supported profile is **Star Trek: Deep Space Nine – Dominion Wars (USA 1.01)**. It runs the original x86 game logic and renders the scene at 1920 × 1080 using OpenGL 3.3–4.6.

## Quick start

You need your own copy of the game and a Linux x86-64 system with i386 support. Check the [build requirements](games/dominion-wars/README.md#requirements) before launching.

Run the following command from the repository root. On first launch, RetroPrism checks the BIN and builds a private installation under `.local/`. Git ignores that directory. The original disc image stays unchanged.

```bash
./launch.sh "/path/to/game.bin"
```

You can omit the path if the disc image is in the [default location](games/dominion-wars/README.md#launch). For later runs, use `./launch.sh`. To test texture replacement, run `./launch.sh --sabre` and look for a yellow grid on the Sabre hull.

| Key | Action |
| --- | --- |
| F1 | Open or close the 16 graphics modules |
| ↑ / ↓ and ← / → | Select a module and switch pages |
| Enter or T | Toggle one module or all modules |
| F2 or F3 | Toggle full telemetry or the FPS counter |
| F12 | Quit |

RetroPrism saves your F1 selection separately for each game and restores it at launch.

See the [Dominion Wars guide](games/dominion-wars/README.md) for the first mission, graphics settings, audio and custom textures. Support is experimental. Game saves and multiplayer are unavailable.

## Standalone model viewer

Run `./viewer.sh` to inspect 14 worlds and 13 fleet models directly from the installed archive. Drag the divider to compare the original surface with your preview. On the planet effects panel, F1–F7 toggle sunlight, atmosphere, clouds, water reflections, displacement, surface detail and subdivision. Press G to apply the preview to planets at the next game launch. See the [viewer controls and planet settings](games/dominion-wars/README.md#model-viewer).

On Badland Moon and Earth, press P to edit [planet modules](games/dominion-wars/README.md#planet-modules). Each world saves its own sunlight and effects. Eight switches work on OpenGL 3.3. The 4.6 path adds compute-generated high clouds or dust and hardware tessellation. Press O to isolate the original archive model and textures.

On Sabre, press I for [ship lighting](games/dominion-wars/README.md#sabre-lighting) and V for a bow view. The Bussard collectors, warp grilles, windows and selective bloom each have a switch and intensity control. G saves the lighting profile independently of the HD material. All four effects support OpenGL 3.3.

Press J on Sabre for [hull geometry and indirect lighting](games/dominion-wars/README.md#sabre-hull). Choose from three subdivision levels, adjust smooth normals, diffuse bounce and colored light spill, then press G to save the hull profile. Press W to inspect the original and subdivided mesh side by side. The same path runs on OpenGL 3.3 and 4.6.

Badland Moon, Earth and Sabre have independent HD materials. On each model, T enables seven maps, K selects an optional external 4K color texture and G saves that model for the next launch. On Badland Moon and Earth, H switches panels. See [HD materials](games/dominion-wars/README.md#hd-materials) for the file layout and controls.

## Development

- [Visual library](src/visual) provides OpenGL rendering, post-processing and texture replacement by content hash.
- [Dominion Wars adapter](games/dominion-wars/src) connects the original 32-bit simulation to the 64-bit graphics and audio processes.
- [Architecture and tests](docs/architecture.md) describes the compatibility layer, test results and plans for additional games.

You can build the graphics library alone without a game disc. Install CMake 3.22+, a C++17 compiler and the development packages for SDL2, OpenGL, libpng and OpenSSL.

```bash
cmake -S . -B build-visual -DRETROPRISM_DOMINION=OFF
cmake --build build-visual --target retro_visual
```

RetroPrism builds independently of ARM Engine.
