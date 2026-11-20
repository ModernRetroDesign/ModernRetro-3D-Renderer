# Development roadmap

| Milestone | Scope |
| --- | --- |
| 1 | SDL3/Vulkan foundation, deterministic 2D mock, scene snapshots, camera, overlay and tests |
| 2 | Sampled sprite atlas, clip playback, sprite billboards, world-space depth occlusion, and visual mode switching |
| 3 | Original free-roaming 3D mock scene, X/Y/Z movement and collision, directional sprite characters, contact shadows, mesh/sprite switching |
| 4 | JSON schemas, asset registry, retro presets, validation and safe reload |
| 5 | SameBoy adapter, homebrew input and framebuffer, game-specific extraction and reconstruction |
| 6 | ares evaluation and one tested console adapter, then incremental coverage |
| 7 | PBR, dynamic shadows, reflections, particles, post-processing, and optional ray tracing |
| 8 | Graphics and camera extraction for one early 3D platform, verified with original content |
| 9 | Profile and asset editors, memory and geometry inspection, and export |
| 10 | Stabilization, release license review, distributable examples and free public release |

## Next implementation task

Evaluate one pinned ares core in a headless harness with original, license-compatible test content. Establish the core's build and distribution boundary before linking it, then verify input, timing, reset, framebuffer delivery and read-only memory evidence. Use the established adapter and decoder interfaces for any additional capabilities the selected core can verify.
