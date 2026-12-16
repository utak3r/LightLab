![C++20](https://img.shields.io/badge/C++-20-blue)
![CMake 3.21+](https://img.shields.io/badge/CMake-3.24+-064F8C)
![Qt612](https://img.shields.io/badge/Qt-6.12-064F8C)
[![License](https://img.shields.io/badge/License-Apache_2.0-yellow.svg)](LICENSE)

# LightLab

**Interactive comparison of Rasterization, Whitted Ray Tracing, and Path Tracing on the same 3D scene.**

LightLab is a C++20 / Qt 6 / OpenGL 4.5 desktop application designed to demonstrate physically based lighting and the visual and architectural differences between three real-time rendering paradigms side by side, driven by a single shared GPU scene representation (SSBOs).

![Rasterization vs Path Tracing](screenshots/raster_vs_pathtracing.jpg)

---

## Rendering Modes

1. **Rasterization (OpenGL Forward Rendering)** — Classic real-time forward pipeline with a `1024×1024` shadow map (3×3 PCF), Blinn-Phong / simplified PBR shading, constant ambient light, alpha-blended glass approximation, and specular-only metal.
2. **Whitted Ray Tracing (GPU, deterministic)** — Single-ray-per-pixel analytical ray tracer with an iterative reflection/refraction stack, razor-sharp hard shadows from a point light, ideal mirror reflections, and Fresnel glass refraction without indirect lighting.
3. **Path Tracing (GPU, Monte Carlo + progressive accumulation)** — Unbiased progressive path tracer using ping-pong `RGBA32F` accumulation buffers, PCG RNG, sub-pixel jitter antialiasing, next-event estimation (NEE) for soft area-light shadows, global illumination with color bleeding, emissive geometry lighting, Russian roulette termination, and optional thin-lens depth of field.

---

## Features

- **Interactive Split-Screen (A | B):** Compare any pair of renderers from the same camera with a mouse-draggable vertical divider.
- **Single Source of Truth:** Analytical primitives (spheres and boxes) and materials are defined once on the CPU and uploaded via `std430` SSBOs for both rasterization and ray/path tracing.
- **Imperfect Materials:** Toggleable procedural surface imperfections using analytical 3D noise/fBM gradients — recessed travertine/basalt floor grout with beveled tile normals, brushed aged brass, subtly wavy wall mirrors, plaster micro-grain with matte Fresnel sheen, and Beer-Lambert volume absorption in glass.
- **Post-Processing & Camera Optics:**
  - 5-level HDR Jimenez downsample/upsample **Bloom** with Karis-averaged bright-pass extraction and subtle lens vignetting.
  - **Thin-Lens Depth of Field (DOF)** in Path Tracing focused between the central spheres.
  - **ACES Filmic** vs. **Linear** tone mapping.
- **Live Shader Hot-Reload (`F5`):** Edit GLSL shaders on disk and reload them at runtime without restarting or recompiling C++.
- **Zero Third-Party Dependencies:** Uses only Qt 6 (`Core`, `Gui`, `Widgets`, `OpenGL`, `OpenGLWidgets`) and the C++20 standard library (no GLAD/GLEW, GLM, or Assimp).

---

## Screenshots

### Split-Screen Comparisons

| Rasterization vs. Path Tracing | Whitted RT vs. Path Tracing |
| :---: | :---: |
| ![Rasterization vs Path Tracing](screenshots/raster_vs_pathtracing.jpg) | ![Whitted RT vs Path Tracing](screenshots/whitted_vs_pathtracing.jpg) |

### Individual Renderers

| Rasterization | Whitted Ray Tracing | Path Tracing |
| :---: | :---: | :---: |
| ![Rasterization](screenshots/raster.jpg) | ![Whitted RT](screenshots/whitted.jpg) | ![Path Tracing](screenshots/pathtracing.jpg) |

### Materials, Tone Mapping & Full Effects

| Imperfect Materials | ACES Filmic Tone Mapping | Linear Tone Mapping |
| :---: | :---: | :---: |
| ![Imperfect Materials](screenshots/pathtracing_materials.jpg) | ![ACES Filmic](screenshots/pathtracing_ACES.jpg) | ![Linear](screenshots/pathtracing_linear.jpg) |

![Path Tracing Full](screenshots/pathtracing_full.jpg)

---

## Demo Scene: "Light Gallery"

An enclosed $6 \times 4 \times 6$ room built to highlight lighting phenomena across renderers:

- **Terracotta left wall & cyan right wall** — produce visible diffuse color bleeding onto the matte white sculpture and neutral back wall in Path Tracing.
- **Framed wall mirrors** — demonstrate multi-bounce reflections in Whitted RT and Path Tracing.
- **Scalable ceiling area light** — behaves as a point light in Rasterization/Whitted RT and a true emitting area surface in Path Tracing.
- **Vertical neon pillar** — emissive geometry that illuminates nearby surfaces in Path Tracing without a dedicated analytical light.
- **Glass sphere (`IOR` adjustable) on pedestal & metallic sphere (`roughness` adjustable)** — contrast alpha-blended approximations against physical Fresnel reflection, refraction, Beer-Lambert absorption, and glossy environment reflections.

---

## Controls

### Viewport

| Input | Action |
| :--- | :--- |
| **Drag divider (LMB)** | Move Split-Screen A \| B curtain |
| **LMB drag** | Orbit camera (yaw / pitch) |
| **RMB / MMB drag** | Pan camera |
| **Mouse wheel** | Zoom |
| **`W` `A` `S` `D` `Q` `E`** | Free camera movement |
| **`F5`** | Hot-reload all GLSL shaders |

### Side Panel

- **Comparison Mode:** Toggle Split-Screen and select Left (A) / Right (B) renderer.
- **Rendering Parameters:** `Max Bounces` (1–8), `Area Light Size`, `Floor Roughness`, `Metal Sphere Roughness`, `Wall Roughness`, `Glass IOR`, `Imperfect materials`, `Bloom` + intensity, `DOF` + intensity, and `Tone Mapping` (`ACES Filmic` / `Linear`).
- **Actions & Telemetry:** Pause/Resume Accumulation, Reset Accumulation, Reset Camera, Reload Shaders, plus live FPS / frame time, Path Tracer SPP counter, and framebuffer resolution.

---

## Building

### Requirements

- **C++20** compiler (MSVC 2022, GCC, or Clang)
- **CMake** 3.21+
- **Qt 6** (`Core`, `Gui`, `Widgets`, `OpenGL`, `OpenGLWidgets`)
- **OpenGL 4.5 Core Profile** capable GPU/driver

### Configure & Build

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH="/path/to/Qt/6.x/compiler_64"
cmake --build build --config Release
```

The build automatically copies `shaders/` next to the compiled executable.

### Standalone Deployment (Windows)

A `deploy` target is provided to bundle `LightLab.exe`, `shaders/`, and Qt runtime libraries via `windeployqt`:

```bash
cmake --build build --target deploy --config Release
```

By default this outputs to `build/deploy` (customizable via `-DPROJECT_DEPLOY_DIR=...`).

---

## Project Structure

```text
LightLab/
├── CMakeLists.txt
├── LICENSE
├── README.md
├── SPEC.md
├── screenshots/
├── src/
│   ├── main.cpp
│   ├── app/
│   │   ├── MainWindow.h / .cpp        # Main window, side panel, UI wiring
│   │   └── RenderParams.h             # Shared UI-to-Renderer parameters & telemetry
│   ├── scene/
│   │   ├── Camera.h / .cpp            # Orbit/pan/zoom/WASD camera & ray generation
│   │   ├── SceneData.h                # 16-byte aligned std430 GPU structs
│   │   └── DemoScene.h / .cpp         # "Light Gallery" scene & unit mesh generators
│   └── renderer/
│       ├── GLViewport.h / .cpp        # QOpenGLWidget, input handling, render loop
│       ├── ShaderManager.h / .cpp     # #include preprocessing & F5 hot-reload
│       ├── RasterPass.h / .cpp        # Shadow map + forward rasterization pass
│       ├── RayTracePass.h / .cpp      # Whitted RT & ping-pong Path Tracing passes
│       └── CompositePass.h / .cpp     # HDR bloom, A|B split-screen & tone mapping
└── shaders/
    ├── common/
    │   ├── scene_structs.glsl         # Shared std430 SSBO structs
    │   ├── intersections.glsl         # Ray-sphere/box intersections, PCG RNG, Fresnel
    │   └── materials.glsl             # Procedural imperfect materials & Beer-Lambert glass
    ├── shadow.vert / shadow.frag
    ├── raster.vert / raster.frag
    ├── fullscreen.vert
    ├── whitted.frag
    ├── pathtrace.frag
    ├── bloom_downsample.frag
    ├── bloom_upsample.frag
    └── composite.frag
```

---

## License

Copyright 2026 Piotr 'utak3r' Borys <piotr.borys@gmail.com>

Licensed under the **Apache License, Version 2.0**. See [LICENSE](LICENSE) for the full license text.
