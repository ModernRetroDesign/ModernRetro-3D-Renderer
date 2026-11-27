# Milestone 23 implementation and measured scope

The environmental presentation framework is implemented. It reuses the existing
Vulkan, scene, particle, PBR, shadow, audio, cinematic and authoring systems.
Acceptance is scoped: native save-state/rewind is unavailable, the owned game's
water/climate regions are authored, and retail world/environment semantics remain
unverified. The [63-row audit](Milestone23CompletionAudit.md) records these limits;
this is not an unqualified pass of all critical end-to-end tests.

## Architecture and authoring

`EnvironmentData.hpp` defines presentation data; `Environment.hpp` and
`src/environment/` implement context, strict profiles, deterministic rules,
transitions, bounded assets and scene augmentation. `ConsoleEnvironment` connects
existing read-only observations, the mixer and draft tools. `EnvironmentDemo`,
`EnvironmentAcceptance` and `EnvironmentRetailAcceptance` provide separate owned
showroom, unchanged-native-game and private retail qualification paths.

Profiles bind system/backend/revision/content SHA-256. Fields retain confidence
and provenance. Verified-game rules precede explicit user selection, user rules,
compatible packs, permitted inference and safe default. Conflicting equal-tier
rules return the safe state. Confirmation counts distinct source frames;
transitions use rational native frame time. Pause/repeated frames do not advance
effects. Generation changes, backward frames and scene changes invalidate stale
transients without writing emulator state. Geometry needs a verified current-frame
packet and camera; a selected model or authored region cannot establish native
world/water/weather semantics.

The version-1 [schema](../profiles/schemas/environment-profile.schema.json) supports
guards/fields, regions/shelters, rule tiers, transitions, sky/water/weather/wind,
foliage/decals/material selection, lighting, audio and quality budgets. Unknown or
duplicate keys, invalid bounds/references, incompatible bindings, unsupported audio
policies and unsafe paths fail before activation. Documents/editor text are capped
at 256 KiB; one preparation worker has a 32 MiB decoded profile budget and a bounded
24 MiB cubemap conversion workspace. GPU installation is transactional between
renders. The panel queues changes; it never clears live GPU resources in a render
callback. Repeated preparation does not publish obsolete epochs.

The console panel supplies structured controls, strict JSON editing, preview,
debug volumes, protected private Save As, revert and seven authored biome presets.
Generated profiles stay below the ignored private profile root. Three public
environment profiles, original six-face orientation art and synthesized thunder
are included with provenance and a reproducible generator. See
[profile guide](EnvironmentProfiles.md) and [rendering guide](EnvironmentRendering.md).

## Rendering and audio

Water uses an authored subdivided plane, analytic source-time waves/normals,
Fresnel/PBR environment reflection and sorted transparency. Supported hardware
writes surface metadata for bounded depth/foreground-checked distortion of the
already-composited screen color. Low quality/unsupported blending falls back.
Thickness-based shoreline shading is approximate. Reflection is environment-only,
not live scene mirroring, planar reflection or ray tracing. Glass/ice share these
documented transparency limits.

Underwater presentation combines camera-associated or explicit authored immersion,
color attenuation, fog, distortion, analytic caustics and bubbles. The decoded
camera crosses an immersion fade; independently authored/free/cinematic camera
tracks require their own mapping and qualification. No native water/swimming,
collision or physical scattering is added.

Sky supports procedural gradients, configurable sun/moon/stars and day/night
parameters, panorama assets and six-face conversion to the existing panorama
sampler. Clouds are an analytic wind-advected pattern. Distance/height haze is not
volumetric fog. Sky is drawn before geometry and transparent effects.

Rain/snow/dust/bubbles are bounded deterministic world/screen fields with authored
shelters. The shared wind settings deform foliage consistently in visible/shadow
passes, preserving roots and conservative culling bounds. Seeded foliage uses
approved regions, quality/count/distance limits and player visibility exclusion;
it adds no collision. Ground decals require verified source-event provenance,
have bounded lifetime/count/fade/bias, and project only onto observed horizontal
terrain tops. Initialization/recovery primes event deduplication. An authored melee
ground mark does not prove a weapon impact or footprint.

Selected materials gain wetness, roughness/darkening, top-facing snow tint,
UV scrolling, emission and transparency through existing PBR. Enhanced 2D supports
explicit screen overlays over an unchanged native underlay; 2.5D/3D use available
geometry/camera. Unknown world requests retain Original. New low-alpha environment
sprites explicitly disable the existing sprite cutoff; old sprite policy remains.

