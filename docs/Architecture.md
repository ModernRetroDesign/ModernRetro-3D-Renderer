# Architecture

```mermaid
flowchart LR
    Input[SDL3 input] --> App[Application and fixed-step clock]
    App --> Emu[IEmulatorBackend]
    Emu --> Native[Native snapshot]
    Native --> Decode[IStateDecoder]
    Native --> Original[Native video and read-only hardware snapshot]
    Original --> Decode
    Decode --> State[FrameState]
    State --> Scene[Scene reconstruction]
    State --> Interpretation[Game interpretation and source keys]
    Profiles[System, game and visual JSON] --> Interpretation
    Interpretation --> Registry[Replacement registry]
    Assets[Local atlas, mesh and texture assets] --> Registry
    Registry --> Scene
    Scene --> Render[IRenderer]
    Original --> Render
    Render --> Vulkan[Vulkan and ImGui]
```

`IEmulatorBackend` defines lifecycle, input, stepping and optional memory, video and audio. Calls return a typed result. Capability flags advertise features, and the mock returns `unsupported` for memory, video and audio. Its deterministic simulation owns collision, movement, patrol, and collection. `MockDecoder` reads a value snapshot and publishes the common state with stable demo object IDs.

The arena's separate `Mock3D` backend consumes resolved world-space axes and action edges. It owns 3D collision, AI, projectiles, health, gates and checkpoints. Its decoded snapshots add actor telemetry, immutable terrain, pose revisions and monotonic gameplay event IDs. The application advances `ArenaPresentation` once per simulation tick alongside the existing snapshot flow. Camera changes, actor mappings, shadows and effects operate on that snapshot. [Arena architecture and inputs](Arena.md)

The console session selects SameBoy or ares and drives the active adapter at its reported rational frame rate. SameBoy copies the handheld framebuffer and memory at its vblank boundary. ares captures NES hardware memory before vblank and pairs it with the matching video. The exact system, ROM revision and game profile select the decoder, which publishes objects, camera and tile placement for the same replacement registry. Original and reconstructed graphics can share one Vulkan frame. [Multi-system architecture](MultiSystemArchitecture.md) · [NES frame capture](NESGraphicsExtraction.md)

`FrameState` records simulation time, object transforms, optional velocity and animation, the player, the camera, optional graphics data, and events. Reconstruction reads two snapshots and produces `RenderScene`, which holds renderer-independent meshes, sprites, camera and display settings. Meshes and sprites can carry their originating object ID. Presentation blends consecutive positions by stable ID. Unidentified objects, new objects and gaps use current state. A removed collectible disappears immediately.

`SpriteAtlas` owns the validated rectangles, durations and actor definitions. `SpriteAnimator` samples decoded clip names and updates direction history at fixed ticks for uniquely identified objects. `DemoPresentation` selects a representation and composes a scene from read-only snapshots. Vulkan receives only a texture handle, UV rectangle, transform and style, so the backend can draw arbitrary animation names without needing their semantics. [Atlas format](SpriteAtlasFormat.md)

`ProfileManager` validates the system, game and visual chain and prepares CPU assets. The registry resolves source keys by scope, priority and ID with capability checks. `ProfileRuntime` stages GPU assets and publishes a complete `ProfilePresentation` at a frame boundary. Failed stages discard their new resources while the active instance keeps its handles. `ProfilePresentation` uses decoded snapshots to generate draw instances and sample clips. [Profile format](ProfileFormat.md)

## Coordinates and timing

Use a right-handed world with X to the right, Y up, and Z toward the viewer for the demo's default side view. Mock 2D points map one-to-one to world units on `Z = 0`. Actor origins are at their feet. Platform presentation geometry puts the collision surface at the platform's top. Its thickness, width in Z, and decorative parts are visual. Decoders for pixel coordinates can flip source Y and apply a game-specific pixel-to-world scale before publishing positions. Angles use radians. Mesh instances submit position, Euler rotation and scale. The camera transforms right-handed view coordinates into Vulkan's `[0, 1]` depth range.

SDL input is sampled before stepping. Jump presses are latched until a simulation tick consumes them. The scheduler keeps a rational frame rate using accumulated wall-clock nanoseconds, caps catch-up at 250 ms, and exposes an interpolation fraction. Render submission runs independently and uses FIFO presentation. Pausing clears pending simulation time, and fixed presentation ticks continue to let the free camera move. A single step advances one simulation frame, and reset refreshes both snapshots and sprite history. Camera settings and representation switches affect presentation only.

## Renderer lifetime

The Vulkan implementation owns its instance, SDL surface, device, swapchain and per-image presentation semaphores. A frame fence gates command, depth, and virtual-target reuse, while an acquired image gates reuse of its presentation semaphore. Swapchain recreation waits for the device and rebuilds its image views, depth attachment and framebuffers. Atlas upload and release happen between frames. The renderer stages pixels once, caches descriptors for both filters, and reuses its sprite pipelines and unit quad. It releases ImGui preview descriptors before destroying the images or shutting down the UI. Debug builds enable the Khronos validation layer when present. Timestamp queries report the previous GPU command interval when the selected queue supports them. [Render passes and scaling](SpriteIn3D.md)

See [Scene reconstruction](SceneReconstruction.md) for adapter behavior and [Rendering modes](RenderingModes.md) for the available configurations.
