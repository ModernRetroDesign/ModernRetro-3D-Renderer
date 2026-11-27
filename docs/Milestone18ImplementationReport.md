# Milestone 18 implementation and measured acceptance

November 20, 2026 (local date). Milestone 18 implements an emulator-driven
character presentation pipeline: bounded skeletal glTF/GLB import, CPU reference
and Vulkan skinning, frame-associated playback/blending, compatible-rig retargeting,
root protection, attachments, verified per-instance replacement and exact skeletal
directional baking. The existing profile, sprite, reconstruction and authoring
systems are extended. [Guide and actual APIs](CharacterPresentation.md) /
[65-criterion audit](Milestone18CompletionAudit.md) /
[baseline and plan](Milestone18Plan.md).

The native N64/PS1 acceptance includes multi-frame retargeted Character-panel
preview, joint markers, profile round-trip and source-authority checks. The
results below distinguish measured functionality from unavailable retail mappings.

## Baseline and boundaries

Before changes, both builds succeed and Release passes 50/50 (132.68 s), Debug
50/50 (310.40 s). The preserved source archive is `out/m18-baseline-source.zip`,
SHA-256 `41373ee77e9b38990bd404c215d631bfffc884fbfca49a7646d60a70ba5d5073`.
The private per-file inventory has 639 entries. Preexisting uncommitted M15–17,
licensing and release-packaging work is retained.

All implementation changes are presentation/reconstruction (A) or integration
through existing interfaces (B). Seventy-six protected baseline source/license/pin
files compare unchanged. The independent gate verifies 24 integration files,
24 observer overlays, 3,633 pristine ares files and 637 pristine SameBoy files.
No emulator, adapter, decoder, original-homebrew or commercial-game source was
modified. No core was added/upgraded and no initialization/RNG/replay comparisons
were changed.

ares remains v148, commit `0aafd85789215e84e1e43415c07d4c88461b7899`;
SameBoy remains 1.0.5, commit `ea667ad79aa28409f034b1fd6da7304e1844750d`.
The active ares DLL remains SHA-256
`acea0571e05b6e766a88b4d42f7265b0870c90d953d268896a2b499ea66a4d60`;
SameBoy DLL remains
`1accc1351650ac38772974098b43e38cacd2cca6ffbae9b10bfa1cf5011f807b`.
Earlier SDKs, failed replays and evidence are preserved. PS1 stays experimental.

## Implemented behavior

| Before | M18 change | Verified result and boundary |
|---|---|---|
| Static glTF explicitly rejected animation/skins | Separate bounded skeletal glTF/GLB reader, node tree, skin, inverse binds, weighted primitives and TRS clips | Original two-rig assets, five primitives/two materials, nine clips; malformed input rejected. One scene/skin, four influences, LINEAR/STEP and positive transforms. |
| No skeletal evaluator | Quaternion sampler, snapshot controller, CPU reference and GPU vertex/shadow skinning | Four attack-pose GPU captures have zero differing pixels above the predeclared summed-RGB threshold. |
| No skeletal transitions/retarget rules | Stable clip requests, fade/interruption/priority, rest-relative compatible-rig maps and orientation/proportion corrections | Headless rate/offset/one-shot/priority, rest rotation/translation, aliases, invalid maps and different proportions pass. |
| Modern clip root could drift | Remove root delta at skin skeleton root; optional bounded visual offset/rotation | Deliberate original clip drift is removed. Native root and decoded feet anchors have zero measured error. Source coordinates remain authoritative. |
| Static character replacement only | Profile-owned character timelines, shared resource/palette reuse, mesh/sprite body selection, named-joint equipment/effects | Native original/skeletal/baked switching, stable source identity, weapon/flash state/event mapping and event deduplication. |
| Broad inferred replacement could be ambiguous | Character-specific verified instance/pose/resource gate layered on existing suppression | Duplicate, missing, zero, inferred and unavailable cases preserve source. Unrelated shared-appearance geometry remains. |
| Mesh-pose sprite baking | Exact CPU skeletal evaluation at requested count/FPS/keyframe/range times, 4/8/16 views, padded consistent bounds | Original idle/walk/attack/jump bake and reload; deterministic pixels, clip timing, transparent bounds and final palette. |
| RGBA/JSON/TGA export | Original deterministic PNG encoder, extended per-frame/source/settings metadata and bounded bake cache | PNG CRC/decompression equals RGBA; repeat export is byte-identical. Source/buffer/palette/settings changes invalidate caches. |
| Existing F10 reconstruction tools | Character rig/clip/hierarchy/markers/preview/diagnostics/editor and expanded Sprite Baker | Validated private Save/activation and existing authoring machinery; no second configuration system. |
| Community packages limited to JSON/RGBA | Bounded glTF/GLB/buffer dependency closure, retaining rights/quarantine/no-replace policy | Original skeletal package round-trip passes; corrupt models, absent rights and unreferenced buffers fail. |

