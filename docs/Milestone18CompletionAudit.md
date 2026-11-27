# Milestone 18 acceptance audit

This audit distinguishes tested original-fixture functionality from unavailable
retail character semantics. The full Release/Debug checkpoints pass 54/54 each;
final focused checks and artifact verification are recorded in the
[implementation report](Milestone18ImplementationReport.md). The
[guide](CharacterPresentation.md) describes supported inputs and explicit limits.

V means verified within the named scope. Conditional means the requested retail
character ground truth is unavailable; it is not a character-compatibility claim.
The native N64/PS1 checks also activate the retarget profiles and exercise the
Character panel, joint markers and multi-frame GPU preview.

| # | Requirement | Status and evidence |
|---|---|---|
| 1 | Skeletal glTF import | V: original glTF and GLB, five primitives, two materials, CPU bind-pose checks. |
| 2 | Joint hierarchy | V: parent chain, skeleton ancestor, inverse binds, matrix/TRS evaluation and invalid-cycle checks. |
| 3 | Skinning | V: four influences; CPU reference and Vulkan visible/shadow skinning; four GPU attack poses match CPU captures. |
| 4 | Imported clips | V: nine original TRS clips; validated sampler/channel bounds and unsupported-mode diagnostics. |
| 5 | Playback | V: loop/one-shot/rate/offset/phase/completion and repeated-frame tests. |
| 6 | Blending | V: immediate/fade/interruption/priority; priority rejection retains the current rate. |
| 7 | Invalid skeletons | V: cycles, missing/out-of-range joints, weights, transforms, GLB/accessor/URI budgets; unavailable dynamic poses preserve native source. |
| 8 | Compatible retargeting | V: original robot and different-proportion target, CPU evaluations and profile activation. |
| 9 | Configurable joint maps | V: strict profile maps, aliases, per-joint orientation and translation scale. |
| 10 | Rest differences | V: target rest translation/rotation, orientation correction and bone-length scaling tests. |
| 11 | Missing/incompatible joints | V: required-joint, conflict, hierarchy and scale diagnostics. |
| 12 | Retarget preview | V: native F10 viewer GPU checks for both original N64/PS1 retarget profiles. |
| 13 | Unsupported rigs | V: importer/retarget diagnostics and transactional profile activation; no topology repair or IK claim. |
| 14 | Verified source animation | V: N64/PS1 original telemetry drives source requests and accepted melee events; raw clip matches and explicit priority holds are reported separately. |
| 15 | Frame association | V: source frame/snapshot clock only; repeated frame, rewind and native source/frame comparisons. |
| 16 | One-shot continuity | V: stable state, terminal phase, completion edge, priority and frozen representation-switch tests. |
| 17 | Root authority | V: deliberate authored drift removed; native skeleton-root offset and decoded feet-anchor error zero. |
| 18 | Interpolation is read-only | V: no emulator interface in animation; native full exposed RAM/video/frame-count comparisons remain equal. |
| 19 | Facing | V: source world rotation retained; all eight isolated camera bins and five native movement/camera bins. |
| 20 | Named-joint attachments | V: hand weapon/flash and local transforms, using the character's existing source identity. |
| 21 | Animated attachments | V: joint-global matrices differ with poses; native movement/attack attachments render. |
| 22 | Visibility | V: state sets, event duration and source visibility; no invented inventory/equipment semantics. |
| 23 | Missing attachment refs | V: validation diagnostics; unavailable runtime references emit no attachment. |
| 24 | Cosmetic equipment authority | V: source RAM/video/frame count remains unchanged; attachments do not become gameplay objects. |
| 25 | Verified source suppression | V: character path requires verified, unique nonzero instance and available pose/resources. |
| 26 | Preserve unrelated geometry | V: shared-appearance unrelated instance and duplicate/unverified identity tests; native environment retained. |
| 27 | Source alignment | V: native X/Z and decoded feet-anchor equality, zero local skeleton-root translation. |
| 28 | Representation switching | V: original/skeletal/generated-sprite transitions at frozen checkpoints in both native backends. |
| 29 | Switching authority | V: 198 frozen comparisons over 144 input frames/backend; full exposed RAM, native pixels and frame count equal. |
| 30 | Four-direction baking | V: exact original skeletal samples, PNG/native atlas round-trip and exact regeneration. |
| 31 | Eight-direction baking | V: four real clips, native player/enemy replacements and all isolated camera bins. |
| 32 | Sixteen-direction baking | V: generated/reloaded atlas, final-palette and reproducibility tests. |
| 33 | Available animation baking | V: idle/walk/attack/jump; explicit count, FPS, keyframe and range tests, no invented clips. |
| 34 | Consistent scale | V: shared bounds include every requested skeletal sample/view; deterministic padded grid. |
| 35 | Feet anchors | V: common pivot/world size; native-feet positioning and existing stable-pivot tests. No foot-contact IK claim. |
| 36 | Transparency | V: alpha bounds and PNG/RGBA equality; transparent and visible pixels checked. |
| 37 | Export metadata | V: source/rig/settings identity, clip/view/time/duration/rect/padding/visible bounds and pivot. |
| 38 | Runtime reimport | V: native JSON/RGBA atlas loader and Vulkan/native presentation. PNG is an interchange output. |
| 39 | Pixel processing | V: presets, custom palette after outline, dither, shading bands, alpha/edge handling and nearest upscale. |
| 40 | Reproducibility | V: RGBA/JSON/metadata/PNG/TGA byte equality; source/settings invalidation and immutable cache reuse. |
| 41 | Sprites in a 3D world | V: native N64/PS1 original player and at least one enemy, retained environment and full-axis movement. |
| 42 | Camera-relative selection | V: eight isolated bins; five bins in each measured native sequence. |
| 43 | Depth | V: baked sprite behind a foreground occluder produces byte-identical output to occluder alone. |
| 44 | Ground shadows | V: original baked sprite's contact shadow changes more than 100 ground pixels in GPU comparison. |
| 45 | Original gameplay | V: ordinary source-controlled movement/jump/hit/camera; no emulator, decoder or original-game edits. |
| 46 | Character profiles | V: skeletal/sprite character settings, clips, roots, retarget maps and attachments use existing profiles/schema. |
| 47 | Edit animation maps | V: F10 validated character JSON editor exposes rate/fade/priority/loop; private Save/activate uses existing manager. |
| 48 | Edit retarget profiles | V: validated JSON editor, joint maps, aliases, rest/orientation and scale rules; native preview checks pass. |
| 49 | Configure attachments | V: strict asset/joint/local/state/event fields and original weapon/flash examples. |
| 50 | Bake authoring controls | V: existing F10 worker/viewer extended with skeletal import, clip/FPS/range/keyframes, style/palette/framing and export. |
| 51 | Invalid profiles fail safely | V: schema/reference errors, dynamic-pose fallback, failed activation and package quarantine negatives. |
| 52 | Profile compatibility | V: full existing suites; unchanged v1 static/atlas/material paths plus new catalog examples. |
| 53 | Existing backends | V: SameBoy, NES, SMS, Genesis, SNES, GBA, N64 and PS1 native/GPU regressions. |
| 54 | Previous tests | V: complete Release and Debug 54/54 checkpoints, preserving all earlier registered tests. |
| 55 | New headless tests | V: character tests, PNG round-trip, cache/source/identity/fallback checks and skeletal community package validation. |
| 56 | GPU tests | V: 25 GPU-labelled tests per complete configuration, plus focused final acceptance. |
| 57 | Vulkan validation | V: Debug native/character/GPU tests run with the installed Khronos and synchronization validation. |
| 58 | Real emulator character | V: original N64 and PS1 games execute through pinned ares, with decoded player/enemy replacements. |
| 59 | Original demonstrations | V: complete native/reconstruction/extraction/backends suites and unchanged homebrew source/binaries. |
| 60 | Commercial scenarios | Conditional: exact SMB display/scene and Ridge title-model regressions; retail character identity/animation mappings remain unavailable. |
| 61 | Performance | V: CPU sample/blend/root, retarget, CPU skin, attachment, 64-actor shared-rig GPU scene, baking and render counters. Vertex-only GPU timing unavailable. |
| 62 | Licenses | V: no new dependency; original MIT fixtures/PNG encoder; existing licenses and full runtime notices unchanged. |
| 63 | No emulator changes | V: baseline protected-file hashes, 24 integration/24 overlay gate, 3,633 ares and 637 SameBoy pristine files. |
| 64 | README | V: character capabilities, original demonstrations, report/audit links and retail evidence boundary. |
| 65 | Development status | V: final measured builds, native/retail results, clean-package checks, limits and Milestone 19 priorities recorded. |

Critical A–D use original assets and verified source-owned homebrew contracts.
Test E's commercial character substitution remains unavailable because existing
retail profiles lack that ground truth. A retail model/display regression is not
promoted to character mapping, native-entity recovery or whole-game compatibility.
