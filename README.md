<h1 align="center">
  <img src="docs/images/retroprism.svg" width="100%" alt="RetroPrism">
</h1>

<p align="center">
  <strong>Classic Windows games on Linux with OpenGL.</strong><br>
  Play at 1080p and preview new lighting, materials and geometry in 3D.
</p>

<p align="center">
  <a href="#play-dominion-wars"><strong>Play</strong></a> &nbsp; ·
  <a href="https://github.com/OpenTrek/retroprism-launcher"><strong>Launcher</strong></a> &nbsp; ·
  <a href="#hd-port-progress">Progress</a> &nbsp; ·
  <a href="#before-and-after">Compare</a> &nbsp; ·
  <a href="#model-viewer">Viewer</a> &nbsp; ·
  <a href="#add-a-game"><strong>Add a game</strong></a>
</p>

[![The Sabre escorts freighters through the Badlands in the first mission, with the HD interface and volumetric nebula enabled](docs/images/first-mission.webp)](docs/images/first-mission.webp)

<p align="center">
  <em>Star Trek: Deep Space Nine – Dominion Wars</em> &nbsp; · &nbsp; First mission &nbsp; · &nbsp; 1920 × 1080 &nbsp; · &nbsp; OpenGL 4.6
</p>

**Dominion Wars (USA 1.01)** is the first supported game. Its [adapter](https://github.com/OpenTrek/retroprism-games/tree/main/dominion-wars/src) runs the original x86 simulation without Wine or Proton and passes the scene to RetroPrism for rendering. [Help bring another game to Linux.](#add-a-game)

**[Star Trek: Legacy (USA 1.0)](https://github.com/OpenTrek/retroprism-games/tree/main/star-trek-legacy)** is an experimental second profile. Use `./launch.sh --game star-trek-legacy` to start the original campaign or play a local skirmish on Linux with 3D graphics and audio. The default shortcuts still select Dominion Wars.

## Play Dominion Wars

### With the launcher

[**RetroPrism Launcher**](https://github.com/OpenTrek/retroprism-launcher) is the easiest way to play. It is a desktop app for Linux, shipped as one AppImage, with no account and no store.

1. [Download the latest preview](https://github.com/OpenTrek/retroprism-launcher/releases) and allow the file to run.
2. Select **Install from your disc** and choose your `.bin` image (USA 1.01).
3. When the check finishes, select **Play**.

The AppImage carries the engine and Dominion Wars, so you need no compiler, Python or 32-bit libraries. Each game page offers **Everything in HD**, **OpenGL 3.3** and a **development session** that opens any mission. **Catalog** adds other games as they become available, and you still need your own disc for each. It is a preview, so it can lag behind the code in these repositories. See its [requirements and known limits](https://github.com/OpenTrek/retroprism-launcher#what-you-need).

### From source

You'll need **Linux x86-64 with i386 support**, an X11 display, OpenGL 3.3 or later and **your own USA 1.01 disc image**. Install the [build dependencies](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#requirements) first, then replace the example BIN path below.

```bash
git clone https://github.com/OpenTrek/retroprism.git
git clone https://github.com/OpenTrek/retroprism-games.git
cd retroprism
./launch.sh --game dominion-wars --hd-all "/path/to/Dominion Wars.bin"
```

The launcher checks the BIN and builds a private installation in `.local/`, leaving the disc untouched. **`--hd-all`** enables every available effect and sets hull subdivision to **level 3** for all ships except the Keldon, plus every station. Your saved profiles stay unchanged.

| From the project folder | Command |
| --- | --- |
| All HD effects | `./launch.sh --hd-all` |
| Saved settings | `./launch.sh` |
| 3D model viewer | `./viewer.sh` |

With Badlands HD enabled, [plasma columns drain shields and damage hulls](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#combat-damage). Use `DW_PLASMA_DAMAGE=0 ./launch.sh --hd-all` for a visual-only storm.

**First mission** · New Game → Federation Alliance Missions → Fleet Setup → Sabre → Captain → Monique Bilecki → Launch Fleet

> [!NOTE]
> Use **Esc → Save Game** for a manual save and **Load Game** to resume a [saved game or autosave](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#saved-games). We tested the first mission on OpenGL 3.3 and 4.6. The full campaign is unverified. Multiplayer and video playback are unavailable.

## HD port progress

![HD port progress for Dominion Wars. Combat effect frames 692 of 692; Planets and moons 15 of 15; Ships 31 of 31; Stations, docks and platforms 12 of 12; Space backdrops 26 of 26; Captain portraits 60 of 60](docs/images/hd-progress.svg)

The bars count assets in the USA 1.01 archive that RetroPrism replaces or rebuilds. The categories measure different things, so there is no overall percentage.

The repainted color maps are private and not included here. Without them, `--hd-all` enlarges the original ship and planet textures and adds procedural relief. Painted backdrops stay original, while star fields are redrawn in code.

<details>
<summary><strong>What each bar counts</strong></summary>

| Category | HD | Limits |
| --- | --- | --- |
| **Combat effect frames** | Explosions, plasma, weapons fire, discharges, shield impacts and shockwaves | Shockwaves have only been checked on a test bench |
| **Planets and moons** | 14 worlds and the shattered planet | None |
| **Ships** | 31 classes with HD materials and refined hulls. The Keldon keeps its original geometry. `--legacy` adds replacement models for 18 classes. | The 16 newest classes keep their original textures once damaged |
| **Stations, docks and platforms** | Deep Space Nine, starbases, docks, sensor arrays and weapon platforms | Only Deep Space Nine has a `--legacy` model |
| **Space backdrops** | 26 star fields and distant scenes | None |
| **Captain portraits** | All 60, enlarged 3× with classical filters that keep every feature | The source photos are only 100 × 115 |

The interface has no fixed asset count. The combat HUD, lettering, star chart and pause screen [render in HD](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#hd-interface-and-text), and artwork that RetroPrism doesn't recognize keeps its original look. Video playback is unavailable.

</details>

## Before and after

Each pair uses the same camera angle. The Sabre and Earth come from the viewer. The Badlands show the same frame from the first mission with only **Badlands HD** toggled. Select an image for a closer look.

| Original game assets | RetroPrism HD |
| :---: | :---: |
| [![Sabre with the original hull and engine textures](docs/images/sabre-original.webp)](docs/images/sabre-original.webp) | [![Sabre with a subdivided hull, bright blue warp grilles and red Bussard collectors](docs/images/sabre-hd.webp)](docs/images/sabre-hd.webp) |
| Sabre · 392 triangles | [Level 2 subdivision](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#sabre-hull) · 6,272 triangles · [Ship lighting](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#sabre-lighting) |
| [![Earth with the original low resolution surface](docs/images/earth-original.webp)](docs/images/earth-original.webp) | [![Earth with cloud cover, atmospheric scattering and sunlight on the ocean](docs/images/earth-hd.webp)](docs/images/earth-hd.webp) |
| Earth · Original surface | [Atmosphere, clouds and ocean reflections](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#planet-modules) |
| [![Original orange cloud layers behind the Sabre in the first mission](docs/images/badlands-original.webp)](docs/images/badlands-original.webp) | [![Plasma columns rising through the clouds around the Sabre](docs/images/badlands-hd.webp)](docs/images/badlands-hd.webp) |
| Badlands · Original storm | [Badlands HD](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#graphics) · Turbulent clouds and plasma columns |

Run `./viewer.sh --badlands` to [compare the storm in motion](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#effects-viewer). Turn with **← / →** and fly with **W / S**. The plasma columns stay in place as you approach or pass them.

RetroPrism builds materials from your disc. These comparisons also use [optional 2K color maps](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#hd-materials). The private 2K and 4K packs are excluded from the repository.

## Model viewer

Explore **15 planets and moons, 31 ships and 12 stations and platforms** without starting a mission. Press <kbd>Tab</kbd> to switch catalogs, drag to rotate and scroll to zoom. In split view, drag the divider to compare both versions. Press <kbd>A</kbd> for a full view.

| Hull and lighting | Progressive damage |
| :---: | :---: |
| [![Sabre in the 3D viewer with hull subdivision and indirect lighting controls](docs/images/hull-viewer.webp)](docs/images/hull-viewer.webp) | [![Multiple glowing impacts on the Sabre in the damage viewer](docs/images/damage-viewer.webp)](docs/images/damage-viewer.webp) |
| <kbd>J</kbd> Hull geometry · <kbd>I</kbd> Lighting | <kbd>X</kbd> Test impacts · <kbd>Z</kbd> Undo a shot |

- **Ships** · Press <kbd>M</kbd> to compare hull geometry and <kbd>W</kbd> to toggle triangle edges. On every ship and station, use <kbd>T</kbd> to toggle all effects on the current panel and <kbd>G</kbd> to save its settings.
- **Planets** · All 15 worlds support [HD materials](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#hd-materials). Press <kbd>H</kbd> to switch to global effects. On Earth or Badland Moon, press <kbd>P</kbd> for [planet effects](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#planet-modules).
- **Damage** · In [damage mode](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#fleet-damage), hit the same spot twice. Rotate the ship to see how the crater follows the hull. Press <kbd>D</kbd> to repair it.

[All viewer controls](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#model-viewer) · [Fleet profiles](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#fleet-profiles) · [Combat damage](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#combat-damage)

## In-game controls

| Key | Action |
| --- | --- |
| <kbd>F1</kbd> | Open the [graphics and HUD modules](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/README.md#graphics). Use the arrow keys to select a module or change pages. |
| <kbd>Enter</kbd> / <kbd>T</kbd> | Toggle the selected module or all modules while the menu is open. |
| <kbd>F2</kbd> / <kbd>F3</kbd> | Show full telemetry or just the FPS counter. |
| <kbd>F12</kbd> | Quit the game. |

F1 changes are saved per game during a normal launch. With `--hd-all`, changes last only until you quit. The panels follow your system language in English or Spanish. Add `--lang en` or `--lang es` to choose one.

<details>
<summary><strong>See the graphics menu and telemetry in action</strong></summary>

[![Graphics controls on the left and frame times, memory usage and GPU telemetry on the right](docs/images/graphics-menu.webp)](docs/images/graphics-menu.webp)

```bash
DW_STATS=full ./launch.sh --game dominion-wars --hd-all
```

</details>

## How the project is split

The engine, the games and the launcher live in separate repositories, so a new game changes neither the engine nor the launcher.

| Repository | What it holds |
| --- | --- |
| [**retroprism**](https://github.com/OpenTrek/retroprism) (this one) | The engine: renderer, shared visual library, launch scripts and the tools that package games |
| [**retroprism-games**](https://github.com/OpenTrek/retroprism-games) | The games, one folder each with its profile, adapter, mods and tests. Each folder names the engine commit it builds with |
| [**retroprism-launcher**](https://github.com/OpenTrek/retroprism-launcher) | The desktop app that checks your disc, prepares the game and starts it |

To build from source, clone `retroprism` and `retroprism-games` side by side. Published game packages form a [catalog](docs/architecture.md#catalog-and-downloads) that the launcher reads, so a game can be added or updated without a new launcher release.

## Add a game

**Which game should we support next?** Start with a 32-bit Windows game that uses DirectDraw or fixed-function Direct3D. Each release needs an adapter, and there are several ways to help.

| I want to… | Start here |
| --- | --- |
| **Suggest a game** | [Open a game proposal](https://github.com/OpenTrek/retroprism/issues/new?template=game-proposal.md) with the title, release and a first scene to test. |
| **Help test a release** | [Find an existing issue](https://github.com/OpenTrek/retroprism/issues) and share your Linux distribution, GPU, driver and steps to reproduce the result. |
| **Build an adapter** | Follow the [game profile guide](docs/architecture.md#game-modules) and use [Dominion Wars](https://github.com/OpenTrek/retroprism-games/tree/main/dominion-wars) as a working example. Start by getting the main menu to load reliably. |

Keep disc images, game binaries, extracted textures and private builds out of issues and pull requests.

<details>
<summary><strong>Developer quick start · No game disc required</strong></summary>

The [shared visual library](src/visual/) builds independently of ARM Engine. Install CMake 3.22+, a C++17 compiler and development packages for SDL2, OpenGL, libpng and OpenSSL.

```bash
cmake -S . -B build-visual -DRETROPRISM_GAME_DIRS=
cmake --build build-visual --target retro_visual
bash tests/dispatch.sh
./launch.sh --list
```

Each game is a [module](docs/architecture.md#game-modules): a folder with a `profile.json`, its scripts and its adapter. They live in [retroprism-games](https://github.com/OpenTrek/retroprism-games), one folder each. RetroPrism finds a checkout of it beside this one, and any folder listed in `RETROPRISM_GAMES`, so a new game needs no change to the engine. [Packaged games](docs/architecture.md#catalog-and-downloads) can also be added one by one, without a checkout or a compiler.

When one stable profile is installed, the shortcuts select it automatically. Use `--game ID` to select an experimental profile or choose between multiple stable profiles. Both shortcuts forward the remaining arguments. Use `--` to end shortcut option parsing.

[Architecture](docs/architecture.md) · [Renderer tests](docs/architecture.md#graphics-module-tests) · [Dominion Wars source](https://github.com/OpenTrek/retroprism-games/tree/main/dominion-wars/src)

</details>

## License and legal

RetroPrism's code is free software under the [GNU General Public License, version 3 or later](LICENSE). You may use, study, change and share it under those terms. It comes without warranty.

The license covers what this project created. It does not cover the original games, their files or designs, the screenshots that show them, or the [launcher art](https://github.com/OpenTrek/retroprism-games/blob/main/dominion-wars/art/README.md) that recreates the original cover. The ship models are fan-made. The license applies to our work on them and gives no rights to the *Star Trek* designs they depict.

This is an unofficial fan project, not affiliated with or endorsed by CBS Studios, Paramount, Simon & Schuster or any other rights holder. *Star Trek* and related marks belong to their respective owners. No game files are included: bring your own disc.
