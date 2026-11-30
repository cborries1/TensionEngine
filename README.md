# Tension

Tension is a 3D game engine for Windows, macOS, and Ubuntu 24+. The core is the static library `Tension`. `TensionEditor` is the authoring host. `TensionRuntime` is the distributable host with no editor layer.

Vulkan is the graphics API. GLFW creates windows. glm is the math library. miniaudio is the audio library. Lua is the scripting language. Device and window creation stay behind `GraphicsDevice` and `Window`. Constructing a graphics device does not create a Vulkan device. Unit tests and headless hosts do not open a window.

## Download

Current editor builds are attached to the [tension-editor](https://github.com/cborries1/TensionEngine/releases/tag/tension-editor) release. A push to `main` publishes them from the release configuration.

Windows: download `TensionEditor-windows-x64.zip`, extract it, and double-click `TensionEditor.exe`. `vulkan-1.dll` is in the same folder. The executable opens the editor window with no console and no arguments, and stays open until the window is closed. `TensionEditor.log` is written beside the executable.

Linux: download `TensionEditor-linux-x64.zip`, extract it, and double-click `TensionEditor.desktop`.

## Build

Linux configure needs a C++20 compiler, CMake 3.24 or newer, Ninja, and the GLFW platform packages:

```bash
sudo apt-get install build-essential cmake ninja-build pkg-config \
  libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev \
  libxext-dev libxfixes-dev libxrender-dev \
  libwayland-dev wayland-protocols libxkbcommon-dev
```

```bash
cmake --preset debug
cmake --build --preset debug
ctest --test-dir build --output-on-failure
```

Release uses the `release` preset. Dependencies are fetched and pinned by `cmake/Dependencies.cmake` during configure. A Vulkan GPU is not required to configure, build, or run the unit tests. `GraphicsDevice::TryAcquire` is the call that opens a device, and the unit tests do not call it.

## Renderer

Callers pass meshes from `GltfImporter`, an optional `ImageBasedLight` baked from a Radiance `.hdr` file (the format Poly Haven publishes), and a camera. `Renderer::Draw` prepares metallic-roughness lighting, a directional soft shadow map, SSAO, and an ACES tonemap on the CPU. Vulkan passes run only after the device is acquired. `MeshGizmo` is the translate, rotate, and scale gizmo an editor viewport calls.

## Scene, physics, and scripts

`Scene` stores entities and components. Every entity has a tag and a transform. `RigidBodyComponent` plus a box, sphere, or capsule collider is simulated by `PhysicsWorld` (ReactPhysics3D). A prefab is an entity that stays in the scene for editing and is not simulated; `SpawnPrefab` copies it into the live world.

`ScriptComponent` source is Lua. `OnCreate`, `OnUpdate(dt)`, and `OnDestroy` are optional. `dt` is seconds. The global `entity` is the owner. `OnCreate` runs on the frame the script is attached, including for entities spawned earlier in that update. `OnUpdate` starts on the following update. The `Tension` table creates and destroys entities, spawns entities and prefabs, reads and writes transforms, and drives rigid bodies. `Scene::OnUpdate` is the frame step a layer calls.

`SceneDocument` writes a `.tscene` file. `tension-scene 1` is the header. `gravity` is one line. Each entity block ends with `end-entity`. A `script` line gives a byte count, and the next bytes are the Lua source.

Headless hosts exit after one frame unless `--frames` is set. `--frames 0` runs until `Application::Close`.

```bash
./build/TensionRuntime/TensionRuntime --headless --frames 1
./build/TensionEditor/TensionEditor
./build/TensionEditor/TensionEditor --headless --frames 1
```

## Editor

`TensionEditor` with no arguments opens the graphical editor. The window is the GLFW window and stays open until the user closes it. Panels dock inside that window: a hierarchy, a 3D viewport, an inspector, an asset browser, and a console, with a menu and status bar. Edits to the scene can be undone and redone. The viewport shows the tonemapped Vulkan image when a device is acquired and the frame submits. When the device is missing or the frame fails, the viewport stays the CPU picture and the error is a line in the console. A CPU picture is not a GPU draw.

Entity > Cube, Sphere, and Plane create a generated mesh with a matching collider. The viewport orbits with the right mouse button, pans with the middle button, and zooms with the wheel. The left button selects an entity and drags the world-axis gizmo. The selection draws a bounds box. F frames it. W, E, and R select translate, rotate, and scale. The hierarchy is a parent tree: drag one entity onto another to parent it, and moving a parent moves its children. Deleting a parent deletes the children. The inspector edits the parent, transform, mesh, material, rigid body, collider, and script of the selection.

`EditorSession` is the authoring API behind the panels and the command file. It creates entities and prefabs, assigns rigid bodies, colliders, scripts, meshes, and materials, and saves or loads a scene. `EnterPlay` runs `Scene::OnUpdate`. `StopPlay` restores the scene from the moment play began. Editing commands fail during play.

`TensionEditor --headless --commands <file>` runs that session from a text file and does not open a window. Each command prints one `tension>` line. `--scene` loads a scene first. `--play` enters play after the commands. Paths in the command file are relative to the scene directory when `--scene` is set, and otherwise to the command file's directory. Without `--headless`, the same flags run and then the window stays open on the resulting scene.

`EditorViewport` calls `MeshGizmo` for the selected entity. Rays are world space. Gizmo length scales with camera distance, and the pick radius keeps the default ratio to that length. The commands `pick-gizmo` and `translate` drive the gizmo without a pointer.

```
create Crate
set-position 0 2 0
add-rigidbody dynamic
set-box 0.5 0.5 0.5
set-mesh models/crate.gltf
set-material Crate 0.8 0.2 0.1 1 0 0.6
set-script-file crate.lua
save game.tscene
play
tick 0.0166667
stop
export build/game build/TensionRuntime/TensionRuntime
```

`export <directory> <runtime>` copies the runtime executable and writes `game.tscene` beside it. Mesh files are copied under `assets/`, and glTF buffer or image URIs are copied with them. `TensionRuntime` loads `--scene`, or `game.tscene` next to the executable when `--scene` is absent. The runtime plays the scene. It has no editor commands and no gizmo.

## Layout

- `Tension/` is the static engine library.
- `TensionEditor/` is the editor executable.
- `TensionRuntime/` is the runtime executable.
- `Tests/` is the `TensionTests` executable, registered with CTest.
- `AGENTS.md` and `.cursor/skills/` are the development rules.
