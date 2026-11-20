# Milestone 11 verification

Verified locally on November 18, 2026. Application version **0.11.0**. This extends the existing project; it adds no emulator system, emulator-internal hook, PS2 integration, cloud dependency or host gameplay simulation.

## Delivered implementation and files

New core interfaces are `include/ModernRetro3dRenderer/{GameAnalysis,AnalysisStorage,DeclarativeDecoder}.hpp`. New implementation files are `src/analysis/{MemoryDiscovery,AnalysisTracking,AnalysisStorage,StudioInterchange,DeclarativeProgram,DeclarativeDecoder,ProfileAuthoring}.cpp` plus private `AnalysisJson.hpp`.

The application adds `src/application/GameAnalysisUi.{hpp,cpp}` and integrates it into `ConsoleSession.{hpp,cpp}` and `Main.cpp`. Tests are `tests/Analysis.cpp` and `tests/AnalysisNative.cpp`; the real Vulkan workflow lives alongside the existing console smoke workflows in ConsoleSession.cpp.

Existing files changed: CMakeLists.txt; GameStateDecoder.hpp (declarative rule contract); FrameState.hpp (optional observed animation clock/directions/loop); Sprite.hpp, SpriteAtlas.cpp and SpritePresentation.cpp (playback overrides); ProfileManager.cpp (semantic rules and range checks); game-profile.schema.json. The new declarative-decoder.schema.json describes the bounded rule language. Existing native animation defaults remain intact.

README.md, DEVELOPMENT_STATUS.md, THIRD_PARTY_LICENSES.md and all 20 requested topic documents under docs/ are created/updated. Reusable post-discovery game/visual JSON and instructions are in examples/analysis/. Those examples are not inputs to blind tests and do not expand the shipped 65-entry catalog.

## Algorithms and application behavior

- Typed owned-snapshot scans: exact/unknown/range, changed/unchanged, increased/decreased/by amount and original-baseline comparisons; endian, signed/unsigned 64-bit, float, fixed, mask, boolean and bytes.
- Incremental progress/cancellation, bounded offsets/history, region/bank/context checks and explicit truncation.
- Labeled controlled input trials; explainable direction/still/reverse/repetition/smoothness and graphics-motion scores. Manual review and separate held-out numeric alignment validation preserve evidence/contradictions.
- Bounded explicit pointers, repeated-stride proposals, authored array inspection, lifecycle tracking, verified IDs and ambiguous proximity alternatives.
- Hardware sprite/pattern/layer references, available pattern/palette content signatures, canonical triangle-topology descriptors, same-space association and authored sprite compositions.
- State/graphics transition timelines and inferred periodic/one-shot patterns; composite typed animation conditions, observed clocks, rate, direction counts and loop/clamp playback.
- Versioned recordings, reference-only default export, opt-in copied RAM, timeline/sample inspection, input replay and actual output comparison.
- Bounded no-code object/camera/animation decoder forms, conditions/arrays/pointers, live projection preview, asset assignments, checkpoint/undo/redo, draft save/load/revert, save-as profile ID and staged validated game/visual export.
- Live activation evaluates current RAM and stages resources before publishing, retaining prior content on failure without stepping/resetting gameplay.
- Local discovery interchange plus independently implemented actual Studio scalar import/lossless source round trip.

The owner thread remains the only emulator caller. Analysis uses copied observations. The current UI processes scans in 4,096-operation increments; trials/replay advance one emulator frame per update. It does not run full-RAM analysis during ordinary gameplay.

## Blind discovery results

Full exposed work RAM is scanned before consulting a known homebrew address. Encoding and controller trials are explicit parameters. Each movement experiment includes 64 emulator steps after boot and repeated release/settle/still trials.

| System | RAM bytes | Survivors | Checked X rank | Release scan CPU ms |
| --- | ---: | ---: | ---: | ---: |
| NES | 2,048 | 2 | 2/2 | 0.228 |
| Master System | 8,192 | 2 | 2/2 | 0.840 |
| Genesis | 65,536 | 1 | 1/1 | 7.894 |
| SNES | 131,072 | 1 | 1/1 | 13.805 |
| GBA | 262,144 | 1 | 1/1 | 26.882 |
| Game Boy | 8,192 | 1 | 1/1 | 0.801 |
| PS1 | 2,097,152 | 25 | 5/25 | 65.436 |
| N64 | 4,194,304 | 3,252 | 74/3,252 | 124.131 |

Game Boy uses a longer neutral boot interval before gameplay labels. The first attempted short boot included startup state and was corrected, not reported as gameplay discovery. These measurements include all incremental search work for the controlled refinements; they exclude core stepping and snapshot copying. Wall time including those steps ranged from about 37 ms (GB) to 828 ms (N64) in this Release run. Hardware: Core i7-13700KF, RTX 5080; timings are local measurements, not guarantees.

Camera-only trials leave 905 PS1 candidates (checked X rank 578/905), and 41,312 N64 candidates. N64 ranks only the first bounded 4,096 offsets, with checked X at 1,051 in that subset. After blind search, reviewed declarative eye mappings agree with independent native graphics by about 0.043985 world units (PS1) and 0 (N64). Their measured evaluation CPU times were approximately 0.246/0.243 ms. PS1 remains metadata-assisted; N64 uses its existing verified submitted protocol.