Environment ambience uses a separate group in the existing M21 mixer. Exiting
restores prior filtering; underwater treatment combines with the user's existing
settings. Source-clock lightning/thunder is deduplicated and obsolete events are
discarded after discontinuities/fast-forward. Reduced flash is the default.
Original native PCM is never suppressed by environment profiles. Existing audio
selection, M22 cinematic priority and final M20 UI composition remain authoritative.

## Owned native demonstration

`--environment-demo` is an explicitly renderer-authored showroom, not a native
game. `--environment-n64-demo` uses the unchanged original N64 game, exact SHA-256
`88e9918ce849728b877b6a509b8ef60f23346d69a14304d15e42868a00e188d2`, through pinned
ares v148 revision `0aafd85789215e84e1e43415c07d4c88461b7899` and the existing
`mrr-n64-demo` decoded contract. Its pool, climate, foliage and underwater state
are authored over verified positions/world/camera; native swimming is unverified.

After 18 ordinary neutral boot frames until the first verified world packet,
the native smoke executes 480 frames: left 0–79, right 100–179, primary at 185,
camera-right 200–204, otherwise neutral. All 480 have verified world and directional
sprites; 85 have water and 317 weather. Each frozen before/after-render comparison
covers all exposed 4,194,304 RDRAM bytes, published native RGBA/PCM and source frame.
All compare exactly. This is the same initialized execution; hidden state,
cross-run determinism and save-state equivalence are not covered.

Twelve frozen-frame profile reload cycles retain exact native observations and
stable counted mesh/texture counts and bytes. Explicit unload releases resources;
a clear queued during rendering is verified to execute afterward. Authoring UI is
also rendered. These short tests do not establish process-wide leak freedom.

## Local retail qualification

Seven existing private recipes execute fresh normal loads with ordinary inputs,
no save root, no forced initialization and no native state edits. These are
same-execution observation/presentation comparisons, not deterministic replays.

| Local game | Frames | Available full-RAM comparisons | Unavailable RAM reads | Image sets |
|---|---:|---:|---:|---:|
| Advance Wars | 1,800 | 1,799 | 1 | 15 |
| Castlevania: Aria of Sorrow | 1,800 | 1,799 | 1 | 15 |
| Final Fantasy VII, Disc 1 | 1,800 | 1,571 | 229 | 12 |
| Ridge Racer | 1,800 | 1,571 | 229 | 12 |
| Super Mario 64 | 3,482 | 3,433 | 49 | 28 |
| Super Metroid | 3,122 | 3,122 | 0 | 21 |
| Ocarina of Time, Rev 2 | 3,094 | 2,985 | 109 | 25 |
| Total | **16,898** | **16,280** | **618** | **128** |

All cases pass. Every frame preserves published native RGBA/PCM/frame/metadata
and all available exposed main RAM. Unavailable startup reads retain their error
and availability; they are not counted as successful RAM comparisons. At sampled
visible frames, Original, unknown-world fallback and restored Original have exact
captured RGBA equality. A neutral enhanced-2D underlay permits RGB absolute-channel
difference sum at most 12 per pixel for HDR intermediate rounding. Rain separately
requires more than ten changed pixels; underlay differences do not count as rain.

Retail context stays unknown. Weather is explicitly authored screen rain; reliable
water/weather/level/camera mappings, reconstructed retail world alignment and free
camera acceptance are unavailable. A fused native HUD cannot be independently
graded without a reviewed mask. No commercial image, ROM, BIOS, save or memory dump
is exported. Case identities, paths, scalar reports and failed attempts stay private.
Earlier PS1 replay/startup evidence is retained, with no upstream bug/fix claim.

## Performance and resources

Measured Release hardware: NVIDIA GeForce RTX 5080. The owned frozen showroom uses
a 1152×720 window, 320×200 logical scene and integer-fit 960×600 viewport. Each case
has four warmup frames and 32 samples. CPU includes controller and scene copy/append;
GPU queries refer to the preceding render of the same case. Validation is disabled
for these Release measurements. These are small fixture costs, not retail FPS or
physical display latency claims.

| Case | CPU prepare mean ms | GPU mean ms |
|---|---:|---:|
| Baseline | .004294 | .053012 |
| Procedural sky | .004237 | .067670 |
| Cubemap converted to panorama | .004691 | .078619 |
| Water | .005788 | .076704 |
| Water without refraction | .006197 | .076191 |
| Water without environment reflection | .006850 | .076917 |
| Underwater | .017094 | .072583 |
| Rain and wind | .026712 | .070903 |
| Snow | .029488 | .071219 |
| Foliage | .021256 | .116169 |
| Foliage without wind | .021606 | .117343 |
| Source-event decals | .016953 | .071903 |
| Foliage low / medium / high / ultra | .011328 / .016972 / .022109 / .021547 | .072143 / .096258 / .117121 / .126662 |

