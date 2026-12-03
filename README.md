# Drawing App

A lightweight GPU-driven drawing application, built as a school project.

## Features

- Docked ImGui editor with multi-document management
- GPU layer compositing with double-buffered layers
- Brush and pan tools
- Layer panel: add, remove, reorder, and show/hide layers
- Native file dialogs for loading, saving, and exporting
- Project save/load to `.dproj` (a zip containing `project.json` plus one PNG per layer)
- Export the flattened canvas to PNG

## Getting Started

### Prerequisites

- CMake 3.31+ (the vendored `glaze` requires it)
- C++20 compiler (the infrastructure target is built as C++23 because `glaze` requires it)
- GTK3 development headers for the native file dialogs on Linux (e.g. `libgtk-3-dev`)
- Dependencies live in `external/` as git submodules or vendored copies

### Building

```bash
git submodule update --init --recursive
cmake -B build -S . -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
```

### Building with Visual Studio (Windows)

A Visual Studio 2022 solution is included. It drives the same CMake build, so
Windows uses the native Windows SDK / OpenGL / file-dialog backends.

1. Install Visual Studio 2022 with the **Desktop development with C++** workload
   (this includes MSVC, the Windows SDK, and CMake).
2. Initialise the submodules: `git submodule update --init --recursive`.
3. Open `drawing-app.sln`.
4. Select `Debug|x64` or `Release|x64`, then build with **Ctrl+Shift+B** or run
   with **F5**.

The project invokes `scripts/build-vs.ps1`, which configures CMake in
`build-vs/` and builds:

```text
build-vs/bin/<Configuration>/drawing_app.exe
```

The included project lists the application and benchmark sources, shaders,
assets and build scripts in Solution Explorer so they can be browsed and
edited directly. Shaders and assets are copied next to the executable by
CMake, and the debugger uses that directory as its working directory so the
app can find them. Pressing **F5** builds (if needed) and launches
`drawing_app.exe` under the debugger.

You can also run the script directly:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/build-vs.ps1 -Configuration Debug
```

### Running

```bash
./build/bin/drawing_app
```

On Windows, run `build-vs\bin\Debug\drawing_app.exe` (or press F5 in Visual
Studio).

## Benchmark

`drawing_app_benchmark` is a separate executable that measures the GPU path
without the editor UI. It creates a hidden OpenGL window, builds synthetic
documents at 1080p and 4K, and writes one row per test to CSV.

```bash
./build/bin/drawing_app_benchmark \
    --frames 300 \
    --warmup 10 \
    --export-frames 30 \
    --output benchmark_results.csv
```

On Windows, the executable is
`build-vs\bin\<Configuration>\drawing_app_benchmark.exe`.

The suite covers brush dispatch, layer compositing at 1/5/10 layers and
1080p/4K, readback + PNG export, and a full canvas frame with swap. Use
`--skip-brush`, `--skip-composite`, `--skip-export` or `--skip-frame` for a
shorter run. The CSV contains average, p95, min and max for GPU and CPU time,
plus the renderer and OpenGL version.

GPU tests use `GL_TIMESTAMP` queries. On some Mesa drivers compute work is
under-reported unless it is finished before the closing query, so the tool
calls `glFinish()` before ending the timer. This makes the numbers accurate at
the cost of one synchronization per sample.

## Dependencies

| Dependency | Purpose |
| ---------- | ------- |
| SDL3 / OpenGL | Windowing and rendering |
| ImGui | User interface |
| glm | Math |
| glad | OpenGL loader |
| stb | PNG decoding (`stb_image`) and encoding (`stb_image_write`) |
| glaze | JSON metadata for project files |
| miniz | Zip archive reader/writer for `.dproj` |
| nativefiledialog-extended | Native open/save file dialogs |
| uuid_v4 | UUID generation |
| GTK3 (system) | Linux backend for nativefiledialog-extended |

Third-party copyright and license notices are in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Architecture

The project follows Clean Architecture, using ports and adapters between layers:

| Layer | Responsibility |
| ----- | -------------- |
| Domain | Content model (`Document`, `Canvas`, `CanvasLayer`, `CanvasFactory`) |
| Application | `DocumentService` and port interfaces (`DocumentSerializer`) |
| Presentation | ImGui UI |
| Infrastructure | GPU and IO implementations |

Dependencies point inward: infrastructure implements the application's interfaces.