Unsupported morphs, extensions, compression, additional skins/scenes, sparse
accessors, CUBICSPLINE, reflected/sheared transforms and embedded textures report
explicit errors. Opaque vertex/factor-color skeletal baking is supported;
transparent/textured skeletal baking remains unavailable. Static textured baking
continues through the earlier path. Retargeting is rule-based, without IK,
topology repair or automatic commercial-character discovery.

## Critical original acceptance A–D

The unchanged original N64 and PS1 games run through pinned ares. Each scenario
starts with the normal public reset and 80 neutral native steps, then executes
144 ordinary input steps. Controls approach an original enemy, attempt attacks
through original combat, move/jump and rotate the camera. No game memory or
synthetic initial state is supplied. The original fixture reports attack only
when its combat accepts a hit, not for every attack-button press.

| Measurement | N64 | PS1 |
|---|---:|---:|
| Input steps after normal reset/warmup | 144 | 144 |
| Frozen presentation comparisons | 198 | 198 |
| Skeletal presentations | 106 | 106 |
| Baked player/enemy presentations | 74 | 74 |
| Raw source/current-clip matches | 65/106 | 85/106 |
| Explicit higher-priority one-shot holds | 41 | 21 |
| Longest sampled attack playback | .234011 s | .25 s |
| Source X/Y/Z movement ranges | 7.96875 / 2.12891 / 14.6875 | 18.75 / 4.46484 / 11.25 |
| Camera-relative direction bins | 5 | 5 |
| Root/decoded-feet anchor error | 0 | 0 |
| Joint-attachment presentations | 76 | 52 |
| Presentations retaining a verified melee timestamp | 84 | 86 |
| Full exposed authority RAM compared | 4,194,304-byte `rdram` | 2,097,152-byte `cpu-ram` |

Every frozen comparison reads full named RAM, native RGBA and backend frame count
before/after rendering and switches. Tested RAM/pixels/frame counts are equal.
N64 skeletal observations cover attack/idle/jump/walk; PS1 additionally covers
fall. These are presentation counts, not 198 distinct emulated frames. Clip phase
is locally driven by source snapshot time, explicitly not observed retail phase.
Profile save/reload, original source suppression, retained unrelated environment,
player/enemy sprites and source-controlled combat/AI remain functional.

The initial state-only presentation matched the brief native hit flag but could
interrupt its visual attack on the following movement snapshot. The final profile
holds attack one-shots from verified melee IDs, while higher-priority source
transitions may interrupt them. Repeated observations do not restart a hit;
distinct accepted hit IDs can restart its visual clip. Sprite and skeletal bodies
share the same held clip and normalized phase. Raw state/clip matches therefore
decrease to the values above; the remaining presentations are individually checked
against configured priority/one-shot rules. This is an explicit presentation
policy, not a relaxed native-state comparison or an observed native clip phase.

This equality claim applies only to these cold/reset original fixtures, their
declared input procedure, exposed RAM/video/frame scope, unchanged pinned DLL and
tested Debug/Release configurations. It does not establish save-state equivalence,
all hardware state, arbitrary inputs, retail correctness or a stock-frontend bug.

Isolated GPU checks sample all eight camera-relative atlas bins. A foreground
occluder produces byte-identical output with/without the hidden baked character.
Contact shadows change 39,020 ground pixels at the final Release checkpoint
(threshold: more than 100), proving visible ground contribution. Native tests
reuse that renderer with the original fully 3D environment.

