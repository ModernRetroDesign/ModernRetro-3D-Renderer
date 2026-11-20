# Pixel-art processing

Transparent RGBA output supports 2–256 channel quantization levels, supplied RGB palettes up to 256 colors, ordered Bayer dithering, isolated edge cleanup, alpha threshold and integer nearest upscale 1–8. F10 exposes these options and editable palette colors. Processing is deterministic; alpha stays separate from RGB palette selection.

Cleanup is an optional local image operation, not animation or gameplay inference. Upscaled frames must still fit the 1,024-pixel atlas bound. An all-transparent result is rejected. Inspect preview framing, palette and animation before export.

Metadata retains processing parameters, content digest and the completed bake's author/license/source. Editing the currently selected model cannot relabel an earlier result. Native RGBA is lossless runtime data; TGA provides transparent external interchange. Tests cover transparency/frame borders, coordinates/pivots, timing, reproducibility, processing, cancellation, unknown clips and confined export. No proprietary image library, AI recoloring or network dependency is introduced. [Baker](SpriteBaking.md).
