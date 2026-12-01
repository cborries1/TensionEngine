# Editor commands

Everything you can do in the editor window you can also do from a text file of commands. This is how
scripts, CI, and AI agents build scenes without clicking.

```bash
TensionEditor --headless --commands build.commands            # run and exit
TensionEditor --headless --scene main.tscene --commands x.commands
TensionEditor --commands build.commands                       # run, then open the window
```

- One command per line. Blank lines and lines starting with `#` are skipped.
- Arguments are separated by spaces. Quote arguments that contain spaces: `create "Big Crate"`.
- Every command prints one line starting with `tension> ok`, followed by any result. The first failing
  command prints `tension> error <message>` and stops the file. The process exits with code 1.
- Paths are relative to the command file (or to the scene, with `--scene`).
- Most commands act on the **selection**. `create...` commands select what they create.
- Rotations are **radians**, except `set-camera` and `set-spot-light`, which take degrees.
- Edits are undoable, exactly like edits made in the window.

## Creating and selecting

| Command | Effect |
| --- | --- |
| `create <tag>` | Empty entity. |
| `create-shape cube\|sphere\|plane` | Shape with a matching collider. Prints the tag. |
| `create-camera` / `create-light` | Camera, or a sun (directional light). |
| `create-point-light` / `create-spot-light` | Point or spot light above the camera pivot. |
| `create-prefab <name>` | A template spawned by scripts with `Tension.SpawnPrefab(name)`. |
| `select <tag>` / `select-prefab <name>` | Select an entity or prefab. |
| `duplicate`, `destroy` | Copy or delete the selection (children included). |
| `set-parent <tag>\|none` | Parent the selection. Children move with their parent. |
| `undo`, `redo` | Same as Ctrl+Z / Ctrl+Y. |

## Transform

| Command | Effect |
| --- | --- |
| `set-position x y z` | |
| `set-rotation x y z` | Euler angles in radians. |
| `set-scale x y z` | |
| `set-transform px py pz rx ry rz sx sy sz` | All three at once. |
| `get-position`, `get-rotation`, `get-scale`, `get-tag` | Print the value. |

## Rendering

| Command | Effect |
| --- | --- |
| `set-shape cube\|sphere\|plane [sx sy sz]` | Give the selection a generated shape. |
| `set-mesh <path>` / `place-mesh <path>` | Use a glTF/GLB model / create an entity with it. |
| `set-material <name> r g b a metallic roughness [er eg eb]` | Surface. Emissive above 1 glows. |
| `set-material-texture <png/jpg> [uvScale]` | Base color texture. |
| `set-unlit 0\|1` | Ignore lighting. |
| `set-light r g b intensity [shadows 0\|1]` | Sun settings. Rotate the entity to aim it. |
| `set-point-light r g b intensity range` | |
| `set-spot-light r g b intensity range innerDeg outerDeg` | Shines along the entity's -Z. |
| `set-camera fovDeg near far primary` | Play uses the primary camera. |
| `set-environment <file.hdr>` | HDRI sky (Poly Haven `.hdr` files work). Empty string for the procedural sky. |
| `set-exposure <value>` | |
| `setting <name> <value...>` | Scene settings, see below. |

`setting` names: `environment-intensity`, `environment-rotation` (radians), `show-sky 0|1`,
`background r g b`, `shadows 0|1`, `shadow-distance`, `shadow-softness`, `tonemap aces|agx|none`,
`bloom 0|1`, `bloom-strength`, `ao 0|1`, `ao-radius`, `ao-intensity`, `antialiasing 0|1`, `vignette`.

## Physics

| Command | Effect |
| --- | --- |
| `add-rigidbody static\|kinematic\|dynamic` | |
| `set-mass kg`, `set-damping linear angular` | |
| `set-gravity-enabled 0\|1`, `set-rotation-locked 0\|1` | |
| `set-linear-velocity x y z`, `set-angular-velocity x y z` | Starting velocity. |
| `set-box hx hy hz [ox oy oz]` | Box collider: half size and offset. |
| `set-sphere radius`, `set-capsule radius height` | |
| `set-friction f`, `set-restitution r`, `set-trigger 0\|1` | Applies to the selection's colliders. |
| `set-gravity x y z` | Scene gravity. |
| `remove-rigidbody`, `remove-colliders` | |

## Scripts, sound, components

| Command | Effect |
| --- | --- |
| `set-script-file <file.lua>` / `place-script <file.lua>` | Attach a Lua script / create an entity with it. |
| `reload-scripts` | Re-read every script file. Play does this automatically. |
| `assign <path>` | Attach a `.gltf`, `.glb`, or `.lua` to the selection. |
| `set-sound <path>` | Sound played when the scene starts. |
| `remove-component <Name>` | `Mesh`, `Primitive`, `Material`, `RigidBody`, `Collider`, `BoxCollider`, `SphereCollider`, `CapsuleCollider`, `Script`, `Sound`, `Camera`, `DirectionalLight`, `PointLight`, `SpotLight`. |
| `remove-mesh`, `remove-material`, `remove-script` | |

## Files, play, and inspection

| Command | Effect |
| --- | --- |
| `save <file.tscene>`, `load <file.tscene>` | The scene's folder becomes the project folder. |
| `play`, `stop`, `pause`, `resume` | `stop` restores the scene from before `play`. |
| `tick <seconds>` | Advance play by one frame. |
| `list` | Print every entity tag (prefabs marked `[prefab]`). |
| `dump` | Print the whole scene file. The easiest way to inspect a scene. |
| `viewport-size w h`, `look-from ex ey ez tx ty tz`, `frame` | Place the editor camera. |
| `pick x y` | Select the entity under a viewport pixel. Prints its tag or `none`. |
| `screenshot <file.png> [w h]` | Render the current view to a PNG (needs a GPU; works headless). |
| `export <folder> <TensionRuntime> [title]` | Save, then export a standalone game. |

## Example

```text
create-light
set-rotation -0.8 -0.6 0
create-shape plane
set-scale 5 1 5
add-rigidbody static
create-shape cube
set-position 0 3 0
add-rigidbody dynamic
set-material Crate 0.8 0.4 0.1 1 0 0.6
save game.tscene
play
tick 0.5
get-position
screenshot falling.png
```
