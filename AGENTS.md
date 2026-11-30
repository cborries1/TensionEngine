# Tension agent guide

Tension is a production 3D engine. Changes are stable, tested, and ready for the next engine system to build on. Read the skill that matches the work before editing:

- `.cursor/skills/tension-naming/SKILL.md`
- `.cursor/skills/tension-testing/SKILL.md`
- `.cursor/skills/tension-quality/SKILL.md`

## Architecture

`Tension` is a static library. `TensionEditor` and `TensionRuntime` link it and each define `Tension::CreateApplication`. `Tension/src/Tension/Core/EntryPoint.cpp` is compiled into those executables only. It owns `main`.

Public headers live under `Tension/src/Tension/`. Platform implementations live under `Tension/src/Platform/` and are the only translation units that include GLFW or NVRHI.

- `Window::Create` opens a GLFW window with `GLFW_NO_API`. `Application` calls it only when `ApplicationSpec::Headless` is false.
- `GraphicsDevice::Create` constructs an NVRHI Vulkan device owner. `IsAcquired()` stays false until `TryAcquire` stores a device. `TryAcquire` creates a Vulkan device when a physical device is available.
- The renderer lives under `Tension/src/Tension/Renderer`. It imports glTF, bakes image-based lighting, builds shadow and SSAO data, and tonemaps on the CPU. `Renderer::Draw` submits Vulkan passes only when the device is acquired. `MeshGizmo` is the translate, rotate, and scale gizmo the editor calls.
- Translation units under `Tension/src/Platform/Vulkan` are the only files that include NVRHI or glslang.
- `ScriptHost` owns one Lua state. It evaluates source, loads isolated script environments, and registers native functions. It does not know about entities or components. Game bindings live on `Scene`.
- `Scene` owns entities, components, prefabs, and the script update. `Scene::OnUpdate` runs `OnCreate`, then `OnUpdate` for scripts that already started, then `OnCreate` for entities spawned during that pass, then a fixed physics step. A layer calls it from the application update loop. `SceneDocument` reads and writes a `.tscene` file. `MeshComponent` stores a glTF path. `MaterialComponent` replaces metallic-roughness factors at draw time through `MeshLibrary`.
- `PhysicsWorld` is the rigid-body simulation. `PhysicsWorld.cpp` is the only translation unit that includes ReactPhysics3D. Rigid bodies and box, sphere, and capsule colliders are components.
- `Tension::Editor::EditorSession` is the authoring API. `EditorCommands` is the text surface `TensionEditor --commands` runs. Launching `TensionEditor` with no arguments opens the graphical editor in the GLFW window and leaves it open until the user closes it. The process appends to `TensionEditor.log` beside the executable. A Vulkan failure is written there and shown in the console panel; it does not close the window. `EditorViewport` keeps the camera, selection, and gizmo tool. `ExportGame` copies `TensionRuntime` beside `game.tscene`. The runtime plays that scene and does not link the editor.
- `AudioDevice::GetLibraryVersion` reports the compiled miniaudio version. Opening a playback device is a separate step and is not part of unit tests.
- Angles passed to glm are radians. The `Tension` target defines `GLM_FORCE_DEPTH_ZERO_TO_ONE`. Include `Tension/Math/Math.h` instead of including glm yourself.

Pins live in `cmake/Dependencies.cmake`. Update a pin there. Do not vendor third-party source into this repository.

## Build and test

```bash
cmake --preset debug
cmake --build --preset debug
ctest --test-dir build --output-on-failure
```

Our targets compile with warnings as errors. Do not weaken that to get a change through. Third-party implementation files may suppress their own warnings. Engine code may not.

## Bar

- Name new symbols with the naming skill. Macros use the `TN_` prefix. Engine-internal macros use `TN_CORE_`.
- Add a unit test for behavior you add. A test that does not exercise the behavior fails the bar.
- Do not mark a GPU feature tested when the machine has no Vulkan device. CPU tests must pass without a GPU. A skipped GPU test is not a passing GPU test.
- No hacks: no success returned from an empty body, no commented-out code, no special case that only satisfies the current call site, no test that asserts a constant.
- Keep a feature in the layer that owns it. A window, device, audio device, or Lua state is created only through its type.
