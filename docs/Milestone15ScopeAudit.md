# Milestone 15 scope audit and recovery

The November 20, 2026 [PS1 backend decision](PS1CoreReview.md) supersedes this audit's historical PS1 deferral. The emulator-authority boundaries and retained evidence remain in force.

Audit date: November 19, 2026. Scope recovery is complete with the executed results below. Subsequent active-goal completion evidence and its limits are in the [final audit](Milestone15CompletionAudit.md).

## Checkpoint, history and evidence

Recoverable checkpoint: **`aca2a230496e89a9227319467fa57bf11627b47e`**, branch **`checkpoint/m15-before-scope-recovery`**. It preserves 535 project files, about 6.2 MB, including unverified M15 renderer work. No private ROM/BIOS, local captures, SDK binaries or ignored reports were staged. `out/m15-recovery-precheckpoint.json` records the pre-checkpoint file hashes. Existing whitespace issues were preserved rather than cleaned before checkpointing.

The previous sole commit is `2da26febb648c237e2882bbd3820e539a2f95258` (original Game Boy homebrew). Most M1–M14 code had never been committed. Therefore Git cannot supply a historical per-milestone diff; the checkpoint, inspected current files, existing verification records and ignored experiment/build evidence are the available provenance. No history was rewritten or remote updated.

The original complete M15 specification is unavailable. The existing goal and [investigation](Milestone15Investigation.md) define the continuing renderer scope. The eight incomplete source/test files below are actual saved work, not a new milestone design.

## Classification

**A** renderer/reconstruction; **B** integration/read-only instrumentation; **C** prohibited emulator behavior changes; **D** uncertain and isolated. Scope class does not establish implementation correctness. Each retained component needs the validation described below.

All current-file references below are to checkpoint `aca2a23` unless explicitly identified as removed, uncommitted experiments.

