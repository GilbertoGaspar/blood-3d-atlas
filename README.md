# Blood 3D Atlas

A native Windows 3D interactive dungeon & model atlas written in [Blood](https://github.com/anomalyco/blood) (`v0.0.24`) with a zero-dependency Win32 + OpenGL renderer and a pure-Blood Wavefront `.obj`/`.mtl` + `atlas.json` loader.

## Features

- **Interactive 3D Viewer UI**:
  - **Top Toolbar**: Scene name badge plus clickable `[ Open File ]`, `[ Open Folder ]`, `[ Default ]`, `[ Reset ]`, and `[ Options ]` buttons.
  - **Collapsible Options Side Panel**: Scene actions, Floor filter (`All` / `1` / `2`), Display toggles (`3D Markers`, `Floor Grid`, `Wireframe`, `Auto-Rotate`, `Controls Bar`), Camera Presets (`Isometric`, `Top-Down`, `Front`, `Reset`), and live stats (triangles, markers, FPS).
  - **Open File / Open Folder / Drag & Drop**: Open any `.obj` file, multi-piece `atlas.json`, or folder of `.obj` files via native Windows dialogs, drag-and-drop onto the window, or `--open <path>`.
- **Pure-Blood OBJ/MTL & Atlas Loader** (`obj_loader.blood`, `scene.blood`): parses Wavefront `.obj` meshes and `.mtl` materials, triangulates quads/n-gons, computes normals when missing, auto-fits camera bounds to any model scale, and packs interleaved 9-float vertices (`px, py, pz, nx, ny, nz, r, g, b`).
- **Built-in Two-Floor KayKit Dungeon**:
  - **Floor 1**: Great hall with central grate, arched perimeter walls, decorated pillars, grand staircase, chests, banquet table, barrels, wall torches, and banners.
  - **Floor 2**: L-shaped upper gallery with balcony railings, open arched windows, upper sanctum altar with triple candles, and gold vault chest.
  - **Glowing 3D Markers**: Boss encounter, treasure chests, entrance waypoint, and sanctum altar beacons.
- **Native Win32 + OpenGL Renderer** (`native/win_gl.c`, `win_gl.blood`, `main.blood`): links only Windows system libraries (`user32`, `gdi32`, `opengl32`, `comdlg32`, `shell32`, `ole32`) with zero external DLLs.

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
| `H` | Toggle UI / HUD |
| `R` | Reset camera |
| `Esc` | Quit |

## `atlas.json` Format

Place an `atlas.json` file alongside your `.obj` assets (or open it directly):

```json
{
  "name": "My Dungeon",
  "pieces": [
    { "file": "floor_tile_large.obj", "x": 0, "y": 0, "z": 0, "rot_y": 0, "scale": 1, "floor": 1, "r": 0.6, "g": 0.58, "b": 0.55 },
    { "file": "chest_gold.obj", "x": 2, "y": 0.05, "z": -1, "rot_y": 45, "scale": 1.1, "floor": 1, "r": 0.95, "g": 0.78, "b": 0.25 }
  ],
  "markers": [
    { "x": 2, "y": 1.8, "z": -1, "size": 0.5, "r": 1.0, "g": 0.85, "b": 0.2, "floor": 1 }
  ]
}
```

Opening a folder without `atlas.json` automatically loads up to 64 `.obj` files in that folder into a clean non-overlapping grid.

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

# Open a custom .obj, atlas.json, or folder
.\blood-3d-atlas.exe --open path\to\model.obj
.\blood-3d-atlas.exe --open path\to\atlas.json --top-down --wireframe

# Automated screenshot mode
.\blood-3d-atlas.exe --frames 8 --screenshot dungeon_all.bmp
.\blood-3d-atlas.exe --frames 4 --floor 1 --screenshot dungeon_floor1.bmp
```

## Assets & Attribution

3D dungeon meshes are from **KayKit: Dungeon Remastered Pack 1.0** by [Kay Lousberg](https://kaylousberg.itch.io/kaykit-dungeon-remastered), licensed under **CC0 1.0 Universal (Public Domain)**.
