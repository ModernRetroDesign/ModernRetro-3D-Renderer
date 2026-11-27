# Development roadmap

Current position (November 22, 2026): M1–24 have bounded, fixture-specific
implementation and acceptance evidence. The post-M24 audit is the current
capability inventory. Milestone 25 project/package/recovery implementation is in
progress; its plan is [Milestone25Plan.md](Milestone25Plan.md).

The numbered table below is the early historical outline, not the final sequence
or a claim that optional ray tracing/public release is complete. Refer to
[DEVELOPMENT_STATUS.md](../DEVELOPMENT_STATUS.md) for measured current behavior.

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

## Historical initial integration task (superseded)

The initial pinned ares evaluation has been completed. Current integration uses
the established v148 pin and exact capability gates. Subsequent work must not
repeat that evaluation by adding/upgrading cores or modifying hardware behavior.