| File or component / reference | Class and purpose | Emulation semantics / observation need / existing alternative | Disposition |
| --- | --- | --- | --- |
| Removed M15 `ps1/system/system.cpp` seed hook; `mrrPs1PowerOn`, `mrrAresOpenConfiguredReplay`, `powerOnSeed` plumbing | **C**: forced repeatable RAM/VRAM initialization | Changes original power-on state. Not necessary to observe it. Adapter can report nondeterminism without changing initialization. | Already removed before checkpoint. Do not reintroduce. Preserve local probe/build evidence only. |
| Removed M15 `ps1/disc/disc.cpp`, `disc.hpp`, `serialization.cpp`, system serializer-version overlay | **C**: reset/serialize native CD clock remainder | Repairs native timing/reset behavior. Not observation. Adapter may diagnose lifecycle differences, not repair hardware timing. | Already removed before checkpoint, including generated overlays and active binary changes. Keep pinned upstream revision. |
| `adapters/ares/{AresBridge,NativeHost}.{cpp,hpp}` and `AresBridge.h` | **B**: owner-thread lifecycle, input/audio/video bridge, bounded snapshots | Adapter-owned buffers/counters and standard upstream calls. No instruction, hardware-state or gameplay repair. Public platform callbacks provide most facilities. | Retain; add real capture-off coverage for 2D snapshot readers and verify CPU/video/audio/game-state authority. |
| `cmake/AresNative/CMakeLists.txt`: `ares/ares.hpp` display-thread configuration | **B**, qualified: synchronous host image publication | Changes frontend screen-thread scheduling, not console clocks/instructions. Required to bind an observed frame to its output; asynchronous frontend publication is not that contract. | Retain existing M14 configuration. Test on/off under identical flags; do not generalize that to equivalence with every stock frontend/thread setting. |
| CMake NES/MS/MD/SNES/GBA frame-event callbacks; `md/vdp/vdp.hpp`, `gba/ppu/ppu.hpp` getters | **B**: frame labels and hidden-state copies | Call platform observation or fill caller buffers; no writes to emulated registers. Generic public memory APIs omit exact boundary/register metadata. | Retain with explicit source/anchor allowlist and read-only rationale; validate all five 2D families. |
| CMake N64 VI/RSP/RDP callbacks; `MrrN64Hooks.hpp`, `NativeN64.cpp` | **B**: copy submitted task/IMEM/commands and frame labels | Reads observed command words/physical bytes; callbacks update private capture buffers. Generic upstream platform API does not expose these command streams. | Retain controlled original-fixture coverage and capture-off tests. No RSP/RDP algorithms, microcode or hardware fixes allowed. |
| CMake PS1 GPU/GP0/GTE/DMA/seal/blank callbacks; `MrrPs1Hooks.hpp`, `NativePs1.cpp` | **B**: copy raw command/register/VRAM observations | Reads native structs/VRAM under the existing lock; writes private buffers. Public platform callbacks lack command/GTE provenance. | Retain existing original-fixture tests. PS1 retail expansion remains deferred. Partial captures and native differences stay explicit. |
| CMake parent translation-unit overlays and generated resource files | **B**: route includes to narrow getter/callback overlays; preserve upstream resources/notices | Include routing/build compatibility, not new emulation algorithms. | Retain only inventoried overlays. Unknown/stale overlays are **D** and must not be consumed by an active build. |
| `NativeNes.cpp`, `CartridgeLayout.hpp`, `AresAdapter.cpp`: iNES/NES2/board selection | **B**: select existing upstream mapper implementations and package ROM/RAM | No custom mapper logic. Existing upstream board API is used; unsupported submappers stay rejected. | Retain supported layout limits and negative tests; review CHR/nametable read purity on every permitted board. |
| `Native{MasterSystem,Genesis,Snes,Gba}.cpp`: existing model, PPU mode and memory interfaces | **B**: select existing core configuration, source raster and debugger reads | No emulation algorithms replaced. Public debugger memory used where available; getter overlays cover missing metadata. | Retain and verify cross-family on/off observations. Unproven source formats remain blocked. |
| `Native{Gba,N64,Ps1}.cpp`: original reset stubs / native retail firmware loading | **B**, bounded: boot repository-authored bare-metal fixtures or use explicit local firmware | Original fixture bootstrap bytes are original software, not hardware emulation or a retail-game patch. Retail GBA/PS1 require supplied BIOS; retail N64 remains restricted. | Preserve fixture identity gates and licenses. No BIOS substitutes for commercial content, synthetic retail initialization or save modification. |
| `adapters/sameboy/*`, `cmake/SameBoy.cmake`, `tools/build_sameboy.ps1` | **B**: upstream public APIs, original callbacks/direct access | No core patches. Memory inspection is through `GB_get_direct_access`; callbacks use supplied audio/video/input interfaces. | Retain; compare execution with and without diagnostic reads using unchanged model/boot/configuration. |
| `GraphicsExtraction.hpp/.cpp`, `NesGraphics.cpp` | **A**: complete source-pattern image assembly and NES row layout | Reads copied graphics data; no native hardware writes. Existing code sampled only one 8×8 tile. | Retained and built/tested; unsupported layouts remain qualified instead of inventing pixels. |
| `Reconstruction.hpp`, `reconstruction/Recognition.cpp` | **A**: oriented signatures and explicit complete/partial/unavailable coverage | Changes analysis descriptors/group evidence only. | Retained; lower-tile identity, flips, invalid layouts and cross-game regressions executed. |
| `compatibility/InputDiagnostics.cpp` | **A**: before/after source-signature measurement | Replays removed analysis expression on actual observations, without installing a native fault. | Retained; actual original/held-out/cross-game measurements recorded in [sprite verification](Milestone15SpriteVerification.md). Hardware-index accuracy remains distinct from semantic/perceptual truth. |
| `tests/Ares.cpp`, `tests/Reconstruction.cpp` additions | **A**: renderer interpretation regressions | Test inputs/observations, not new emulation. | Retained and executed in full suites. |
| Existing profiles, authored decoders, scenes, Vulkan/asset/animation work | **A**: presentation and interpreted metadata | No new M15 commercial profile, game patch, camera/world decoder or replacement activation was authored. | Preserve all completed milestones and original fallback. Review M15 descriptor changes against existing assets/tests. |
| Ignored legacy/experimental SDKs and raw captures under `out/`, `test-results/` | **D** for reuse; historical evidence only | Not authoritative active dependencies. Experimental DLLs may contain prohibited behavior. | Preserve, label/quarantine, never select implicitly. Active builds must name the audited SDK/source identities. |

