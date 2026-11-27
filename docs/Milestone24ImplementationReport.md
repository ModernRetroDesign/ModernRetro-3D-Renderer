# Milestone 24 — Texture enhancement and art direction

Date: November 22, 2026. Measured results are in
[the scalar evidence](../compatibility/art-direction-m24.json) and
[the acceptance matrix](../compatibility/art-direction-m24-acceptance.json).
The [completion audit](Milestone24CompletionAudit.md) distinguishes supported
capabilities from optional or unavailable features. The source inventory is
[recorded separately](Milestone24Files.md).

## Delivered system

The existing visual-profile registry now accepts an optional art-direction policy.
It combines reusable presets, game settings, contextual scene rules and explicit
asset overrides. The existing Vulkan renderer consumes copied presentation data;
source images and emulator state remain unchanged. The five-tab Art Direction
workspace provides texture/material/palette inspection, structured and JSON style
editing, consistency findings, asynchronous preparation, private exports, preview
and rollback. Original native presentation remains available.

Existing systems are extended: profile preparation/cache, atlas metadata,
directional and oversized sprites, metallic-roughness materials, environment
contexts, source clocks, UI/movie composition, protected package revisions and
performance diagnostics. There is no second asset/material database.

## Processing, materials and formats

Implemented algorithms are nearest, alpha-weighted linear-light bilinear,
Catmull–Rom bicubic, area downsampling and an independent scalar Scale2x
implementation. Nearest/smooth methods support 1/2/3/4/8 and arbitrary valid output
dimensions; Scale2x supports 1/2/4/8. Alpha cleanup, noise reduction, sharpening,
exposure/contrast/saturation and clipped outlines precede palette enforcement.
Interpolation changes samples; it does not recover missing HD artwork.

The dimension ceiling is 4096, subject to actual GPU capabilities, the default
128 MiB processing budget and existing decoded-profile limits. The benchmark
exercises 128 through 1024 square outputs and 512-square material candidates.
Offline inputs are raw RGBA8 and existing atlas JSON; outputs are RGBA8, top-left
32-bit TGA and JSON. Existing profile PNG support is retained. No compressed,
floating-point, model-based, xBR or cloud enhancement is advertised.

Color filtering operates in linear RGB with alpha weights and explicit
premultiplied-input handling. Data maps reject color operations. Normal filtering
renormalizes vectors. Atlas frames are isolated, rectangles and physical pixel
pivots scale together, and logical/visual sizes, normalized pivots, directions and
animation timing retain their meaning. Arbitrary atlas repacking, bitmap-font
processing and atlas mipmapping reject explicitly. Palette/normal mip requests
also reject until suitable specialized chains exist; ordinary color mips reuse
the established alpha-weighted path.

Palette tools count visible colors/frequency, rank dominant colors deterministically,
import/export approved JSON palettes, remap and quantize. No dither, Bayer ordered
and Floyd–Steinberg policies preserve separate alpha. Quantization is last.
Four-color monochrome, technical 16/32/64-color presets and unrestricted HD are
style choices, not hardware color restrictions. Frequency ranking is not a
perceptually optimal quantizer.

Material candidates include height, normalized tangent-space normal, packed ORM
and emissive maps. Height can be authored or an explicitly permitted linear
luminance estimate. AO can be authored, unoccluded or an explicit local
height-concavity estimate. Roughness and metallic use authored masks/constants or
editable category defaults; gray/bright pixels never establish physical metal or
roughness. Emission requires an explicit mask/color/intensity and optionally
pulses on the existing source clock. Height is for export/normal derivation,
without geometry displacement. All methods and review requirements are retained.
Base/emissive upload as sRGB; normal/ORM/height upload as linear data.

## Policies, context and presentation

Classic Pixel, Enhanced Pixel, Hand-Painted 2D, Stylized 3D, Modern 3D and Retro 3D
are reusable policies alongside Original. Precedence is asset, scene, game,
preset, compatible defaults. Strict profile validation rejects unknown fields,
invalid values, unregistered assets and unsupported per-asset scene post effects.
Assets sharing a GPU texture retain independent registry identities and overrides.
An isolated Original material override inherits unspecified authored properties.

