# Playable 3D arena

The arena opens by default. Press `F5` to return to it from the platformer or the scripted courtyard. The two gameplay backends retain their own state when switching demos. Only the active backend advances.

## Explore and fight

- The open courtyard contains the first crystal, the checkpoint, and approaching patrol robots. Walk over a crystal or checkpoint to activate it. A green health pickup restores up to three health when needed.
- The western platforms have amber edges. Run and jump up the steps to reach the high crystal. Walking off a platform falls to the next collision surface.
- The eastern corridor has a red barrier and an amber switch near the entrance. Stand next to the switch and press `E` to open the barrier. A crystal is inside the enclosed bay.
- Melee reaches a short distance ahead of the player. Shots travel in the facing direction. Patrol robots close for melee, ranged robots back away and fire, and flying robots circle, change altitude, and aim in three dimensions. Defeat an enemy to see its shutdown pose. After a player's defeat, the simulation respawns them at the checkpoint or original start and grants brief invulnerability.

| Action | Keyboard | Standard SDL gamepad |
| --- | --- | --- |
| Move | `W` / `A` / `S` / `D` | Left stick |
| Run | Left Shift | Left shoulder |
| Jump | Space | South button |
| Melee / Shoot / Interact | `F` / `X` / `E` | West / North / East buttons |
| Rotate and pitch | `U` / `N`, `I` / `K` | Right stick |
| Cycle camera / representation | `C` / `M` | D-pad Up / Right |
| Pause / Reset | `P` / `R` | Start / Back |
| Single step | `.` while paused | Debug UI |

The **Arena key bindings** panel remaps keyboard actions for the current app session. The mappings in the table are the defaults. Attacks and interactions are pressed actions, so release and press again. Game input is routed through SDL outside ImGui text capture and is cleared when the window loses focus. The free camera uses `Home` / `End` for dolly, `J` / `L` for strafe, and `PgUp` / `PgDn` for height in the arena.

## Simulation and collision

`Mock3D` implements the existing `IEmulatorBackend` and decodes immutable value snapshots through `IStateDecoder`. Gameplay runs at 60 Hz using world X to the right, Y up, and forward on negative Z. `InputState.moveX` and `moveZ` are resolved before stepping. Default controls use world axes. **Camera-relative movement** is an explicit option that rotates and normalizes the axes at the input boundary. `RoamingTuning` exposes speed, run scale, acceleration, deceleration, jump impulse, gravity, air control, character dimensions, and detection radii for fixture and demo construction.

Map collision uses axis-aligned boxes. Ground is the top face of the floor volume. Character boxes are anchored at the feet. Each tick sweeps X, then Z, then Y against the shared terrain and current gate, and cancels velocity on the blocked axis. A downward impact marks the actor grounded. Triggers and melee use 3D box overlap. Melee also checks facing and obstruction. Projectiles sweep their frame segment against padded terrain and opposing actor bounds, picking the earliest impact. Basic AI steers directly or follows patrol waypoints. The collision and AI are deterministic and use no randomness.

The snapshot contains shared immutable terrain, actor bounds, health, animation actions, support height, and combat and interaction events. The attack bounding box is retained briefly for display. Hits apply on the actual attack tick. Respawning changes the player's pose revision so visual interpolation jumps directly to the safe spawn. Event serials increase for the backend lifetime, including across resets. Presentation processes each stepped snapshot and consumes the serial once, so repeated renders or skipped draws preserve event order and one-shot effects.

## Camera, sprites and diagnostics

- **Follow camera** orbits the player with adjustable pitch, distance, and smoothing. It shortens the sightline when a wall or closed gate would block the camera.
- **Fixed 3D angle** follows from a fixed oblique offset. **Side view** follows from the side while gameplay continues on both ground axes. **Free camera** moves independently. `O` toggles perspective and orthographic projection.
- **Sprites** uses the original 16-view player and 8-view enemy sheets. **Meshes** uses procedural geometry, and **Mixed** uses a sprite player with mesh enemies. The actor list can override the choice per stable object ID. Presentation tracks animation clips and directional hysteresis across mode changes.
- The contact shadow uses the simulator's support height under each actor. It stays on that surface while the actor jumps, and softens as the actor rises. Use the debug panel to change radius, opacity, and visibility. The shared Vulkan depth attachment handles occlusion for sprites and shadows.
- **Arena diagnostics** shows health, position, velocity, facing, grounded state, AI, collision contacts, projectiles, recent events, camera data and timing. It can draw world, actor, attack and trigger bounds. **Spawn enemy (development)** queues a backend input for the next simulation tick.

The mock uses an authored arena instead of a general physics or navigation system. Actors collide against the world and can overlap each other. The shadow is a soft horizontal decal and uses the reported support height. The SDL virtual controller verifies input routing. Physical controller models require separate testing. [Verification commands](Building.md)

A future real emulator adapter can replace `Mock3D` by implementing `IEmulatorBackend` and decoding available objects, poses, contacts, events and terrain into the same snapshot types. A decoder should leave unsupported fields absent. The arena's input rules, AI and combat belong to its mock backend. Sprite binding, interpolation and rendering remain reusable. [Emulator integration](EmulatorIntegration.md)
