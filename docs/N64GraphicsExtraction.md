# N64 graphics extraction

`N64GraphicsExtractor` implements the common `IGraphics3DExtractor`. Its capability report distinguishes the verified MRR task path, verified RDP screen primitives, the supported RGBA16 texture subset, and unsupported F3D/F3DEX/custom and other texture paths. `IN64MicrocodeDecoder` separates image recognition from decoding; additional compiled decoders can be supplied to the extractor. The default registry contains the original MRR handler.

The MRR handler verifies all 4096 IMEM bytes, task magic/version/counts, bounded command span, SyncFull completion, capture status, primitive counts, and supported RDP state. Unknown opcodes, combiners, image targets, required texture formats, overflow, partial commands and inconsistent counters reject reconstruction. Native emulation and video remain available. Unknown microcode retains screen-space raster diagnostics without world draws or a camera.

The supported task contains the actual local vertices, indices, transformed world vertices, rigid transforms, camera basis and texture bytes produced by the ROM's graphics path. CPU projection reads those submitted world positions. RSP DMA copies that task into DMEM; its original dispatcher reads the RDP start/end fields. It does not execute a Nintendo matrix/vertex microcode. The host decodes the real task data, independently checks model-to-world reconstruction and compares captured RDP screen vertices. Semantic telemetry is a separate, ROM-hash-scoped verification input.

`Graphics3DFrame` owns copied geometry and texture data, source/game frame numbers, camera matrices, raw raster observations, confidence, provenance, unsupported counts and reconstruction error. `GeometryDraw` carries explicit model-space geometry, source ID, bounds, visibility, material and stable geometry/texture signatures. Triangle cross products produce normals with inferred provenance; native normals are not claimed.

`N64DemoDecoder` requires the exact shipped ROM digest and telemetry layout. It compares committed positions and camera data against captured graphics before adding player/enemy/collectible identities. The rotating prop is a geometry-only `other` object. Draw order supplies no character identity. An unmatched ROM stays in the original framebuffer path.

[Capture layout](GraphicsCaptureProtocol.md) · [Microcode scope](N64MicrocodeSupport.md) · [Geometry](GeometryReconstruction.md) · [Camera](CameraReconstruction.md)
