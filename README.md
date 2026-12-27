# Blood 3D Atlas

**462 KB native .exe** · **Zero external DLLs** · **~330 ms cold start** · **861 FPS uncapped** · **49 ms blood check**

<p align="center"><img src="docs/preview.gif" alt="Blood 3D Atlas — animated turntable preview" width="800"></p>

A native Windows 3D interactive dungeon & model atlas written in [Blood](https://github.com/anomalyco/blood) (`v0.0.24`) with a zero-dependency Win32 + OpenGL renderer and a pure-Blood Wavefront `.obj`/`.mtl` + `atlas.json` loader.

## Features

- **Interactive 3D Viewer UI**:
  - **Top Toolbar**: Scene name badge plus clickable `[ Open File ]`, `[ Open Folder ]`, `[ Default ]`, `[ Reset ]`, and `[ Options ]` buttons with smooth antialiased GPU-textured typography (`Bahnschrift` + `Cascadia Mono`).
  - **Collapsible Options Side Panel**: Scene actions, Floor filter (`All` / `1` / `2`), Display toggles (`3D Markers`, `Floor Grid`, `Wireframe`, `Auto-Rotate`, `Controls Bar`, `VSync`), Camera Presets (`Isometric`, `Top-Down`, `Front`, `Reset`), and live stats (triangles, markers, FPS).
  - **Open File / Open Folder / Drag & Drop**: Open any `.obj` file, multi-piece `atlas.json`, or folder of `.obj` files via native Windows dialogs, drag-and-drop onto the window, or `--open <path>`.
- **Pure-Blood OBJ/MTL & Atlas Loader** (`obj_loader.blood`, `scene.blood`): parses Wavefront `.obj` meshes and `.mtl` materials (including multi-`mtllib`, negative indices, inline `#` comments, tab delimiters, UTF-8 BOM, and Windows paths), triangulates quads/n-gons, computes normals when missing, auto-fits camera bounds across 500,000x model scales, and packs interleaved 9-float vertices (`px, py, pz, nx, ny, nz, r, g, b`).
- **Built-in Two-Floor KayKit Dungeon**:
  - **Floor 1**: Great hall with central grate, arched perimeter walls, decorated pillars, grand staircase, chests, banquet table, barrels, wall torches, and banners.
  - **Floor 2**: L-shaped upper gallery with balcony railings, open arched windows, upper sanctum altar with triple candles, and gold vault chest.
  - **Glowing 3D Markers**: Boss encounter, treasure chests, entrance waypoint, and sanctum altar beacons.
- **Native Win32 + OpenGL Renderer** (`native/win_platform.c`, `gl_font.c`, `gl_scene.c`, `ui_panel.c`, `win_gl.blood`, `main.blood`, `cli.blood`): links only Windows system libraries (`user32`, `gdi32`, `opengl32`, `comdlg32`, `shell32`, `ole32`) with zero external DLLs.

## Performance

Measured on **AMD Ryzen 9 5900X · NVIDIA RTX 3080 Ti · Windows · `blood build --release`** (3-run averages):

| Metric | Measured Result |
|---|---|
| Standalone `.exe` size (zero external DLLs) | **462 KB (0.45 MB)** |
| Cold launch → parse 37,870 tris → OpenGL init → Frame 1 | **332 ms** avg (`291 ms` warm) |
| 64-file folder auto-scan → parse → Frame 1 | **415 ms** avg (`295 ms` warm) |
| 3D frame render time — Uncapped (`--unlimited-fps`, 1280×720, 37,870 tris + HUD) | **1.16 ms/frame → 860.6 FPS** |
| 3D frame render time — VSync ON (1280×720, 37,870 tris + HUD) | **4.18 ms/frame → 239.2 FPS** *(240 Hz VSync)* |
| Peak RAM (`PeakWorkingSet64`, incl. NVIDIA OpenGL driver) | **87.1 MB** |
| Incremental `blood check` | **48.9 ms** |
| Release `blood build --release` | **507 ms** |

### Why it's this small & fast

- **AOT native LLVM binary:** compiles straight to x86-64 machine code with no GC, VM, Electron, or bundled browser runtime.
- **Zero-dependency Win32 + OpenGL:** links only built-in Windows system libraries (`user32`, `gdi32`, `opengl32`, `comdlg32`, `shell32`, `ole32`).
- **Pure-Blood `.obj`/`.mtl` parser:** caches each mesh once and packs interleaved 9-float vertex buffers directly for zero-copy per-frame drawing.
- **Single-call OpenGL vertex arrays:** renders each floor in one `glDrawArrays(GL_TRIANGLES, ...)` call with antialiased GPU font atlases for the UI.
- **Store-backed incremental Blood compiler:** `blood check` re-verifies edits in ~49 ms.

### Benchmark it yourself

```powershell
$env:PATH = "$env:LOCALAPPDATA\Programs\Blood\bin;C:\Program Files\LLVM\bin;$env:PATH"

# Build release binary and check size
Measure-Command { blood build --release blood_3d_atlas.main -o blood-3d-atlas.exe }
(Get-Item .\blood-3d-atlas.exe).Length

# Cold start + 37,870-tri KayKit Dungeon load + Frame 1
(Measure-Command { .\blood-3d-atlas.exe --frames 1 }).TotalMilliseconds

# Uncapped per-frame render time: (t1000 - t100) / 900
$t100  = (Measure-Command { .\blood-3d-atlas.exe --unlimited-fps --frames 100 }).TotalMilliseconds
$t1000 = (Measure-Command { .\blood-3d-atlas.exe --unlimited-fps --frames 1000 }).TotalMilliseconds
"ms/frame = {0:F2}, FPS = {1:F1}" -f (($t1000 - $t100) / 900), (900000 / ($t1000 - $t100))
```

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
blood build --release blood_3d_atlas.main -o blood-3d-atlas.exe

# Run interactively (VSync ON by default, or uncapped FPS / turntable auto-rotate)
.\blood-3d-atlas.exe
.\blood-3d-atlas.exe --unlimited-fps
.\blood-3d-atlas.exe --autorotate --unlimited-fps

# Open a custom .obj, atlas.json, or folder
.\blood-3d-atlas.exe --open path\to\model.obj
.\blood-3d-atlas.exe --open path\to\atlas.json --top-down --wireframe

# Automated screenshot & turntable capture modes
.\blood-3d-atlas.exe --frames 8 --screenshot dungeon_all.bmp
.\blood-3d-atlas.exe --frames 4 --floor 1 --screenshot dungeon_floor1.bmp
.\blood-3d-atlas.exe --autorotate --width 800 --height 450 --frames 40 --capture-dir frames
```

## Assets & Attribution

3D dungeon meshes are from **KayKit: Dungeon Remastered Pack 1.0** by [Kay Lousberg](https://kaylousberg.itch.io/kaykit-dungeon-remastered), licensed under **CC0 1.0 Universal (Public Domain)**.