## Dependency and active-patch audit

Pinned ares: **v148 / `0aafd85789215e84e1e43415c07d4c88461b7899`**, archive SHA-256 `6d4370c39a2e43f20a934ea86b99aec3315170634f12240a1255c0ac61447d99`. Pinned SameBoy: **1.0.5 / `ea667ad79aa28409f034b1fd6da7304e1844750d`**, archive SHA-256 `fb61a80c829a340069c05435c05fdc861a3ef42f2d51c6f1316af55928189f60`.

Archive comparison inspected **six ares copies** (3,633 archive files each, including `out/tools/ares-src`) and **two SameBoy copies** (637 files each): **zero changed/missing archive files**, no `.git` forks in those inspected copies. Both the M14 and fresh recovery SDKs have the same 24 reviewed generated overlays; none of the five withdrawn seed/CD/system overlay files is present. Evidence: `out/m15-recovery-dependency-audit.json`, `out/m15-recovery-extra-dependency-audit.json` and `out/m15-recovery-scope-verification.json`.

The restored pre-recovery SDK and both app configurations identify DLL `d07d3686fbdda94f5acf87cc85fcb1618adc6dcfbc4eafc7bba3619118f1e52c`. A legitimately rebuilt observation-only adapter can have a different binary identity; it must be recorded and must not be substituted into old exact-binary reports as if unchanged.

Fresh recovery DLL: **`c09495c5da7dcc9edad31f845c72a9c083c809b3a34ede4d47de50ae26ecb63e`**, built with Clang 20.1.8 from the unchanged pinned source into `out/m15-recovery-sdk`. The `verified` and app-free `m7-headless` configurations explicitly select it. Six historical application build caches and 18 native binary copies (12 distinct hashes) are inventoried in `out/m15-recovery-sdk-cache-inventory.json` and `out/m15-recovery-final-binary-inventory.json`. The SDK, verified Debug/Release and app-free Release DLLs all match that fresh identity; older unbuilt configurations are not qualified by this result. Inactive binaries are **D for reuse**, not declarations of malicious changes. `out/M15-QUARANTINE.md` labels the preserved experiments and forbids implicit selection; no evidence files were deleted or moved.

## Recovery changes and state ownership

These changes are after checkpoint `aca2a23` and are separately reviewable:

| Files / class | Native state read | State written / public-interface rationale | Validation |
| --- | --- | --- | --- |
| `CartridgeBackend.hpp`, ares `AresAdapter.*`, `AresBridge.*`, `NativeHost.hpp`, SameBoy `SameBoyAdapter.*`, compatibility `NativeHost.cpp` / **B** | Existing CPU/debugger and graphics snapshot readers; SameBoy public direct-access pointers | Only adapter flags, publication markers and private copied buffers. Capture-off skips graphics readers and reports their data unavailable; CPU snapshots, native video/audio/input and stepping continue. The old switch covered only N64/PS1 command captures, so it could not establish disabled 2D observation. No additional upstream patch is needed. | SameBoy and all five ares 2D families, existing N64/PS1 on/off tests; actual commercial NES authority comparisons. |
| `Compatibility.hpp`, `Suggestions.cpp`, `tests/Compatibility.cpp`, `compatibility/upstream-limitations/*`, `UpstreamCrash2ReportDraft.md` / **A** | Saved failure evidence only | Adds the exact issue code and diagnostic-only guidance. It does not automatically attribute every replay mismatch to upstream, modify outcomes, suggest a renderer workaround for an attributed native failure, or submit anything. | Category report roundtrip and suggestion-routing regression; existing fallback/divergence tests. |
| `tools/verify_emulator_scope.py`, `compatibility/emulator-observation-policy.json`, CMake/CI test registration / **B** review tooling | Source/archive/overlay bytes | Local review inventory and reports only. Twenty-four integration files and 24 overlay hashes/reasons are reviewed; four negative mutations must be rejected. This gate is not a semantic correctness proof. | Standalone full source/archive/overlay verification and CTest gate, including mock-only configuration. |