## Retail acceptance E and limits

The configured local library is reused, without copying ROMs/firmware into source
or packages. Exact SMB content
`0b3d9e1f01ed1668205bab34d6c82b0e281456e137352e4f36a9b2cfa3b66dea`
passes **1,288/1,288** headless steps (strict repeat 2) and **644/644** Debug Vulkan
steps. This preserves its existing selected display points, pixel-plane camera
and six-checkpoint scene selector; native entity/world/animation recovery remains
unavailable.

The exact existing Ridge Racer title-model material recipe passes
**2,400/2,400** Debug Vulkan steps with validation. Its earlier headless attempt is
retained as skipped (`renderer.unavailable`, zero executed) because the recipe
requires hardware rendering. The GPU run preserves its documented source fallback
and selected model-frame scope; it does not qualify gameplay world or characters.

Neither retail profile supplies verified character identity plus animation/clip
ground truth. A commercial skeletal character was therefore not substituted or
declared verified. This is a conditional/unavailable part of acceptance E, not
evidence manufactured from homebrew. No comparison thresholds were relaxed.
Private reports are under `out/m18-retail-*`; no commercial captures were exported.

## Builds, regression and validation

| Execution | Actual result |
|---|---|
| Full Release | 54/54, 159.38 s, including 25 GPU-labelled tests |
| Full Debug | 54/54, 471.20 s, including 25 GPU-labelled tests |
| Post-safety focused Release | 10/10, 23.00 s |
| Post-safety focused Debug | 10/10, 141.04 s |
| App-free mock-only Release | 15/15, 12.08 s, final source |
| Native retarget-viewer/source-scene guard checks | Both N64 and PS1 pass, including three rendered UI frames per preview |

The full suites include SameBoy, NES, SMS, Genesis, SNES, GBA, N64, PS1, native
authority/extraction/reconstruction/replacement, analysis, profile authoring,
hybrid rendering, advanced Vulkan, packaging, notices and scope tests. Release
uses the normal validation-disabled application; Debug enables the installed
Khronos layer and synchronization validation. Captured Debug logs are checked for
VUID and validation errors. No test is counted from an unexecuted command.
Final logs are `out/m18-stable-{Release,Debug}-{build,tests,lasttest}.log`,
`out/m18-stable-headless-*`, `out/m18-stable-bakes.log` and
`out/m18-stable-package*`. Earlier checkpoint and failure logs are retained.

Failures encountered during implementation are retained: the initial mesh anchor
check incorrectly treated skeletal feet anchoring as sprite-only; an original
flash initially lacked the mesh header; an ambiguity test counted unrelated
replacements; the first attack script missed the original hit-based attack state;
and an excessive repeated-import Debug stress test hit the earlier 90-second
quick-test timeout. These were fixed in presentation/fixtures/tests. Immutable
source/buffer validation now permits cache reuse, and dedicated bounded character
tests keep existing quick emulator tests unchanged. A long redirected temporary
path caused an export smoke failure; the export test now owns a short local output
directory. Neither source comparisons nor emulator behavior were changed.

A later test incorrectly checked the presence of an optional loop flag instead
of its stored false value; correcting that assertion preserves the intended
one-shot requirement. A transient denied write to an intermediate object file
passed on retry. An asymmetric-rig centering check now uses an independent
undithered reference so palette recoloring cannot bias its color mask. The
one-pixel centering limit and native RAM/video comparisons were retained.

## Performance and resources

Representative Release measurements on NVIDIA GeForce RTX 5080:

| Workload | Measurement |
|---|---:|
| 100 original 120-vertex poses: sample/blend/root | .000899 ms/pose |
| Compatible retarget | .002020 ms/pose |
| Palette plus CPU reference skinning | .016177 ms/pose |
| Named-joint attachment | .000634 ms/pose |
| 64 independent actors, two shared clips, five shared immutable primitives | .123542 ms evaluation/frame; 8.25921 ms render call/frame, 12 snapshots |
| Native source mapping/evaluation/palette | .027688 ms N64 / .026986 ms PS1 per measured skeletal presentation |
| Native attachment composition | .002972 ms N64 / .003238 ms PS1 |
| Exact four-clip/four-sample/32-pixel bake, 4/8/16 views | 24.72 / 28.11 / 35.51 ms |
| Resulting atlas dimensions | 256x256 / 384x352 / 512x512 |

