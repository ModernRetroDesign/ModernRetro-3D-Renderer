# Texture extraction

Milestone 9 verifies the original game's **8×8 RGBA16/RGB5551**, point-sampled, clamped texture. The host checks the real RDP SetTextureImage address/size, load/render tile descriptors, LoadBlock, tile size, combiner/state and textured triangles. It converts the exact big-endian texels copied with the task into RGBA8. Original albedo uploads use the renderer's existing sRGB texture path. The native ROM explicitly enables RGB texture math; leaving RDP conversion bits at reset values incorrectly applies YUV conversion even to this path.

| Feature | Current N64 status |
| --- | --- |
| Fixture RGBA16, 8×8, point sampling | Verified |
| Fixture LoadBlock/render tile and clamped UVs | Verified |
| General TMEM histories and overlapping tile uploads | Unsupported |
| Other RGBA16 dimensions, RGBA32 | Unsupported |
| CI4/CI8 and TLUT/palette changes | Unsupported |
| I4/I8, IA4/IA8/IA16 and YUV | Unsupported |
| General mirrored/wrapped or filtered RDP sampling | Unsupported |

The native texture uses affine screen interpolation; Vulkan source meshes use ordinary perspective-correct UV interpolation. The source triangles' UV orientation and original checker colors are retained, while fine sample placement/dither can differ. Unsupported required texture state makes reconstruction partial and retains the native framebuffer path.

Texture identifiers include format/dimensions and content signature. The persistent microcode decoder reuses an unchanged CPU conversion; changed texel content invalidates it. `GeometryPresentation` reuses unchanged GPU uploads and invalidates changed content; its bounded cache evicts unused entries between frames. General palette-driven invalidation awaits a verified CI decoder. Missing or unsupported source texture data is never advertised as a verified converted texture.

`MeshState` supplies the original texture key to the existing profile registry. The N64 modern themes use an explicit instance-scoped material/texture rule for prop ID 10, preserving its source mesh. An author can select a source texture key in the existing inspector and create a narrower scene/instance rule. The original industrial replacement texture is project content. No commercial texture extraction or redistribution is included. [Authoring](GraphicsAuthoring.md) · [Materials](PBRMaterials.md)