Scene selection reuses available scene IDs, reviewed scalar contexts, authored
regions, environment state and cinematic state. Unknown inputs do not match.
Distinct source frames confirm a rule; pauses/repeated frames hold transitions.
Equal-priority conflicts fall back with a diagnostic. Reset/backward generations
clear transient state. No gameplay event or initial state is invented.

Parametric scene grading supports exposure, contrast, saturation, tint,
temperature, lift/gamma/gain and existing tone mapping. Palette-limited world
composition uses the existing post pass. Original native pixels and readable
final text are protected. An explicit separate movie grade uses the existing
decoded texture on the GPU; neutral settings use the original path. Fit, compare,
opacity, fades, captions, native scripts and audio/video clocks remain intact.
Decoded pixels are never destructively processed or automatically pixelated.

Existing UI profiles retain font/text contrast and styling; art UI opt-in treats
icons/tint/sampling. Existing visual/environment profiles retain lighting,
shadows, water, weather, foliage, sky, fog and reflections. Global post treatment
affects the composed world, including assets excluded from offline processing;
per-asset post masks and LUT loading are not implemented. Perspective cannot
guarantee equal apparent texel sizes at every distance.

## Authoring, analysis, caching and rights

Analysis reports resolution, palette, sampler, material, alpha and other conflicts
with evidence/severity/confidence, recommendations and reasoned exceptions.
Unavailable scale/density measurements stay unknown. Findings are heuristic
review aids. The actual workspace correction path has an end-to-end approval,
reanalysis, derivative preview, before/after and rollback check.

`mrr_art_batch` processes multiple textures, atlases and explicit material sources
into separate immutable content-addressed directories. The v1 manifest records
source/mask/configuration identities, exact settings, output byte hashes, tool
version, files, timing, material methods/review status and available provenance.
FNV-1a64 is noncryptographic change detection, not authenticity or rights proof.
Cache hits verify complete expected output sets and bytes. One changed source
invalidates only dependent outputs; corrupt entries fail rather than being
overwritten. Cancellation retains completed entries and removes owned staging.

CPU enhancement runs on workers or offline, not per game frame. GPU installation
is transactional between render calls; failures retain the previous preview.
Bounded input/working sets, output dimensions and the established GPU texture
count remain enforced. A renderer-specific video grade uses one fixed pipeline
and an 80-byte uniform, without combinatorial material shader variants.

Private style copies and generated profiles stay under ignored directories.
Material/profile exports use the existing revision/check-out format, preserve
original assets alongside derivatives and retain source/history/license metadata.
Unknown/private rights remain ineligible for portable public export. Public
fixtures are six original procedural material sets with MIT provenance.
No release/beta package or commercial asset publication is started.

## Validation and measurements

<!-- measured-results-begin -->
### Executed builds and checks

| Configuration | Result | Seconds | GPU checks |
|---|---:|---:|---:|
| Unchanged baseline Release | 99/99 | 331.72 | 41 |
| Full implemented Release | 106/106 | 356.76 | 46 |
| Full implemented Debug | 106/106 | 959.21 | 46 |
| App-free, decoder off | 28/28 | 20.35 | 0 |
| App-free, decoder on | 29/29 | 18.60 | 0 |
| Final GPU timing reporting, Debug | 1/1 | 5.56 | 1 |
| Final sampled-resource reporting, Debug | 1/1 | 5.55 | 1 |

Art core tests pass 14 cases / 6,369 assertions. Both full suites include 21
state checks; deliberately unavailable production state support is tested as a
gate, not a new rendering failure. Khronos/synchronization validation is enabled
for available Debug rendering checks, with zero reported Vulkan validation errors.
The full suites precede the final retail-runner/reporting-only refinements; the
corrected retail path passes in Release and Debug, and the final GPU reporting
path passes separate affected Debug validation. Production renderer/core code
does not change during those refinements. Builds use the unchanged local compiler,
native SDK, dependency archives and optional FFmpeg 8.0.3. Regression wall times
include other local checks and are not a controlled performance comparison.

