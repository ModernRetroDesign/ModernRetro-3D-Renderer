# PS1 GPU command capture

`cmake/AresNative/CMakeLists.txt` creates checked overlays against the unchanged v148 source. Every insertion requires an exact, unique source anchor. Multiple insertions in one source compose within a configure run. The native hook declarations live in `adapters/ares/MrrPs1Hooks.hpp`.

| Observation | Pinned source | Meaning |
| --- | --- | --- |
| GP0 word | `ps1/gpu/gp0.cpp::writeGP0` | CPU and DMA words in actual parser order, including upload payloads |
| Complete primitive | `ps1/gpu/renderer.cpp::Renderer::queue` | Effective pre-raster `GPU::Render` state before submission |
| Ordering-table link | `ps1/dma/channel.cpp::transferChain` | Actual RAM tag address, payload length and next link for GPU DMA |
| Frame seal | `ps1/gpu/blitter.cpp::Blitter::queue` | Owned full VRAM and CPU capture buffers sealed under the native display lock |

`NativePs1.cpp` serializes explicit little-endian words rather than exporting C++ object layouts. `ps1-gpu` holds at most 512 records of 64 words. Words 0–2 are opcode, preceding GTE count and GP0 end-word offset; 3–19 contain dither/mask flags, blend mode, draw area, signed draw offsets, texture depth/page/CLUT and effective texture-window masks/offsets. Words 20–22 hold vertex count and rectangle size. Four vertex slots begin at word 24 with stride 8: signed screen X/Y, RGB24, U/V, then reserved words. Unused fields are zeroed, and uninitialized upstream vertex/UV fields are never read.

`ps1-gp0` holds 16,384 words; `ps1-dma` holds 512 address/tag pairs. `ps1-capture-state` contains eight words: enabled, seal serial, complete primitive count, complete GTE count, complete GP0 word count, complete DMA-link count, dropped count and valid protocol version (1 for a valid visible-frame seal, 0 for a blank/cleared observation). Overflow is reported and rejects verified world recovery. Blank frames invalidate prior graphics, and the Console refuses stale source-frame replacement. Disabling capture clears observations without changing input or emulated memory.

`readPs1Capture` validates sizes, record bounds, UV range and addressing fields. `Ps1GraphicsExtractor` audits complete GP0 packet lengths and upload sizes. Triangles, quads, lines, rectangles and fills retain distinct `SourcePrimitiveKind` values and source order. Quads retain four vertices even when modern raster diagnostics expose their two triangles. Flat/Gouraud color, raw/modulated texture flags and semi-transparent state remain visible. Neither a sprite nor an untextured rectangle is automatically a world object.

GP0 positions remain screen space. Only the exact original fixture can associate a world polygon with an object: its independent identity table selects an object, and each submitted screen vertex must equal an actual captured GTE output for that object's submitted world vertices. Ambiguous or missing matches reject recovery. DMA metadata supplements that check; submission order and linked-list addresses are not semantic IDs.

The native framebuffer preserves the original raster behavior. The additional `ps1-source-order` profile submits verified world triangles in captured order with depth testing/writes disabled through the shared advanced renderer. Other world profiles use modern depth. This profile does not promise exact affine interpolation, PS1 edge rules, mask behavior, semi-transparency arithmetic, or reproduction of the separate screen-only fixture strip.
