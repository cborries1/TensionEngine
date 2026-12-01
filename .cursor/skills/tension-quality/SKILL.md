---
name: tension-quality
description: Production-quality bar and prohibited shortcuts for Tension. Use when implementing engine code, reviewing a diff, adding a dependency, or deciding where a behavior belongs.
---

# Tension quality

Tension is production software. A change is done when it builds with warnings as errors, the tests that cover it pass, and the next related system can call it without undoing a special case.

## Where code goes

- Behavior for a concept lives on that concept. Callers stay thin.
- `GLFWWindow.cpp`, `VulkanContext.cpp`, and `ImGuiLayer.cpp` are the only engine files that include GLFW. `VulkanContext.cpp` is the only file that calls Vulkan directly; everything else draws through NVRHI.
- Rendering code (`SceneRenderer`, `EnvironmentBaker`, `ImGuiRenderer`) uses NVRHI. Shaders live in `Tension/shaders` as GLSL and are compiled to SPIR-V at build time; add a new shader to `tension_add_shaders` and `TN_EMBEDDED_SHADERS`.
- `ScriptHost` is the only translation unit that includes Lua. Game bindings do not go in `ScriptHost`.
- `PhysicsWorld.cpp` is the only translation unit that includes ReactPhysics3D.
- `Miniaudio.cpp` compiles the miniaudio implementation. `AudioDevice` is the engine-facing type.
- Dependencies are declared in `cmake/Dependencies.cmake` with FetchContent. Do not copy upstream sources into the repo.

A second caller should not force a rewrite. If today's change adds a capability the engine needs, put it on the owning type and call it. Do not branch in `main` or in a test for one case.

## No hacks

These are defects, not style nits:

- A function that returns success, `true`, or an empty object without doing the work.
- Commented-out code, or a `TODO` that replaces the behavior this change is supposed to provide.
- A macro, cast, or warning suppression on engine code to hide a real diagnostic. Suppress warnings only in a third-party implementation file, as `Miniaudio.cpp` does.
- A test that cannot fail, or a GPU test that skips and is still described as passing.
- Disabling `-Werror` on `Tension`, `TensionEditor`, `TensionRuntime`, or `TensionTests`.
- Including glm, GLFW, NVRHI, Lua, or miniaudio from a new file when the owning header already wraps that library.
- Creating a window from a unit test, a static initializer, or `Application` when `Headless` is true. GPU tests create an offscreen `GraphicsContext` only.

## Review before commit

Read the diff against these rules and against `AGENTS.md`. Confirm the tests you name were executed in this tree and record the result. Do not claim a configure, build, or test you did not run.

## Engine invariants

- C++20 on engine targets. Warnings are errors.
- One `Application` instance. `Application::Get` asserts when it does not exist.
- `ApplicationSpec::MaxFrames == 0` runs until `Close`. Headless command lines default to one frame when `--frames` is absent.
- Layer stack order is layers, in push order, then overlays, in push order. Pop detaches once. Destruction detaches any remainder once.
- Private members use `m_`. File-scope statics use `s_`.
- `TN_CORE_ASSERT` aborts in debug and compiles out in release. A second `Application`, a null layer push, and `Application::Get` with no instance abort in every build. `LayerStack::GetLayer` still rejects an out-of-range index in release.