Tiny reflection/refraction/wind deltas are within noise and establish no speedup.
Foliage's 400 configured instances produce 1,218 visible/shadow pass instances in
the high case. Counted resident resources are 95,052 mesh bytes, 730,624 texture
bytes and 33,816,576 target bytes; no sampled mesh/texture uploads occur.
These are whole-fixture resident totals, not incremental M23 allocation costs.
Native reload working set rises 552,636,416→559,779,840 B (observed peak
562,479,104); private commit 1,182,507,008→1,190,903,808 B (peak 1,193,672,704).
These process totals are not allocation attribution or a multi-hour leak test.
Physical low-end hardware and long sessions remain unqualified.

## Verification and delivery

The pre-change M22 Release baseline passes 74/74. Final M23 Release passes 78/78
(262.96 s; 36 GPU tests). Final full Debug passes 78/78 (954.39 s; 36 GPU tests),
with Khronos/synchronization validation enabled and no reported VUID/validation
errors. The controller suite passes 19 cases/1,809 assertions.
App-free Release passes 26/26 without FFmpeg (15.71 s) and 27/27 with the audited
decoder (15.79 s). The latter uses the ordinary runtime search path after correcting
single-configuration DLL staging; its earlier 26/27 failure and explicit-SDK-path
27/27 diagnostic rerun are retained. Multi-configuration runtime staging is unchanged
and verified. All seven extracted-package checks pass: profile, N64, PS1, cinematic
NES, cinematic N64, environment showroom and environment native N64. The final
Release binary also repeats all seven private retail cases successfully, with the
same frame/RAM-availability/image totals above.
New controller/schema tests and two GPU/native smokes
join all prior native/2D/N64/PS1/SameBoy/extraction/reconstruction/replacement,
audio/cinematic, scope, privacy and packaging tests. Debug uses Khronos plus
synchronization validation. Failed checkpoints remain retained; see
[integration findings](Milestone23IntegrationNotes.md).

New files are the two environment public headers, three `src/environment` units,
four application environment components, controller/schema tests, schema/three
profiles, owned environment assets/generator, sky shaders and M23 documentation.
Existing edits extend scene/material/audio data, Vulkan passes/shaders, console
session/audio/main integration, build/release allowlists and audio tests. No
existing adapter, core/overlay, extraction decoder, original homebrew/fixture or
existing license text is modified. Source inventories record the exact file set.
Relative to the preserved 901-file M22 checkpoint, this adds 36 files and changes
27 existing files, including README/status and the decoder runtime staging rule.
Rendering, rules, assets and audio
presentation are class A; existing read-only observation/lifecycle and host heap
storage/runtime staging integration are class B. No new core source instrumentation
is introduced. The only change after the full native/GPU suites is the narrow
single-configuration decoder DLL staging correction, qualified separately with
the ordinary runtime search path; multi-configuration staging is unchanged.

No runtime dependency is introduced. ares, SameBoy, FFmpeg and all other pins and
existing licenses/notices remain unchanged. Release packaging retains dependency
notices, FFmpeg matching source/build materials and its LGPL subset boundary.
Original new content uses the project MIT license. Generated profiles/private
evidence are excluded by the explicit public allowlist. All delivery is local;
no commit, upload or publication is implied.

The fresh local runtime archive contains 356 entries (23,656,073 bytes), including
302 public allowlist entries. Independent verification checks all manifest digests,
both unchanged native DLL identities and 243 text/data files for private absolute
paths, with owned cartridge binaries classified as binary. Its SHA-256 is
`335269afa44bcd13ac3d8081634e452a8e87a4082393ca697a7fae07a6dd137c`.
All nine new environment asset/identity files regenerate byte for byte. All six
prior private save payload hashes remain unchanged. The final pinned-source gate
checks 39 reviewed integration files, 24 overlays, 3,633 ares and 637 SameBoy upstream
files, three N64 media functions, 21 SNES media functions and the SNES board database.
The local final source checkpoint preserves all 901 baseline paths plus 36 new
paths, with raw SHA-256 inventory and verified ZIP members. Its private inventory
records every added/modified file; all original protected fixtures and existing
license/notice texts retain their baseline hashes. No prior evidence is removed.

## Remaining limits and later priorities

Native save/load-state and rewind are unavailable on current interfaces. Generation
and backward-frame tests verify presentation recovery only. Critical A and F need
independently verified native water/environment mappings; critical D cannot pass
without a separately authorized suitable upstream interface. No emulator repair
or forced state is a substitute. Retail collision/physics remains native-owned.

Further work should qualify per-game context/camera data, long-session resource
behavior and lower-end hardware, improve documented transparency/decal surface
limits, and then scope Milestone 24 style/texture consistency separately. No M24
implementation is included here.
