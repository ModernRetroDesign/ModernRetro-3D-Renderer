# PS1 debugging

F8 opens the existing Console memory and graphics tools. For `ps1`, the graphics window uses the common recovered scene inspector plus PS1-specific views:

- Complete GP0 primitive selection with source order, command offset, preceding GTE count, screen positions, colors, UVs, texture depth/page/CLUT, draw area/offset and blend flags.
- RTPS/RTPT PC/instruction/sequence with all before/after GTE control and data registers.
- Actual GPU linked-list DMA tag addresses, lengths and next links, plus the bounded raw GP0 word stream.
- Full VRAM/CLUT row/column preview and converted source textures.
- Explicit confidence, world/camera provenance, dropped/unsupported counts, normals, wireframe, selected triangles, axes, bounds and original camera frustum.

The generic memory region selector, watches and byte comparisons work for CPU RAM, scratchpad, VRAM and capture records. The normal profile inspector resolves rule precedence and saves instance/material/authored classification changes using the existing transactional flow. Presentation free/orbit cameras operate only over available verified geometry.

Capture data is owned and read-only. Malformed state counts, packets, UVs, GTE inputs, metadata identities and raw GP0 commands are rejected by tests while native video remains readable. Unknown marked executable hashes retain raw diagnostics without semantic mappings. A real independent MIPS-I test enables display, waits/acknowledges three VBlanks, then disables it; blank frames invalidate prior observations. The renderer and inspector reject stale source-frame geometry. Unsupported feedback or intermediate texture versions are reported instead of receiving fabricated reconstruction.

GPU, GTE and VRAM capture timing fields are separate from core execution, snapshot copies, texture conversion, geometry/semantic extraction, scene preparation and Vulkan timing. The inspector can be expensive because it requests owned diagnostic copies; performance smoke measurements exclude its rendering. See [status](../DEVELOPMENT_STATUS.md) for the actual benchmark method and values.
