# Voxel Life — Simulated Battlefield Game

[English](README.md) | [中文](README.zh-CN.md)

A small first-person voxel battlefield game built with **modern OpenGL**
(Core Profile, OpenGL 3.3). Two teams of AI soldiers fight in a procedural
block world; the player joins the blue squad and picks weapons from a sword,
a bow, and three guns.

This is a university course project (Neptun code **DTR5N0**, tutor: **P. Mileff**),
developed by a single member.

## Overview

- **5 vs 5 battle**: each team has 4 melee soldiers and 1 archer; the player
  fights on the blue team.
- **Win condition**: first team to **15 kills** wins, or the team with more
  kills wins when the **5-minute** timer runs out (otherwise a draw).
- **Respawn**: AI soldiers return after 6 seconds; the player respawns after
  4 seconds.
- The arena is a flattened field with stone walls, cover blocks, and two
  marked spawn platforms.

## Features

- Procedural voxel world divided into chunks, with a day/night cycle, sky,
  fog, and frustum culling.
- AI soldiers that advance toward enemies, keep archers at range, and
  attack on a cooldown.
- First-person weapons with recoil, weapon sway, reload, ammo, ejected shell
  casings, floating damage numbers, and a hit marker.
- Battle HUD: scoreboard, health bar, ammo, crosshair, death/respawn overlay,
  victory/defeat screen, and a debug overlay.

## Weapons

| Weapon | Type | Notes |
| --- | --- | --- |
| Sword | Melee | Short-range slash |
| Bow | Ranged | Hold left mouse to draw, release to fire |
| Pistol | Gun | 12-round magazine |
| AK-47 | Gun | 30-round magazine, rapid fire |
| Sniper | Gun | 5-round magazine, high damage, right mouse to scope |

## Technology

| Item | Choice |
| --- | --- |
| Language | C++20 |
| Graphics | Modern OpenGL 3.3 Core Profile, GLAD loader |
| Window / input | GLFW 3 |
| Math | GLM |
| Image | stb_image (header only) |
| Build | Visual Studio / MSBuild, x64 |

## Project Structure

```
VoxelLife.slnx / VoxelLife.vcxproj   Visual Studio solution and project
build.bat                           Command-line build script
assets/
  shaders/                          GLSL vertex / fragment shaders
src/
  main.cpp                          Entry point
  engine/                           Window, shader, texture atlas, asset paths
  game/                             Game loop, input, war mode, HUD
  player/                           Player movement, camera, raycast
  render/                           Renderer, entity renderer, frustum culling, HUD
  sim/                              Entities, survival state, game time
  world/                            Blocks, chunks, world generation, mesher
external/                           GLAD, GLFW, GLM, stb headers and GLFW library
```

## Build and Run

### Option A — Visual Studio

1. Open `VoxelLife.slnx` (or `VoxelLife.vcxproj`).
2. Select configuration **Release / x64**.
3. Press **Ctrl+F5** to run.

### Option B — Command line

```
build.bat Release
```

Then run:

```
bin\Release\VoxelLife.exe
```

The `assets/` folder must be placed next to the executable at runtime.

## Controls

| Key / Mouse | Action |
| --- | --- |
| `W A S D` | Move |
| Mouse | Look around |
| `Space` | Jump (fly up when flying) |
| `Left Shift` | Fly down (when flying) |
| `Left Ctrl` | Sprint |
| `F` | Toggle fly mode |
| `Q` | Cycle weapon |
| Left mouse button | Attack / fire / draw bow |
| Right mouse button | Scope (sniper only) |
| `R` | Reload weapon / rematch after battle |
| `F3` | Toggle debug overlay |
| `H` | Toggle help panel |
| `Esc` | Pause / release mouse |
