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

Run `./viewer.sh` to inspect 14 worlds and 13 fleet models directly from the installed archive. Use the draggable divider to compare original and filtered textures. [Viewer controls and filter settings](games/dominion-wars/README.md#model-viewer) explain how to apply a planet filter to the game.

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
