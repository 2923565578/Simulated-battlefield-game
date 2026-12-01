# Software Specification — Voxel Life

**Course:** Software Engineering (DTR5N0)
**Author:** Haojie Xu
**Type:** Semester project
**Status:** Draft specification

## 1. Introduction

### 1.1 Purpose

This document specifies the requirements, scope, architecture, and design of
**Voxel Life**, a voxel survival and battlefield game built with modern OpenGL.
It serves as the software specification for the semester project and describes what
the system does, how it is structured, and how it is built and tested.

### 1.2 Product perspective

Voxel Life is a standalone desktop application. It renders a block-based 3D world,
runs a real-time game loop, and simulates AI entities such as villagers, animals,
and soldiers. It does not depend on a server or network connection; all state is
kept in memory and saved to a local binary file.

### 1.3 Definitions

| Term | Meaning |
| --- | --- |
| Voxel | A cube block in the 3D world. |
| Chunk | A fixed-size group of blocks used for world storage and meshing. |
| Entity | A simulated actor: villager, animal, or soldier. |
| Survival | The player's health, hunger, stamina, and carried resources. |
| War mode | A two-team battle in which the player joins the blue squad. |
| Core Profile | The modern OpenGL profile without legacy fixed-function support. |

## 2. Overall Description

### 2.1 Product functions

The system provides the following main functions:

1. **World generation** — terrain, water, trees, and a generated village are
   created from a seed.
2. **Player control** — first-person movement, jumping, flying, sprinting, and
   looking around.
3. **Block interaction** — break blocks to gather resources and place selected blocks.
4. **Survival** — track health, hunger, and stamina; eat; craft weapons and armor.
5. **Entity simulation** — villagers work, animals wander and fight, soldiers fight
   in teams, and projectiles (arrows) move and collide.
6. **Battle mode** — start a war arena, choose melee or ranged weapons, fight the
   red team, track kills and respawns, and declare a winner.
7. **Time and weather look** — a day/night cycle drives sun direction, sky color,
   and ambient lighting.
8. **Save and load** — persist the world seed, block edits, player, survival state,
   settlement, time, and entities to a binary file.
9. **Diagnostic modes** — headless simulation, screenshot capture, and save test
   for automated checks without playing the full game.

### 2.2 User characteristics

The target user is a single local player familiar with first-person controls
(WASD, mouse, mouse buttons). No special technical knowledge is required to run
the game; the help panel lists the available keys.

### 2.3 General constraints

- Runs on Windows x64.
- Requires an OpenGL 3.3 Core Profile capable graphics driver.
- Built with C++20 and the Visual Studio toolset.
- All assets (shaders, generated textures) are local; no network access is needed.

### 2.4 Assumptions

- The GPU supports OpenGL 3.3 and GLSL versions used by the shaders.
- The `assets/shaders` folder is copied next to the executable after build.
- Save files are written and read by the same build of the game.

## 3. Requirements

### 3.1 Functional requirements

| ID | Requirement |
| --- | --- |
| FR-1 | The player can move forward/back/strafe, look with the mouse, jump, and fly. |
| FR-2 | The player can break the block under the crosshair and place a selected block. |
| FR-3 | The player has health, hunger, and stamina that change over time and by actions. |
| FR-4 | The player can gather wood, stone, meat, and hide and craft weapon tiers and armor. |
| FR-5 | Villagers perform jobs, gather for the settlement, and can be recruited. |
| FR-6 | Animals wander, can become hostile, and can be hunted for food and hide. |
| FR-7 | War mode spawns two squads of soldiers; the player joins the blue team. |
| FR-8 | Soldiers use melee or ranged attacks; arrows fly and can hit entities. |
| FR-9 | The game shows a HUD with health, hunger, stamina, hotbar, ammo, toasts, and damage numbers. |
| FR-10 | The game can save the current state and restore it on load. |
| FR-11 | A headless simulation can run for a fixed number of seconds without a window. |
| FR-12 | A screenshot mode can render one frame and write it to a PNG file. |

### 3.2 Non-functional requirements

