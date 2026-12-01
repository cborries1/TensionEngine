---
name: tension-testing
description: Testing bar for the Tension engine. Use when adding tests, changing CTest, deciding whether a GPU or window is required, or judging whether a test actually covers a behavior.
---

# Tension testing

The test target is `TensionTests`, built from `Tests/` and registered with CTest. Headless smokes `TensionEditorHeadless` and `TensionRuntimeHeadless` run the executables for one frame.

```bash
cmake --preset debug
cmake --build --preset debug
ctest --test-dir build --output-on-failure
```

Run a single doctest case with `./build/Tests/TensionTests -tc="Layer stack keeps overlays above layers"`.

## What a test must do

- Construct the type under test and assert an observable result: order, count, return value, or side effect.
- Fail when the behavior is wrong. `CHECK(true)` and tests that only construct and destroy without an assertion do not count.
- Live next to the subsystem: `Tests/Core`, `Tests/Math`, `Tests/Platform`, `Tests/Audio`, `Tests/Scripting`, `Tests/Physics`, `Tests/Scene`, `Tests/Renderer`, `Tests/Editor`.

Doctest is the framework. `Tests/TestMain.cpp` owns `main`. Other test files include `<doctest/doctest.h>` and do not define `main`.

## CPU tests stay off the GPU

This boundary is part of the engine, not a temporary switch.

- Unit tests construct `Application` with `Headless = true`. They do not call `Window::Create`.
- GPU tests (`Tests/Renderer/SceneRendererTests.cpp`) open an offscreen `GraphicsContext`, render, read the image back, and check pixels. When no Vulkan driver exists they print why and run no checks. CI provides Mesa's software Vulkan driver so they run there.
- Do not open a miniaudio playback device in a unit test.
- Do not skip a GPU assertion and report the feature as tested. If a change needs a Vulkan device, say the GPU test did not run. A green CPU run does not cover it.
- `TensionEditor --headless` and `TensionRuntime --headless` must keep exiting without a window. The default headless frame count is 1.

## When you change a pin

`Tests/Audio/AudioDeviceTests.cpp` locks the miniaudio version. Update that assertion in the same change as `cmake/Dependencies.cmake`. Lua, NVRHI, and Dear ImGui are covered by the script, GPU, and editor interface tests.