### Owned native observations

| Fixture | Measured native frames | Frozen comparisons | Full selected physical RAM |
|---|---:|---:|---:|
| nes-ntsc | 180 | 216 | 2,048 bytes |
| n64 | 180 | 216 | 4,194,304 bytes |
| ps1 | 180 | 216 | 2,097,152 bytes |

The owned movie runs 80 ordinary boot frames plus 300 measured frames
with normal Start input: 115 movie/graded/UI frames and 133 frozen
comparisons. New art scenarios perform zero save/load operations. Frozen source
comparisons preserve the selected RAM, published native video, PCM values and
frame number at those observations; no complete CPU/device-state claim follows.

### Existing retail cases

| Existing game / profile | Native frames | Frozen comparisons | Enhanced mapped captures | Result |
|---|---:|---:|---:|---|
| Advance Wars (USA) (Rev 1) | 1800 | 40 | 0 | Original; integration mapping unavailable |
| Castlevania - Aria of Sorrow (USA) | 1800 | 40 | 0 | Original; integration mapping unavailable |
| Final Fantasy VII (USA) (Disc 1) | 1800 | 45 | 0 | Original; integration mapping unavailable |
| Ridge Racer (USA) | 1800 | 45 | 0 | Original; integration mapping unavailable |
| Super Mario 64 (USA) | 3482 | 75 | 0 | Original; integration mapping unavailable |
| Super Metroid (Japan, USA) (En,Ja) | 3122 | 75 | 0 | Original; integration mapping unavailable |
| Legend of Zelda, The - Ocarina of Time (USA) (Rev 2) | 3094 | 65 | 0 | Original; integration mapping unavailable |
| Ridge Racer (USA) / existing title-model material | 2400 | 55 | 8 | Selected mapping verified |

Total: 19,298 frames / 440 frozen comparisons. The separate Ridge
profile observes 327 mapped/decoded frames and enhances its original authored
16x16 checker to 64x64 in 8 captures. Its full selected RAM is 2,097,152
bytes. Retail save/load remains disabled. Debug repeats the same 2,400-frame
Ridge recipe with validation and the same mapped result. These use fresh loading,
ordinary existing inputs, no persistent saves and zero state operations. Old SDK
replay identities/comparisons are not reinterpreted. No commercial captures are saved.

Some initial boot checkpoints lack readable observations; their counts are
recorded and excluded from comparison coverage. No missing snapshot is counted as
a pass. The new runner initially used zero-based input indices and sampled before
publication; it now respects the existing one-based API and explicit availability.
The separate first Debug retail attempt hit a local ReShade DLL startup error;
the retained successful retry uses CTest's implicit-layer isolation with explicit
Khronos/synchronization validation retained. No renderer command VUID was found.

### Processing, GPU and resources

The owned 28-job benchmark produces 68,289,016 bytes in
2299.61 ms. Repeating the same job verifies output hashes and reuses
28/28 entries in 101.98 ms. Its original SHA-256 remains unchanged.
Asset times below include preparation and output publication, not only filter math.

| Method, 128x128 input | 2x (ms) | 4x (ms) | 8x (ms) |
|---|---:|---:|---:|
| Nearest | 18.187 | 13.688 | 45.248 |
| Bilinear | 19.364 | 68.940 | 266.574 |
| Bicubic | 54.261 | 196.955 | 777.486 |
| Area | 13.795 | 36.517 | 136.996 |
| Scale2x | 8.880 | 13.527 | 46.294 |

The 512x512 material-map stage takes 18.174 ms
(93.701 ms for the complete asset). Three 32-color 256x256 jobs
take 70.663-74.566 ms including quantization/output. The GPU fixture's
64x64 map generation sample is 0.2166 ms.