| ID | Requirement |
| --- | --- |
| NFR-1 | Use modern OpenGL (Core Profile 3.3, forward compatible), no legacy fixed-function pipeline. |
| NFR-2 | Keep the frame loop separated from input, update, and render phases. |
| NFR-3 | Compile as x64 with C++20 and clean warning level 3 output. |
| NFR-4 | Entity and world data are kept in plain C++ structures suitable for serialization. |
| NFR-5 | The project must build from the included Visual Studio project or `build.bat`. |

### 3.3 Limits and future work

- There is no multiplayer or networked play.
- No audio is included in this version.
- Textures are generated procedurally; no external art pipeline is required.
- Possible future work: more biomes, audio, inventory persistence beyond the save
  file, and mobile or other platform ports.

## 4. System Architecture

### 4.1 Layers

```
┌─────────────────────────────────────────────┐
│ Game loop (Game) — input, update, render    │
├─────────────────────────────────────────────┤
│ player / render / sim / world domain modules │
├─────────────────────────────────────────────┤
│ engine — Window, Shader, TextureAtlas, paths │
├─────────────────────────────────────────────┤
│ external — GLAD, GLFW, GLM, stb headers     │
└─────────────────────────────────────────────┘
```

### 4.2 Module responsibilities

| Module | Responsibility |
| --- | --- |
| `engine` | Window creation, GLFW input, shader loading, texture atlas, asset path resolution. |
| `player` | Player transform, movement physics, collision, eye vector, world raycast. |
| `world` | Block definitions, chunk storage, terrain generation, village layout, meshing. |
| `sim` | Entity types and AI, survival stats, settlement resources, game time, save/load. |
| `render` | World renderer, entity renderer, frustum culling, HUD text and drawing. |
| `game` | Top-level game class: mode selection, input routing, combat, war mode, HUD composition. |
| `main` | Program entry, argument parsing, normal play and diagnostic modes. |

### 4.3 Key data structures

- **`World`** — chunks, seed, block edit list, block query and modification.
- **`EntitySystem`** — vector of `Entity`, arrows, battle state, recruitment.
- **`Survival`** — player stats, resources, weapon and armor tier, crafting.
- **`Settlement`** — shared village wood, food, population, capacity.
- **`GameTime`** — day, hour, sun direction and colors, daylight factor.
- **`Player`** — position, velocity, yaw, pitch, fly flag, collision helpers.

## 5. Design Notes

### 5.1 Rendering

- OpenGL 3.3 Core Profile is requested in `Window.cpp`, with forward compatibility
  enabled and multisampling set to 4 samples.
- Block and entity textures are produced by the procedural texture atlas, not loaded
  from image files at runtime.
- Frustum culling reduces the number of entity draw calls.
- Separate shader programs handle blocks, entities, sky, water, UI, and lines.

### 5.2 Simulation

- Entities update by kind: villager, animal, soldier.
- Movement steers toward a target and checks walkable terrain.
- Damage, knockback, respawn timers, and team counts are tracked per battle.
- The survival model uses discrete resource counts and tier-based damage and reach.

### 5.3 Persistence

The save file stores: world seed and block edits, village layout, settlement state,
survival state, player pose, game time, and entity list with their work and home
data. On load, the world is regenerated from the seed and the block edits are
reapplied, which keeps the save file small.

## 6. Build and Test

### 6.1 Build

- Visual Studio: open `VoxelLife.slnx`, select Release/x64, build.
- Command line: run `build.bat Release`.
- Output: `bin/Release/VoxelLife.exe` with `assets/` copied beside it.

### 6.2 Test approach

| Check | Method |
| --- | --- |
| Compilation | Build Debug and Release x64 in Visual Studio. |
| Save round-trip | Run `--savetest`. |
| Simulation stability | Run `--simulate <seconds>` headless. |
| Visual check | Play the game; verify world, HUD, combat, village, and battle. |
| Capture proof | Run `--screenshot` to produce reference images. |

## 7. Course Compliance

| Course requirement | Status |
| --- | --- |
| Make a simple game-like software | Done — voxel survival + battle game. |
| Platform / language / environment free | Done — Windows, C++20, OpenGL. |
| Group up to 3 members | Done — single member. |
| Use modern OpenGL | Done — OpenGL 3.3 Core Profile via GLAD. |
| Specification document | Provided in this file. |
