# Tension

Tension is a small 3D game engine with an editor, for Windows and Linux (macOS through MoltenVK).
Build a scene in the editor, give objects behavior with Lua scripts, press Play, and export a
standalone game.

- **Renderer** — Vulkan through NVRHI. Physically based materials, glTF models, a procedural sky or
  HDRI image-based lighting, cascaded soft shadows, ambient occlusion, bloom, ACES or AgX tonemapping,
  FXAA, point and spot lights.
- **Editor** — docked hierarchy, inspector, viewport with move/rotate/scale gizmos, scene settings,
  content browser, console, and script editor. Undo for every edit. Play, pause, and step in place.
- **Gameplay** — entities and components, rigid-body physics (ReactPhysics3D) with box, sphere, and
  capsule colliders and triggers, Lua scripting with input, sound, on-screen text, and prefabs.
- **Export** — one click produces a folder with the game executable and its data.
- **Automation** — every editor action is also a text command, so scripts and AI agents can build
  scenes, run them, and take screenshots without a window. See [docs/Commands.md](docs/Commands.md).

## Getting started

New to Tension: read **[docs/GettingStarted.md](docs/GettingStarted.md)**, then open
`Samples/RollingBall/main.tscene` (a complete small game) from the editor's welcome screen.

Reference:

- [docs/ScriptingAPI.md](docs/ScriptingAPI.md) — every Lua function
- [docs/Commands.md](docs/Commands.md) — editor command files and headless automation

## Requirements

Running needs a GPU driver with Vulkan 1.2 (NVIDIA, AMD, or Intel from roughly 2015 on). Vulkan is
loaded at run time, so no SDK or extra DLL is needed.

Building needs:

- CMake 3.24+, Ninja, Python 3, and a C++20 compiler (Visual Studio 2022, GCC 13, or Clang 17)
- Git (dependencies are downloaded and pinned during configure)
- On Ubuntu 24.04:

  ```bash
  sudo apt-get install build-essential cmake ninja-build pkg-config python3 libvulkan1 \
    libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev \
    libwayland-dev wayland-protocols libxkbcommon-dev zenity
  ```

No Vulkan SDK is required. Shaders are compiled to SPIR-V during the build.

## Build

```bash
cmake --preset release
cmake --build --preset release
./build-release/bin/TensionEditor
```

On Windows run these from a *Developer PowerShell for VS 2022*. The `debug` preset builds into
`build/`. Executables are in `bin/`. `TensionRuntime` must stay beside `TensionEditor`: Export copies it.

Tests:

```bash
cmake --preset debug && cmake --build --preset debug
ctest --test-dir build --output-on-failure
```

GPU tests render offscreen and check the pixels. Without a Vulkan driver they report why and skip
their checks; CI runs them on Mesa's software Vulkan driver.

To make a distributable folder (editor, runtime, samples, docs):

```bash
python3 scripts/package_editor.py --executable build-release/bin/TensionEditor \
  --runtime build-release/bin/TensionRuntime --source-root . --destination dist/Tension
```

## Command line

```text
TensionEditor [--scene file.tscene] [--commands file] [--play] [--headless] [--validation]
TensionRuntime [--scene file.tscene] [--fullscreen] [--headless --frames N]
```

`TensionRuntime` with no `--scene` reads `game.cfg` beside itself (written by Export).
`--validation` enables Vulkan and NVRHI validation layers when they are installed.

## Layout

| Folder | Contents |
| --- | --- |
| `Tension/` | The engine static library and its GLSL shaders |
| `TensionEditor/` | The editor |
| `TensionRuntime/` | The game player that Export ships |
| `Tests/` | Unit, integration, and GPU tests (doctest, run through CTest) |
| `Content/FeatureTest/` | A scene that exercises every component and scripting function |
| `Samples/` | Example projects |
| `docs/` | User documentation |

`AGENTS.md` holds the rules for working on the engine itself.
