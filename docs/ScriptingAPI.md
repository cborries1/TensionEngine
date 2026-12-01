# Lua scripting API

Game behavior is written in Lua 5.5. Attach a `.lua` file to an entity with **Add Component > New
Script** in the inspector (or `set-script-file` in a command file).

## Script structure

```lua
local speed = 2          -- locals are private to this entity's copy of the script

function OnCreate()      -- once, when play starts or the entity is spawned
end

function OnUpdate(dt)    -- every frame; dt is the frame time in seconds
	local x, y, z = Tension.GetPosition(entity)
	Tension.SetPosition(entity, x + speed * dt, y, z)
end

function OnDestroy()     -- when the entity is destroyed
end
```

- `entity` is the entity the script is attached to.
- Every entity runs its own copy of the script. Two entities with the same script do not share variables.
- Entities are numbers. `Tension.FindEntity("Player")` finds one by tag.
- Positions, rotations, and vectors are passed as separate numbers: `x, y, z`.
- Rotations are **radians** (Euler angles). `math.rad(90)` converts from degrees.
- `print(...)` writes to the editor console and the game's log file.
- A runtime error is shown in the console with the file and line. That entity's `OnUpdate` stops;
  the rest of the game keeps running. Fix the script and press Play again.
- Scripts are re-read from disk every time you press Play, so you can edit them in any editor.
- The Lua standard library (`math`, `string`, `table`, ...) is available.

Coordinates: +Y is up. An entity faces its local -Z. One unit is one meter.

## Entities

| Function | Returns | Notes |
| --- | --- | --- |
| `CreateEntity([tag])` | entity | An empty entity with a transform. |
| `DestroyEntity(e)` | | Also destroys its children. Runs `OnDestroy`. |
| `SpawnPrefab(name)` | entity | Copies a prefab (with its components and script). |
| `SpawnEntity(e)` | entity | Copies any entity. |
| `IsAlive(e)` | bool | False after the entity is destroyed. |
| `FindEntity(tag)` | entity or nil | First entity with this tag. |
| `GetTag(e)`, `SetTag(e, tag)` | | |
| `SetScript(e, source)` | | Attach Lua source to an entity. |

## Transform

| Function | Returns |
| --- | --- |
| `GetPosition(e)`, `SetPosition(e, x, y, z)` | x, y, z |
| `GetRotation(e)`, `SetRotation(e, x, y, z)` | radians |
| `GetScale(e)`, `SetScale(e, x, y, z)` | |
| `GetForward(e)`, `GetRight(e)`, `GetUp(e)` | unit vector in world space |
| `LookAt(e, x, y, z)` | turns the entity's -Z toward the point |

## Input

Key names are case-insensitive: `"A"`–`"Z"`, `"0"`–`"9"`, `"Space"`, `"Enter"`, `"Escape"`, `"Tab"`,
`"Backspace"`, `"Left"`, `"Right"`, `"Up"`, `"Down"`, `"LeftShift"`, `"LeftControl"`, `"LeftAlt"`,
`"F1"`–`"F12"`, `"Keypad0"`–`"Keypad9"`, and the rest of the keyboard (`"Comma"`, `"Minus"`, ...).
Mouse buttons are `"Left"`, `"Right"`, `"Middle"` (or 0, 1, 2).

| Function | Returns |
| --- | --- |
| `IsKeyDown(key)` | true while held |
| `IsKeyPressed(key)` | true on the frame it went down |
| `IsKeyReleased(key)` | true on the frame it went up |
| `IsMouseDown(button)`, `IsMousePressed(button)`, `IsMouseReleased(button)` | |
| `GetMousePosition()` | x, y in pixels from the top-left of the game view |
| `GetMouseDelta()` | dx, dy since last frame |
| `GetScroll()` | wheel movement this frame |

In the editor, the game receives input while the viewport has focus (click it after pressing Play).

## Physics

Add a **Rigid Body** and a **collider** in the inspector. Static bodies never move, kinematic bodies
move only when scripts move them, dynamic bodies are simulated.

| Function | Notes |
| --- | --- |
| `AddRigidBody(e, "static"\|"kinematic"\|"dynamic")`, `RemoveRigidBody(e)` | |
| `GetBodyType(e)`, `SetBodyType(e, type)` | |
| `GetMass(e)`, `SetMass(e, kg)` | |
| `SetLinearDamping(e, v)`, `SetAngularDamping(e, v)` | Slows the body over time. |
| `SetGravityEnabled(e, bool)`, `SetRotationLocked(e, bool)` | Lock rotation for characters. |
| `GetLinearVelocity(e)`, `SetLinearVelocity(e, x, y, z)` | meters per second |
| `GetAngularVelocity(e)`, `SetAngularVelocity(e, x, y, z)` | |
| `AddForce(e, x, y, z)` | Continuous push, applied this frame. |
| `AddImpulse(e, x, y, z)` | Instant kick, for jumps and hits. |
| `AddBoxCollider(e, hx, hy, hz)`, `AddSphereCollider(e, r)`, `AddCapsuleCollider(e, r, h)` | |
| `RemoveBoxCollider(e)`, `RemoveSphereCollider(e)`, `RemoveCapsuleCollider(e)` | |
| `AreColliding(a, b)` | bool: the two bodies touch |
| `IsTriggerOverlapping(a, b)` | bool: a trigger collider overlaps the other body |
| `Raycast(ox, oy, oz, dx, dy, dz, maxDistance)` | entity, hitX, hitY, hitZ, normalX, normalY, normalZ, distance — or nil |
| `GetGravity()`, `SetGravity(x, y, z)` | |

## Appearance and lights

| Function | Notes |
| --- | --- |
| `SetColor(e, r, g, b[, a])`, `GetColor(e)` | Base color, 0–1. Alpha below 1 is transparent. |
| `SetEmissive(e, r, g, b)` | Glow. Values above 1 bloom. |
| `SetMaterial(e, metallic, roughness)` | 0–1 each. |
| `SetLightColor(e, r, g, b)`, `SetLightIntensity(e, v)` | Sun, point, or spot light on the entity. |

## Interface, sound, and game flow

| Function | Notes |
| --- | --- |
| `DrawText(text, x, y[, size, r, g, b, a, align])` | Draws for one frame; call it every `OnUpdate`. `align` 0 left, 0.5 center, 1 right. |
| `DrawRect(x, y, w, h[, r, g, b, a])` | Filled rectangle, for panels and health bars. |
| `GetScreenSize()` | width, height in pixels |
| `PlaySound(path[, volume, loop])` | `.wav`, `.mp3`, `.ogg`, `.flac`, relative to the scene file. |
| `GetTime()` | seconds since play started |
| `LoadScene(path)` | Switch to another scene file (after this frame). |
| `Quit()` | Close the game. In the editor this stops play. |
| `Log(...)` | Same as `print`. |

## Example: a jumping player

```lua
local speed = 6

function OnUpdate(dt)
	local x, y, z = Tension.GetPosition(entity)
	if Tension.IsKeyDown("A") then x = x - speed * dt end
	if Tension.IsKeyDown("D") then x = x + speed * dt end
	Tension.SetPosition(entity, x, y, z)

	if Tension.IsKeyPressed("Space") then
		Tension.AddImpulse(entity, 0, 5, 0)
		Tension.PlaySound("sounds/jump.wav")
	end

	Tension.DrawText("Height " .. string.format("%.1f", y), 20, 20, 28)
end
```

See `Samples/RollingBall/scripts` for a complete game.
