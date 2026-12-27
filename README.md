# Blood 3D Atlas

A native Windows 3D interactive dungeon atlas written in [Blood](https://github.com/anomalyco/blood) (`v0.0.24`) with a zero-dependency Win32 + OpenGL renderer and a pure-Blood Wavefront `.obj`/`.mtl` loader.

## Features

- **Pure-Blood OBJ/MTL loader** (`obj_loader.blood`): parses KayKit `.obj` meshes and `.mtl` materials, triangulates quads/n-gons, computes normals when missing, and packs interleaved 9-float vertices (`px, py, pz, nx, ny, nz, r, g, b`).
- **Two-floor 3D Dungeon Atlas** (`scene.blood`):
  - **Floor 1**: Great hall with central grate, arched perimeter walls, decorated pillars, grand staircase, chests, banquet table, barrels, wall torches, and banners.
  - **Floor 2**: L-shaped upper gallery with balcony railings, open arched windows, upper sanctum altar with triple candles, and gold vault chest.
  - **Glowing 3D Markers**: Boss encounter, treasure chests, entrance waypoint, and sanctum altar beacons.
- **Interactive 3D Camera** (`math3d.blood`): orbit, pan, zoom, and WASD/QE fly navigation.
- **Native Win32 + OpenGL Renderer** (`native/win_gl.c`, `win_gl.blood`, `main.blood`): links only `user32`, `gdi32`, and `opengl32` with no external DLLs.

## Controls

| Input | Action |
|---|---|
| Left-mouse drag | Orbit camera (yaw / pitch) |
| Right-mouse drag | Pan camera target |
| Mouse wheel | Zoom in / out |
| `W` / `A` / `S` / `D` | Fly forward / left / back / right |
| `Q` / `E` | Fly down / up |
| `Shift` | Boost fly speed |
| `0` / `1` / `2` | Show All floors / Floor 1 only / Floor 2 only |
| `M` | Toggle 3D atlas markers |
| `R` | Reset camera to default dungeon overview |
| `Esc` | Quit |

## Build & Run (Windows)

Ensure Blood (`v0.0.24`) and Clang/LLVM are on `PATH`:

```powershell
$env:PATH = "$env:LOCALAPPDATA\Programs\Blood\bin;C:\Program Files\LLVM\bin;$env:PATH"

# Run unit tests
blood test

# Check & lint
blood check
blood lint

# Build native Windows executable
blood build blood_3d_atlas.main -o blood-3d-atlas.exe

# Run interactively
.\blood-3d-atlas.exe

# Automated screenshot mode
.\blood-3d-atlas.exe --frames 8 --screenshot dungeon_all.bmp
.\blood-3d-atlas.exe --frames 4 --floor 1 --screenshot dungeon_floor1.bmp
```

## Assets & Attribution

3D dungeon meshes are from **KayKit: Dungeon Remastered Pack 1.0** by [Kay Lousberg](https://kaylousberg.itch.io/kaykit-dungeon-remastered), licensed under **CC0 1.0 Universal (Public Domain)**.