The existing generated hooks read PPU register/VRAM/OAM/palette data, N64 submitted RSP/DP commands and PS1 GPU/GTE/DMA/VRAM data; their destinations are caller-owned copies or bounded private capture vectors. Original resources and parent includes only route those reviewed hooks. NES mapper 0–4 CHR readers were inspected: CHR/address selection reads do not call the separate mapper IRQ `ppuAddressBus` path. Unsupported mappers/submappers stay rejected. SameBoy's existing `GB_get_direct_access` interface suffices; its core source is unchanged.

The new observation-off mode does **not** remove the whole integration: input/video/audio callbacks, frame-boundary hooks and selected CPU snapshots remain. Tests compare identical frontend configuration with graphics observation on/off, not a stock upstream GUI or all hidden state. Reset never overwrites emulated RAM with a diagnostic buffer. No save-state equivalence is claimed because the shared interface does not establish it.

## Initial failures and honest comparison limits

The first fresh focused run failed two newly added checks; the log is preserved in `out/m15-recovery-focused-tests.log`. The test assumptions were too broad: Genesis can present an initial frame before a memory snapshot is available, and SameBoy randomizes unused WRAM on cold power-on. A subsequent SNES full-WRAM comparison also differed from frame 1; pinned `sfc/cpu/cpu.cpp` randomizes cold WRAM, while the original fixture initializes only its declared state. These are **not evidence of an emulator defect** and were not repaired or seeded.

The final tests explicitly report full-RAM differences. NES, Master System, Genesis and GBA compare 96 input/frame, availability, available full CPU-RAM, native video and audio hashes. SNES compares 96 frames after 64 original neutral frames using the fixture's initialized 36-byte state plus native video/audio; unused full WRAM remains diagnostic. SameBoy waits for its own committed 36-byte fixture telemetry (frame 86 in Release), then compares 96 input/frame/state/video/audio observations. Both SameBoy and SNES report differing full RAM in 96/96 cold-run frames; **full-state equality is unavailable**. No existing commercial comparison was weakened: new NES analysis still compares every recorded input/frame, selected full 2 KiB CPU RAM and native framebuffer digest, including startup, with extraction genuinely disabled for its native control.

Existing controlled PS1 on/off coverage executes 84 identical input steps and compares full 2 MiB RAM, original framebuffer and audio hashes. N64 executes 64 identical input steps and compares the available 1,024-byte selected RDRAM window and native video (48 published observations in the app-free recovery run); that test does **not** establish N64 audio or complete RDRAM equality. These tests use the original repository-authored fixtures and established models, not arbitrary retail games or every region/configuration. SameBoy's new observation comparison uses DMG; other model/lifecycle checks remain part of the existing suite.

## Recovery, validation and continuing tasks

Confirmed C changes were absent at checkpoint; do not reapply them merely to produce a recovery diff. Their diagnostic evidence remains ignored/local. The reviewable recovery commit follows the checkpoint without destructive history rewriting. There is no new hardware-emulation repair to retain or reverse.

Permanent rules are in root [AGENTS.md](../AGENTS.md). New observation work must document public-interface insufficiency, exact private buffers written, native state read, pin/source/overlay identities and on/off regression scope. Known and suspected upstream issues use `UPSTREAM_EMULATOR_LIMITATION`; a replay difference does not prove a broken game. No upstream submission or patch is authorized.

Fresh results, all executed on the recovery code and explicitly selected dependencies:

