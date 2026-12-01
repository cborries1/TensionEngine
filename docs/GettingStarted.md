# Getting started

This walks through making a small game: a ball you roll around to knock boxes off a platform.
It takes about fifteen minutes.

## 1. Create a project

Start `TensionEditor`. The welcome screen opens. Choose **New Project...** and pick an empty folder.
Tension creates `main.tscene` with a sun, a ground plane, a spinning cube, and a camera, plus a
`scripts/` folder. Press **Play** (the green triangle, or Ctrl+P) to see the cube spin. Press it again
to stop: everything returns to how it was before play.

The folder holding the scene is the project. Put models, textures, sounds, and scripts anywhere
inside it; the **Content** panel shows it.

## 2. Move around the viewport

| Action | Input |
| --- | --- |
| Fly | Hold right mouse, then W A S D, Q / E for down / up, Shift for faster |
| Orbit | Alt + left drag |
| Pan | Middle drag |
| Zoom | Mouse wheel |
| Focus the selection | F, or double-click it in the Hierarchy |
| Select | Left click |
| Move / Rotate / Scale tool | W / E / R (X switches world and local axes) |

Hold Ctrl while dragging a gizmo to snap.

## 3. Build the level

1. Delete the spinning cube: select it, press Delete.
2. Select the **Ground**. In the **Inspector**, click **Add Component > Rigid Body** and set **Type** to
   *Static*. Static bodies never move but other bodies collide with them.
3. **Create > Cube** three times and place the cubes on the ground with the Move tool. Give each a
   **Rigid Body** (Dynamic) — cubes already have a **Box Collider**.
4. Give each cube a **Material** and pick a color.
5. **Create > Sphere**, name it `Player` (type in the name field at the top of the Inspector and press Enter), move it onto the
   ground, and give it a Dynamic Rigid Body.

## 4. Write the player script

With the Player selected, choose **Add Component > New Script**. Tension creates
`scripts/Player.lua` and opens it in the **Script Editor**. Replace the contents:

```lua
local push = 15

function OnUpdate(dt)
	local x, z = 0, 0
	if Tension.IsKeyDown("W") then z = z - 1 end
	if Tension.IsKeyDown("S") then z = z + 1 end
	if Tension.IsKeyDown("A") then x = x - 1 end
	if Tension.IsKeyDown("D") then x = x + 1 end
	Tension.AddForce(entity, x * push, 0, z * push)

	local px, py, pz = Tension.GetPosition(entity)
	Tension.DrawText(string.format("Height %.1f", py), 20, 20, 28)
end
```

Save with Ctrl+S, press Play, and click the viewport so it receives the keyboard. Roll into the boxes.
`print(...)` output and any script errors appear in the **Console**.

Every Lua function is listed in [ScriptingAPI.md](ScriptingAPI.md).

## 5. Make it look good

Open **Scene Settings**:

- **Sky**: leave empty for a procedural sky that follows the sun (rotate the Sun entity for sunrise or
  sunset), or drop in an `.hdr` file from [polyhaven.com/hdris](https://polyhaven.com/hdris).
- **Shadows**, **Ambient Occlusion**, **Bloom**, **Exposure**, and the **Tonemapper** are all here.

Materials with high **Emissive** values glow. Add **Create > Point Light** for colored light.

Import glTF models (`.glb` or `.gltf`) with **File > Import Assets...** and drag them from **Content**
into the viewport. Drag a PNG onto an object to texture it.

## 6. Ship it

**File > Export Game...** asks for a title, window size, and an output folder, and writes:

```
My Game/
  My Game.exe   the game
  game.cfg      title, window size, start scene
  data/         a copy of your project
```

Zip the folder and send it. Players need only a GPU driver with Vulkan 1.2 support (any GPU from the
last decade). F11 toggles fullscreen in an exported game.

## Next

- `Samples/RollingBall` is a complete game: input, physics, triggers, prefabs, sound, a HUD, restart.
- `Samples/MaterialShowcase` shows the material and lighting range.
- [Commands.md](Commands.md) describes automation: building scenes from text files, headless
  screenshots, and export — the interface AI agents use to build games in Tension.