Health/state ranking and typed/flag conditions have algorithm coverage; there is no claimed blind health/lives success benchmark for every core. Pointer/layout/tracking fixtures are original synthetic unit data, clearly separate from real-emulator observations.

## Primary end-to-end proof

`ModernRetro3dRenderer --analysis-smoke` loads the original NES Signal Yard, boots it, and independently searches full RAM for player X and Y before checking the oracle. It records controlled observations, then checks later OAM/scroll/anchor alignment. X earns numeric automatic validation across 36 changing held-out frames; semantic identity and other fields retain explicit user review.

The enemy's rendered sprite coordinate supplies an independent exact-value memory search before its known address is checked. Later frames require unambiguous enemy/graphics alignment and record real patrol animation state/tile transitions. The test authors a walking condition, assigns replacement robots, exports valid game/visual JSON, reloads through the ordinary manager and activates the declarative decoder. Every analysis tab is rendered through ImGui/Vulkan.

The emulator frame and entire 2 KiB RAM are identical before/after export and activation. The comparison scene contains both the original framebuffer and replacement sprites. Subsequent original controller input moves the decoded player. A failed activation retains the last valid scene. A clean readback was inspected visually: replacement positions match the original actor locations.

Generated evidence is under out/build/verified/out/m11-authoring-smoke/ (per-run private profile roots and PPM capture). A PNG conversion for review is out/m11-authoring-smoke/final-authoring.png. The compact reusable JSON copies are in examples/analysis/.

Authored 2D scenes do not automatically reconstruct all untouched tile layers of an unfamiliar game; the complete original scene remains in Original/Side by side. Existing native game profiles retain their richer graphics extraction.

## Recording and replay

A real NES recording of 96 frames is saved without raw RAM, parsed, cold-reloaded and matched against fresh memory/video outputs for all 96 frames. The reference file is 129,923 bytes; opt-in RAM export is 525,346 bytes. Both serializations together measured about 11.142 ms. Repeated 2 KiB snapshot plus framebuffer-digest capture averaged 0.195 ms over 128 samples.

An earlier soft-reset replay diverged in startup video at sample zero. The UI therefore explicitly offers cold-load recording/replay and reports differences rather than assuming reset equivalence. Portable save-state restore and replay from an arbitrary unanchored state are unsupported. This NES result is not a universal determinism guarantee.

## Build, tests and Vulkan evidence

The original combined baseline passed 19/19 tests in both Debug and Release. The expanded combined configuration passes **23/23** in Debug and **23/23** in Release. Sixteen entries are GPU-labeled, including native N64 observation tests and all existing rendering smoke modes. The new core executable passes **22 cases / 238 assertions** in the ordinary matrix; the optional external fixture adds its own assertions.

The app-free mock configuration passes **3/3**; the app-free SameBoy/ares configuration passes **9/9**, including its two GPU-labeled native N64 entries. App-free does not imply that N64's emulation dependency is GPU-free.

All 14 Debug application rendering runs use the installed Vulkan validation layer and reported zero validation-error matches. Release rendering tests pass, with application validation disabled in that configuration; it is not described as a Release validation run. All original NES/GB/SMS/Genesis/SNES/GBA/N64/PS1 Vulkan workflows still pass. No new MSVC warnings were emitted by the final builds.

Evidence logs: out/m11-final3-{Debug,Release}-{build,tests}.log; out/m11-release-detailed-tests.log; out/m11-final-{mock,native}-headless-{build,tests}.log. These ignored local artifacts are not release dependencies.

## Actual tool interoperability and licenses

The actual local RAM Discovery Studio schema/docs/exports were inspected. Its existing .NET 10 DiscoveryExchangeRoundTrip test accepted the renderer's lossless output of its actual merged.json export: **1/1 passed**. The fixture is explicitly synthetic; this proves schema/model/evidence preservation, not real-game compatibility. Source file hashes and test log are in out/m11-interop/. Separate renderer tests cover typed scalar/domain conversion and provenance.

Studio's GPLv3 implementation/fixtures were not copied or linked into this MIT renderer. No runtime dependency/pin or emulator source changed. Original analysis code, schemas, tests and homebrew examples use the existing project MIT license. There are no bundled commercial ROM/image/audio assets or proprietary firmware additions.

No local Profile Studio/FutureROMProfileCreator source/export was available. No API/endpoints were invented. Structured Studio arrays/pointers/conditions/transforms remain preserved but explicitly unsupported for conversion; scalar support and lossless round trip are documented separately.

## Confidence limits, blockers and next work

There is no remaining blocker for this bounded milestone and its primary acceptance workflow. Ambiguous candidates, copied values, camera aliases, slot reuse, identical overlapping objects, signature collisions and imported review claims still require evidence. Scores are not probabilities. Numerical validation proves only the stated relationship. Commercial-game compatibility/general reverse engineering is not established.

Resource limits, JSON/path defenses and exception-safe rollback are enforced, but bundle publication is not crash-atomic and the process is not a sandbox against a hostile filesystem-racing process. Rule read budgets and copied-payload limits are not a global allocator cap. Decoder checkpoint undo covers decoder rules; visual assets retain the existing save-copy workflow. These are documented boundaries.

Recommended Milestone 12 work: more held-out game/camera/health benchmarks, SIMD/background copied-snapshot scans, scalable ambiguity/structure visualization, stronger independent identity evidence, structured Studio conversion against its actual schemas, and richer background reconstruction for unfamiliar 2D games. Preserve the current native-video/provenance fallback boundaries.