| Check | Result | Local log |
| --- | --- | --- |
| Fresh pinned ares observation SDK build | Passed; archive/overlay identities verified separately | `out/m15-recovery-sdk-{config,build}.log` |
| Combined application Release build / full CTest | **39/39 passed**, 112.28 seconds | `out/m15-recovery-release-{build,tests}.log` |
| Combined application Debug build / full CTest | **39/39 passed**, 265.24 seconds | `out/m15-recovery-debug-{build,tests}.log` |
| App-free native Release build / full CTest | **21/21 passed**, 50.26 seconds | `out/m15-recovery-headless-{config,build,tests}.log` |
| Mock-only Debug build / full CTest | **6/6 passed**, 23.29 seconds | `out/m15-recovery-mock-{build,tests}.log` |
| Scope gate, archive bytes and fresh overlays | 24 integration files, 24 overlays, 3,633 ares and 637 active SameBoy source files; four negative cases rejected | `out/m15-recovery-scope-verification.json` |
| Compatibility schemas/examples | Six schemas, 50 public documents, 12 negative mutations passed | Executed `tools/validate_compatibility_examples.py` |
| Reconstruction schemas/examples | Six schemas, six examples, 12 negative mutations passed | Executed `tools/validate_reconstruction_examples.py` |
| Actual commercial NES descriptor and authority diagnostics | Original 864, held-out 894, cross-game 444 observations equal; zero corrected descriptor mismatches | [Measured results and exact scope](Milestone15SpriteVerification.md) |
| Existing actual SMB3 Debug Vulkan scenario | **864/864 frames passed**, validation enabled; original output/extraction only | `out/m15-sprite-vulkan.log`, `test-results/m15/sprite-vulkan/` |

The combined suites include SameBoy, ares 2D, N64, controlled PS1, extraction, scene reconstruction, asset replacement, authoring/interchange and 23 GPU-labeled checks. Debug Vulkan used NVIDIA GeForce RTX 5080 with validation and synchronization validation enabled; tests passed without reported validation errors. Release validation was disabled. The existing test environment disables unrelated implicit layers with `VK_LOADER_LAYERS_DISABLE=~implicit~`. These runs overlapped some builds and are regression results, not isolated performance benchmarks. Save-state consistency remains unavailable without an established supported interface. Existing M14 green logs retain their historical identities.

After recovery, the saved complete-sprite correction was verified on real NES, held-out and cross-game observations. Subsequent work completes [F10 visibility/timings](Milestone15AnalysisDiagnostics.md), [shared Game Boy interpretation](Milestone15GameBoyInterpretation.md) and [independent native-video geometry references with a measured transparent-part correction](Milestone15SpriteReferenceVerification.md). The [active goal acceptance audit](Milestone15CompletionAudit.md) covers its full stated objective. Larger externally annotated semantic/camera/animation corpora, reviewed commercial mappings and catalog responsiveness remain possible follow-up work with their own evidence; those capabilities are not certified here. No broader M15 specification is invented.

## Completion report

1. **Violations:** attempted forced PS1 power-on/RNG state and CD clock/reset/serialization repair were class C.
2. **Retained emulator modifications:** the established 24 observation/configuration/resource overlays, class B with limitations above; unchanged upstream revisions and no hardware algorithm repairs.
3. **Safely reversed:** both C experiments and their API/application/generated-overlay plumbing had already been withdrawn before checkpoint. Fresh builds and inventory verify their absence; no unrelated work was reverted.
4. **Unresolved:** inactive legacy/experimental SDK binaries are D for reuse and explicitly isolated. No unresolved active behavior patch was found; this is not proof of all hidden-state equivalence.
5. **Adapters:** existing integrations retained, graphics-off extended to 2D and SameBoy, missing/disabled graphics reported unavailable, on/off regressions added.
6. **Renderer:** all previous milestones and the eight saved M15 descriptor/measurement/test files retained; measured complete-sprite correction resumed without altering emulation.
7. **Regressions:** full Release 39/39, Debug 39/39, app-free native 21/21, mock 6/6, source/overlay gates and schema negative tests passed, with the stated comparison limits.
8. **Upstream:** dedicated `UPSTREAM_EMULATOR_LIMITATION` category, suspected Crash 2 metadata and [public-safe unsubmitted draft](UpstreamCrash2ReportDraft.md). No confirmed stock-frontend bug or new PS1 acceptance claim.
9. **Permanent rules:** exact required prohibition and emulator authority/minimal instrumentation/pins/regression/classification/licensing/privacy rules in root `AGENTS.md`.
10. **Remaining M15 at recovery:** F10 descriptor coverage, measured analysis latency and independently annotated longer gameplay/mapping work. The linked continuation records subsequent progress; further PS1 retail/core repair remains deferred. Milestone 15 is not declared complete.
