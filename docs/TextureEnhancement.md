# Texture enhancement and palettes

Art Direction uses existing `RgbaImage`, sprite atlases, profile assets, worker
preparation and sRGB/data GPU uploads. It creates derivatives; source files are
never resized in place. Original emulator video remains available. Neither
interpolation nor Scale2x recovers missing authentic artwork.

## Processing

`ArtTexture.hpp` exposes nearest, bilinear, Catmull–Rom bicubic, exact area
resampling and an independent scalar implementation of Scale2x. Nearest supports
1–8 integer factors including 3; smooth/area methods also accept explicit positive
width/height. Scale2x accepts 1/2/4/8 only, with repeated 2x passes. Unsupported
combinations fail before activation. The engine dimension ceiling is 4096, further
bounded by actual GPU capability, processing memory and the existing profile
decoded-asset budget. A dimension ceiling is not a promise that every square image
fits every configured budget.

Color resizing decodes sRGB, weights by alpha, filters in linear RGB and re-encodes
straight alpha. Premultiplied input can be explicitly unpremultiplied first.
Alpha cleanup, 3x3 alpha-weighted noise reduction/unsharp filtering, exposure,
contrast, saturation and optional outlines precede palette enforcement. Data maps
reject color operations; normal resizing normalizes filtered vectors. Clamp/wrap
edges are explicit. Outline expansion is clipped to the existing frame rectangle;
it does not grow gameplay/display bounds or invent atlas padding.

Palette analysis counts visible RGB colors and frequency. The dominant palette
is the deterministic frequency ranking with RGB ties, not a perceptual optimal
quantizer. Unique-color analysis has a 262,144-color cap. Palette import/export
uses `mrr-palette` v1 JSON with 1–256 unique RGB triplets. Alpha is separate and
transparent pixels do not consume a palette entry. Nearest approved-color mapping
supports no dither, ordered Bayer and Floyd–Steinberg error diffusion. No color
operation follows palette enforcement. Monochrome and 8/16/32-bit-inspired presets
are technical art choices, not emulated hardware restrictions.

## Atlases

Frames are processed independently; rectangles and physical pixel pivots scale
together. Logical/source/visual dimensions, normalized pivots, clipping, offsets,
animation times, directional indices and actor mappings retain their meaning.
Packed atlases reject arbitrary layout changes, mipmapping and bitmap-font
processing. Font atlases retain authored readability. Scaled metadata and pixels
are published together. Source rectangular padding stays in its scaled position;
processing never repacks frames. Existing oversized sprites are not reduced to
hardware bounds. Explicit appearance-level physical pixel pivots are scaled too.

## Formats and limits

Local batch inputs are bounded raw straight RGBA8 plus optional existing atlas
JSON. Existing authoring/profile loaders retain their supported PNG/atlas paths;
batch processing does not add a general PNG decoder. Output is raw RGBA8, top-left
32-bit TGA and JSON. Normal/ORM/height data is linear UNORM; base/emissive is sRGB.
No BC/DXT/ASTC/KTX compression reader, float image format, learned detail generator,
xBR implementation or mandatory cloud service is added. Existing alpha-weighted
mip generation remains the single GPU mip path; generated data maps default to
level zero. Palette-limited and normal images reject requested mip generation
until palette-preserving and normal-renormalizing mip chains are available.
No unsupported compressed source is advertised as decoded artwork.

Processing uses a conservative 128 MiB default work budget; a batch retains at
most half for input images and checks each operation's working set. Preview checks
source/outputs/maps/comparison images together. GPU installation remains subject
to the renderer's existing texture-count limit; a failed preview preserves the
previous complete preview. Limits are explicit errors, not native game blocks.

## Batch example

```text
mrr_art_batch profiles/assets/art profiles/assets/art/job.json out/my-art-cache
```

The job is `{"type":"mrr-art-job","version":1,"assets":[...]}`. An asset names
`id`, confined relative `file`, `width`, `height`, optional `atlas`, `texture`,
`maps`, `heightMap`, `roughnessMap`, `metallicMap`, `aoMap`, `emissiveMap` and
`provenance`. Texture `resample` values are nearest=0, bilinear=1, bicubic=2,
area=3, Scale2x=4; `channels` are sRGB=0, linear=1, normal=2; `dither` is
none=0, ordered=1, diffusion=2. See the owned job for a complete example.

Each immutable cache folder contains base output, optional maps/atlas, and a
manifest with source dimensions/hash, exact settings, mask identities, source
rights/history, output byte hashes, methods, review status and timings. The hash
is explicitly noncryptographic FNV-1a64; it detects ordinary content/configuration
changes and is not an authenticity or licensing proof. Cache reuse verifies
configuration and recorded output bytes. A corrupt immutable entry fails visibly
and is not silently overwritten. A new source/configuration gets a different
folder; unaffected assets remain cache hits. Cancellation retains completed
entries and removes only owned incomplete staging directories. No source asset,
save, ROM or BIOS is deleted or overwritten.

See [material semantics](MaterialCandidates.md), [workspace and profiles](ArtDirection.md)
and [algorithm/dependency audit](ArtDirectionLicensing.md).