The shared-rig render-call time includes CPU preparation, synchronization and
presentation wait; it is not isolated GPU skin time or an emulator throughput
claim. Available GPU counters on an isolated baked-shadow comparison report
opaque .030496 ms, transparent .003488 ms, shadow .006400 ms and post .010592 ms.
Vertex-only GPU time is unavailable. Render targets account for 22,020,096 bytes;
palette capacity is 4,194,304 bytes. These are explicit resource counters, not a
claim about total driver VRAM or process RSS.

The three public bake pixel digests are `9568945404109665024`,
`11450369938155218214` and `5415437249993069685`. The native importer, palette
cache and explicit source/settings identities preserve reproducibility. All
configured budgets, unsupported inputs and timing boundaries are documented in
the guide rather than hidden behind an aggregate performance score.
The final tool regenerates all fifteen public PNG/RGBA/JSON/metadata/TGA files
byte for byte into an existing, isolated output directory.

## Files, licensing and release privacy

New foundation: `Character.hpp`, `Character.cpp`, `SkeletalGltf.cpp`,
`CharacterSettings.cpp`, `SkeletalBaker.cpp`, `CharacterBakeMain.cpp`,
`CharacterGpuTest.cpp`, `tests/Character.cpp`, `tests/CharacterBake.py` and
`tools/generate_character_fixture.py`. Original assets are under
`profiles/assets/characters`; nine new visual profiles cover mock/N64/PS1 skeletal,
baked and compatible-rig retarget presentation.

Existing scene vertices/instances, Vulkan advanced/shadow shaders, profile manager,
presentation/runtime, Sprite Baker, F10 workspace, CLI/build/tests and visual/package
schemas are extended. README/status/current milestone pointer and this guide,
plan, report and audit are updated. The final local inventory distinguishes these
changes from the preexisting uncommitted work.
The private `test-results/milestone18/final-source.private.json` records every
file hash and the exact added/modified list against the preserved M18 baseline;
it does not attribute older uncommitted changes to this milestone.

No dependency or license version changes were made. All new code, rigs, clips,
geometry, PNG encoder and generated public sprites are original MIT material.
Existing `LICENSE`, dependency licenses and complete `THIRD_PARTY_NOTICES.txt`
remain byte-identical to baseline. Imported user models start with unverified
rights. No paid/proprietary tool or cloud service is required.

Release copying retains the explicit source allowlist, now listing only the
reviewed original character fixtures/examples. Generated/private profiles,
captures, ROMs, firmware, local paths, developer tools and unlisted native binaries
are excluded. `mrr_character_bake` is an explicit runtime tool; community data never
becomes an executable plugin. A fresh local release archive is built and inspected;
no upload, publication, commit or emulator upstream submission is performed.

The final fresh local archive contains 253 entries (252 payload files plus the
release manifest), SHA-256
`7a659644d09231e677c809b04173967d3f81294cc20bedb2e0f0448e3bc4d2ed`.
Independent inspection verifies every manifest digest, the pinned native DLLs,
byte-identical required notices and original asset license, with zero private
generated/profile-history entries. Its extracted tools validate all nine new
profiles and regenerate the three atlases. All three extracted-runtime GPU
smokes pass: profile presentation (including CPU/GPU skinning and sprite
occlusion/shadows), original N64 characters and original PS1 characters. These
are Release runs; Debug validation is accounted for separately above. Details remain in the ignored
`test-results/milestone18/package-check.private.json`.

## Remaining limits and Milestone 19 priorities

Priorities are independently reviewed commercial character/phase evidence through
existing read-only interfaces, more original humanoid/creature rigs and offscreen
preview ergonomics, transparent/textured skeletal baking, additional justified
glTF features and isolated GPU profiling. Missing retail semantics must continue
to retain native source. Core compatibility repairs, forced initialization and
comparison relaxation remain outside this project.
