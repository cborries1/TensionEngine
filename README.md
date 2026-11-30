# Tension

Tension is a 3D game engine for Windows, macOS, and Ubuntu 24+. The core is the static library `Tension`. `TensionEditor` is the authoring host. `TensionRuntime` is the distributable host with no editor layer.

Vulkan is the graphics API. GLFW creates windows. glm is the math library. miniaudio is the audio library. Lua is the scripting language. Device and window creation stay behind `GraphicsDevice` and `Window`. Constructing a graphics device does not create a Vulkan device. Unit tests and headless hosts do not open a window.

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

Callers pass meshes from `GltfImporter`, an optional `ImageBasedLight` baked from a Radiance `.hdr` file (the format Poly Haven publishes), and a camera. `Renderer::Draw` prepares metallic-roughness lighting, a directional soft shadow map, SSAO, and an ACES tonemap on the CPU. Vulkan passes run only after the device is acquired. `MeshGizmo` is the translate gizmo an editor viewport calls.

## Scene, physics, and scripts

`Scene` stores entities and components. Every entity has a tag and a transform. `RigidBodyComponent` plus a box, sphere, or capsule collider is simulated by `PhysicsWorld` (ReactPhysics3D). A prefab is an entity that stays in the scene for editing and is not simulated; `SpawnPrefab` copies it into the live world.

`ScriptComponent` source is Lua. `OnCreate`, `OnUpdate(dt)`, and `OnDestroy` are optional. `dt` is seconds. The global `entity` is the owner. `OnCreate` runs on the frame the script is attached, including for entities spawned earlier in that update. `OnUpdate` starts on the following update. The `Tension` table creates and destroys entities, spawns entities and prefabs, reads and writes transforms, and drives rigid bodies. `Scene::OnUpdate` is the frame step a layer calls.

Headless hosts exit after one frame unless `--frames` is set. `--frames 0` runs until `Application::Close`.

```bash
./build/TensionRuntime/TensionRuntime --headless --frames 1
./build/TensionEditor/TensionEditor --headless --frames 1
```

## Layout

- `Tension/` is the static engine library.
- `TensionEditor/` is the editor executable.
- `TensionRuntime/` is the runtime executable.
- `Tests/` is the `TensionTests` executable, registered with CTest.
- `AGENTS.md` and `.cursor/skills/` are the development rules.
