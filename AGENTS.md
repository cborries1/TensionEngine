# Tension agent guide

Tension is a production 3D engine. Changes are stable, tested, and ready for the next engine system to build on. Read the skill that matches the work before editing:

- `.cursor/skills/tension-naming/SKILL.md`
- `.cursor/skills/tension-testing/SKILL.md`
- `.cursor/skills/tension-quality/SKILL.md`

To *use* the engine (build a game) rather than change it, read `docs/Commands.md` and `docs/ScriptingAPI.md`. An agent builds a game by writing Lua scripts and an editor command file, running `TensionEditor --headless --commands <file>`, checking `dump` and `screenshot` output, and exporting with `export`.

## Architecture

`Tension` is a static library. `TensionEditor` and `TensionRuntime` link it and each define `Tension::CreateApplication`. `Tension/src/Tension/Core/EntryPoint.cpp` is compiled into those executables only and owns `main`.

Public headers live under `Tension/src/Tension/`. Platform implementations live under `Tension/src/Platform/`.

- **Application** owns the `Window`, the `GraphicsContext`, and the `ImGuiLayer`, none of which exist when `ApplicationSpec::Headless` is true. Each frame: poll input, `Layer::OnUpdate` for every layer, `Layer::OnImGuiRender` inside the Dear ImGui frame, draw Dear ImGui to the swapchain, present. `Layer::OnCloseRequested` can keep the window open.
- **GraphicsContext** (`VulkanContext.cpp`) loads Vulkan at run time through vulkan.hpp's dynamic dispatcher (no SDK, no link-time loader), creates the device, and for a window the swapchain with at most two frames in flight. NVRHI flips the Vulkan viewport, so clip-space +Y is up and texture v = 0 is the top row, as in Direct3D. Shaders use `ClipToUv` / `UvToClip` from `common.glsl`.
- **SceneRenderer** draws a `RenderScene` (plain CPU data) into an RGBA8 output texture: cascaded shadows, depth/normal prepass, SSAO, forward PBR (sun, point, spot, IBL), sky, sorted transparency, bloom, tonemap, FXAA, then the editor grid and selection outline. GPU copies of meshes and textures are cached by pointer and `Revision`; change `Revision` (via `NextAssetRevision`) when asset data changes. **EnvironmentBaker** bakes image-based light on the GPU from the procedural sky or an HDRI only when its inputs change.
- **ImGuiRenderer** is the NVRHI backend for Dear ImGui (with `RendererHasTextures`). `ImTextureID` is an `nvrhi::ITexture*`.
- **SceneView** (`BuildRenderScene`) turns a `Scene` into a `RenderScene`. Asset paths resolve from the scene file's folder through `MeshLibrary`, `TextureLibrary`, and `EnvironmentLibrary`.
- **Scene** owns entities, components, prefabs, scripts, and physics. `Scene::OnUpdate` clears last frame's UI commands, runs `OnCreate`, then `OnUpdate` for started scripts, then `OnCreate` for new entities, then fixed physics steps. Scripts talk to the host through the scene: `SetInput`/`SetViewSize` in, `GetUiCommands`, `TakeSoundRequests`, `TakeSceneRequest`, `IsQuitRequested` out. Lua bindings live in `SceneScript.cpp`.
- **ScriptHost** owns one Lua state and isolated script environments; `print` goes to the engine log and errors carry a traceback. A script whose `OnUpdate` fails stops updating.
- **SceneDocument** reads and writes `.tscene` text. New fields are written only when not default, and old files must keep loading (see the `light` line and `SceneDocumentTests`).
- **PhysicsWorld.cpp** is the only translation unit that includes ReactPhysics3D.
- **Editor**: `EditorSession` is the undoable authoring API shared by the window and `EditorCommands` (the text command surface). `EditorInterface` (with `EditorPanels.cpp` and `EditorWidgets.cpp`) draws the docked UI and edits only through `EditorSession`. Continuous widget drags and gizmo moves are grouped into one undo step with `BeginCoalesce`/`EndCoalesce`. `EditorViewport` holds the editor camera, selection, picking, and gizmo settings. `EditorLayer` connects the session, renderer, audio, and interface, and provides the `screenshot` command (offscreen GPU when headless).
- **Export** (`GameExport.cpp`) copies the runtime (renamed after the game), writes `game.cfg` (`GameConfig`), and copies the project folder (the scene's folder) to `data/`. `TensionRuntime` reads `game.cfg` beside itself.
- Angles passed to glm are radians. The `Tension` target defines `GLM_FORCE_DEPTH_ZERO_TO_ONE`. Include `Tension/Math/Math.h` instead of including glm yourself.

Pins live in `cmake/Dependencies.cmake`. Update a pin there. Do not vendor third-party source into this repository.

## Build and test

```bash
cmake --preset debug
cmake --build --preset debug
ctest --test-dir build --output-on-failure
```

Executables are in `build/bin`. Our targets compile with warnings as errors. Do not weaken that to get a change through. Third-party implementation files may suppress their own warnings. Engine code may not.

Visual changes need eyes, not only tests: render with `screenshot` from a command file and look at the PNG. GPU tests in `Tests/Renderer/SceneRendererTests.cpp` lock in the behavior once it looks right.

## Bar

- Name new symbols with the naming skill. Macros use the `TN_` prefix. Engine-internal macros use `TN_CORE_`.
- Add a unit test for behavior you add. A test that does not exercise the behavior fails the bar. New components, commands, settings, and Lua functions also belong in the feature scene (`Content/FeatureTest`) and in `docs/`.
- Do not mark a GPU feature tested when the machine has no Vulkan device. CPU tests must pass without a GPU. A skipped GPU test is not a passing GPU test.
- No hacks: no success returned from an empty body, no commented-out code, no special case that only satisfies the current call site, no test that asserts a constant.
- Keep a feature in the layer that owns it. A window, device, audio device, or Lua state is created only through its type.
