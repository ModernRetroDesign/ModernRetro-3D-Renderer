# Shared N64 / PS1 3D architecture

Both integrations implement `IGraphics3DExtractor` and publish owned `Graphics3DFrame` values through `FrameState`. They share coordinate-space/provenance/confidence types, cameras, geometry draws, CPU mesh data, source IDs, materials and renderer-owned caches. `GeometryPresentation` submits source geometry before `ProfilePresentation` resolves replacements. Instance rules suppress only matched source objects or decorate their materials without resetting emulation.

| Stage | N64 | PS1 |
| --- | --- | --- |
| Emulator | Pinned ares N64, private paraLLEl-RDP | Same pinned ares PS1, software GPU |
| Observation | RSP DMA, RDP enqueue, VI | GP0 parser/Render submission, RTPS/RTPT, DMA links, blitter |
| World recovery | Recognized original RSP protocol | Explicitly metadata-assisted GPU/GTE association |
| Raw coordinates | RDP screen edge anchors | GP0 screen triangles/quads/lines/rectangles |
| Textures | Scoped RGBA16 protocol | RGB555 and 4/8-bit CLUT, window addressing |
| Presentation | Shared Vulkan mesh/sprite/hybrid profiles | Same renderer, plus ordered world submission policy |

`SourcePrimitive` retains raw primitive identity and order independently of world `GeometryDraw`. `CapturedTexture` supports multiple content-addressed source textures; older single-texture N64 fields remain compatible. Optional `sourceOrderDraws` supplies ordered world geometry. `RenderScene::preserveMeshOrder` uses existing advanced pipelines with depth disabled and skips material sorting; normal scenes retain their previous sorting/depth policy. This is a common rendering option, not a separate PS1 Vulkan renderer.

GPU ownership stays in the application renderer. Snapshots never hold application Vulkan handles; PS1 creates no native Vulkan context, while N64's native context remains private. CPU snapshots, previous/current frames and caches have bounded ownership. Missing, stale or unsupported captures leave native framebuffer presentation available. Raw screen primitives never acquire invented world coordinates or cameras.

Presentation cameras, animation, directional sprites, materials/textures, PBR lighting/shadows/HDR, inspectors, mapping precedence and save-copy transactions remain shared. Gameplay belongs exclusively to each emulated program. See [N64](N64Integration.md) and [PS1](PS1Integration.md) for their distinct scopes.