On the recorded RTX 5080, a synthetic 64-rule / 10,000-observation workload
averages 0.00029793 ms inside rule evaluation
(3.3233 ms for the loop). CPU presentation application
samples span 0.0011-0.0120 ms.
Tracked uploads total 28 / 11.1097 ms. Sampled renderer
texture maxima are 30 textures / 7,094,784 bytes, including workspace
installations. Eight preview textures are explicitly released. These are sampled
application-owned texture allocations, not all transient peaks, framebuffers,
process memory or total driver/native-core VRAM. CPU limits are checked against
the documented processing budget; long-duration leak freedom is not established.

| Owned rendering arrangement | Sampled GPU frame (ms) |
|---|---:|
| enhanced2d | 0.116256 |
| 2.5d | 0.116640 |
| 2d-to-3d-owned-geometry | 0.113120 |
| directional-sprites-in-3d | 0.103232 |
| retro3d | 0.104000 |
| enhanced3d | 0.107456 |

Paired post-pass timestamps after three captures per unchanged scene are
0.012928 ms neutral / 0.013664 ms graded. They include existing post work
and query noise, not isolated instruction cost or a general speedup. The optional
movie grade uses one fixed pipeline and an 80-byte uniform; 14 shader stages are
compiled across seven named shader programs, without style-specific permutations.
The standalone Release GPU measurement disables optional implicit/validation layers
after regressions; Debug acceptance separately enables validation. Retail timings
remain recorded observations under their run conditions, not controlled speed tests.

Source scope verification checks 40 reviewed integration files,
24 existing overlays, 3,633 unchanged ares source files and
637 unchanged SameBoy files against pinned archives. It also verifies
unchanged reviewed N64/SNES loader functions and the SNES board database. This
review gate does not prove emulator correctness.

<!-- measured-results-end -->

Earlier development failures are retained, including
restricted file-access failures, a restricted Debug PDB-manager error, an old
catalog-count expectation and the new cinematic fixture's missing normal Start
sequence. They were corrected at the test/integration boundary without emulator
changes. A palette audit separately confirmed zero out-of-palette world pixels;
the first assertion had incorrectly included ungraded window borders.

The owned demonstrations cover six rendering arrangements, seven style policies,
six material categories, eight inspector views and five workspace tabs. They
check neutral/rollback identity, actual PBR map use, material export/reload pixel
identity, independent shared-texture asset overrides, output palettes, held-clock
emission, movie grading against a scene-linear CPU oracle and unchanged decoded
frames. Native fixture checks compare full selected physical RAM, published
native RGBA, published PCM and frame number across frozen rendering operations.
They do not establish complete hidden-state equivalence, deterministic replay,
retail gameplay correctness or safe save-state continuation.

## Preservation and remaining limits

All changes are renderer/presentation/authoring scope A. Pinned ares v148,
SameBoy, native integration/overlays, firmware, games, existing licenses/notices,
old profiles and M23.7 evidence remain unchanged. Six previous battery files and
four official standalone state files match recorded SHA-256 values. The 975-file
baseline source checkpoint is retained. New art tests perform zero state
operations. Production N64 and retail PS1 save/load stay unavailable; the prior
limited owned-executable PS1 gate is preserved without extending its qualification.

No accurate physical material recovery, universal artistic consistency, general
retail world/character mapping, compressed-image support, freehand painting,
geometry AO, displacement, LUTs or model-based enhancement is claimed. Existing
retail mapping restrictions are integration limitations, not blocked games or
newly diagnosed emulator defects. Existing native restoration restrictions remain
separate from rendering acceptance.

Milestone 25 priorities: expand reviewed asset/scene mappings for the existing
retail library; improve category-aware reports and measured density observations;
add optional format-aware image/mip authoring with explicit semantics; collect
longer sustained memory/performance evidence and artist review; consider optional
LUT/palette tools only with reproducible color validation. Emulator repairs and
production N64/PS1 restoration remain outside this rendering roadmap.

See [texture/batch details](TextureEnhancement.md),
[material semantics](MaterialCandidates.md), [workspace/policies](ArtDirection.md),
[analysis limits](ArtConsistency.md) and [licensing](ArtDirectionLicensing.md).
