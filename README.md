# Voxel Life — Simulated Battlefield Game

A small first-person voxel survival and battlefield game built with **modern OpenGL**
(Core Profile, OpenGL 3.3). The player explores a procedurally generated block world,
gathers resources, survives against wild animals, manages a village, and can join a
two-team soldier battle.

This repository is the semester project for the **Software Engineering** course
(Neptun code DTR5N0, tutor: P. Mileff).

## Highlights

- Voxel world with chunks, procedural terrain, a village, and day/night cycle.
- Survival mechanics: health, hunger, stamina, resource gathering, crafting.
- AI simulation: villagers with jobs, deer, boars, wolves, bears, and soldiers.
- Battle mode: two teams of AI soldiers plus the player, melee and ranged weapons.
- Block break / place, raycast entity targeting, damage numbers, HUD and hotbar.
- Binary save / load: world seed, block edits, and simulation state.
- Offline command-line modes: screenshot capture, headless simulation, save test.

## Technology

| Item | Choice |
| --- | --- |
| Language | C++20 |
| Graphics | Modern OpenGL 3.3 Core Profile, GLAD loader |
| Window / input | GLFW 3 |
| Math | GLM |
| Image | stb_image (header only) |
| Build | Visual Studio 2022 / MSBuild, x64 |

## Project Structure

```
VoxelLife.slnx / VoxelLife.vcxproj   Visual Studio solution and project
build.bat                           Command-line build script
assets/
  shaders/                          GLSL vertex / fragment shaders
src/
  main.cpp                          Entry point and command-line modes
  engine/                           Window, shader, texture atlas, asset paths
  game/                             Game loop, input, HUD, war mode
  player/                           Player movement, camera, raycast
  render/                           Renderer, entity renderer, frustum culling, HUD
  sim/                              Entities, survival, settlement, time, save game
  world/                            Blocks, chunks, world gen, village gen
external/                           GLAD, GLFW, GLM, stb headers and GLFW library
docs/
  screenshots/                      Early development screenshots
  SoftwareSpecification.md          Software specification document
```

## Build and Run

### Option A — Visual Studio

1. Open `VoxelLife.slnx` (or `VoxelLife.vcxproj`).
2. Select configuration **Release / x64** (or Debug / x64).
3. Press **Ctrl+F5** to run.

### Option B — Command line

```
build.bat Release
```

Then run:

```
bin\Release\VoxelLife.exe
```

The post-build step copies `assets/` next to the executable.

### Command-line arguments

| Argument | Meaning |
| --- | --- |
| `--screenshot <out.png> [hour] [weaponTier] [combatDemo] [war]` | Render one frame and save it. |
| `--simulate <seconds> [hour] [war]` | Run a headless simulation without a window. |
| `--savetest` | Verify save and load round-trip. |

## Controls

| Key / Mouse | Action |
| --- | --- |
| `W A S D` | Move |
| Mouse | Look around |
| `Space` | Jump (fly up when flying) |
| `Left Shift` | Fly down |
| `Left Ctrl` | Sprint |
| `F` | Toggle fly |
| Left mouse button | Attack / break block |
| Right mouse button | Place block / scope (sniper) |
| `R` | Reload weapon (war mode) |
| `Q` | Start war battle |
| `1`–`9`, `0` | Select block in hotbar |
| `E` | Interact / eat |
| `C` | Craft weapon or armor |
| `G` | Recruit a villager near the plaza |
| `I` | Open backpack / inventory |
| `B` | Backpack context action |
| `N` | Advance time by 3 hours |
| `F5` | Save game |
| `F9` | Load game |
| `F3` | Toggle debug overlay |
| `H` | Toggle help panel |
| `Esc` | Pause / menu |

## Course Requirement Check

- Simple game-like software: **yes** (voxel survival + battle).
- Platform, language, environment free: **yes** (Windows, C++20, OpenGL).
- Team size: **single member** (maximum allowed is 3).
- Modern OpenGL: **yes** (3.3 Core Profile, forward compatible, GLAD).

See `docs/SoftwareSpecification.md` for the full specification document.
