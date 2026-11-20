# PS1 VRAM and textures

The PS1 core owns 1 MiB of VRAM: 1024 by 512 little-endian 16-bit words. `NativePs1.cpp` copies it under `gpu.vram.mutex` at the same native display-copy boundary. `decodePs1Texture` in `src/emulation/Ps1Graphics.cpp` is independently testable and supports:

| Depth | Addressing |
| --- | --- |
| 4-bit indexed | Four packed indices per VRAM word; 16-entry CLUT |
| 8-bit indexed | Two packed indices per word; 256-entry CLUT |
| 15-bit direct | One RGB555 texel per word, red in bits 0–4 |

Effective texture-window masking and offsets precede lookup; addresses wrap in 1024 by 512 VRAM. RGB5 expands by bit replication. Word zero is transparent; `0x8000` remains an opaque black color sample with the semi-transparency flag available separately. Exact bit-15 conditional PS1 blend arithmetic is not reproduced by the modern renderer.

Conversion uses the sampled UV envelope, including rectangle size, rather than converting every full page. Content identities include decoded pixels and dimensions; palette mutation changes identity. The extractor limits a frame to 16 unique converted textures and reports excess/unsupported textures. The renderer owns uploads and retires unused cached textures between frames. This is content-based caching, not a GPU dirty-page tracker.

The frame VRAM image cannot recover intermediate versions of a texture overwritten after its primitive submission. GP0 auditing records upload rectangles and conservatively rejects intersecting later writes. Reserved depth 3, visible framebuffer feedback and unresolved later texel/CLUT overwrites are unsupported. VRAM-to-VRAM and readback commands remain inspectable raw words but are reported as unsupported reconstruction transfers. The fixture changes its palette before submitting CLUT primitives, so the captured frame palette represents those draws.

The game uses separate direct-color scenery/robot pages, a 4-bit textured quad, an 8-bit textured rectangle and a changing CLUT. Tests cover indexed/direct decoding, transparency, `0x8000`, texture windows, palette changes, unsupported depth and missing VRAM. Native video is available whenever a texture cannot be reconstructed.
