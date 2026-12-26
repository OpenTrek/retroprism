# RetroPrism

RetroPrism runs classic Windows games on Linux and lets you change how they look. Each game has a profile under [games/](games/) with its own launcher, setup instructions and optional model viewer. Profiles share the OpenGL renderer and graphics modules.

## Quick start

From the repository root, list the available profiles and choose one by its directory name.

```bash
./launch.sh --list
./launch.sh --game dominion-wars "/path/to/game.bin"
./viewer.sh --game dominion-wars
```

With a single profile, `./launch.sh` and `./viewer.sh` select it automatically. With several profiles, use `--game ID` or run the scripts in `games/<id>/` directly. Both shortcuts forward the remaining arguments to the selected script. Use `--` before an argument that would otherwise be a shortcut option.

## Supported games

| Profile | Game | Guide |
| --- | --- | --- |
| `dominion-wars` | Star Trek: Deep Space Nine – Dominion Wars (USA 1.01) | [Requirements](games/dominion-wars/README.md#requirements) · [Launch](games/dominion-wars/README.md#launch) · [Model viewer](games/dominion-wars/README.md#model-viewer) |

Dominion Wars runs the original x86 simulation at 1920 × 1080 with OpenGL 3.3–4.6. Supply your own disc image. The first launch verifies the BIN and builds a private installation under `.local/`. Git ignores this directory. The original disc image stays unchanged. Game saves and multiplayer are unavailable.

## Graphics controls

| Key | Action |
| --- | --- |
| F1 | Open or close the 16 graphics modules |
| ↑ / ↓ and ← / → | Select a module and switch pages |
| Enter or T | Toggle one module or all modules |
| F2 or F3 | Toggle full telemetry or the FPS counter |
| F12 | Quit |

RetroPrism saves your F1 selection separately for each game and restores it at launch.

The Dominion Wars adapter tracks [projectile damage per ship](games/dominion-wars/README.md#combat-damage) in battle. Press **X** in the fleet viewer to try [progressive hull damage](games/dominion-wars/README.md#fleet-damage) with individual shots or per-section damage stages.

The Dominion Wars viewer lets you preview [planet effects](games/dominion-wars/README.md#planet-modules), [HD materials](games/dominion-wars/README.md#hd-materials), [ship lighting](games/dominion-wars/README.md#sabre-lighting) and [hull geometry](games/dominion-wars/README.md#sabre-hull) before applying them to the game. Sabre, Defiant, Akira, Hideki and the Federation freighter have individual material, lighting and geometry profiles.

## Development

- [Visual library](src/visual) provides OpenGL rendering, post-processing and texture replacement by content hash.
- [Adding a game](docs/architecture.md#game-entry-points) describes script discovery, arguments and build registration.
- [Dominion Wars adapter](games/dominion-wars/src) connects the original 32-bit simulation to the 64-bit graphics and audio processes.
- [Architecture and tests](docs/architecture.md) describes the compatibility layer, test results and plans for additional games.

You can build the graphics library alone without a game disc. Install CMake 3.22+, a C++17 compiler and the development packages for SDL2, OpenGL, libpng and OpenSSL.

```bash
cmake -S . -B build-visual -DRETROPRISM_DOMINION=OFF
cmake --build build-visual --target retro_visual
```

RetroPrism builds independently of ARM Engine.
