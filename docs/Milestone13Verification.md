# Milestone 13 verification record

Milestone 13 is complete in version **0.13.0**, verified November 19, 2026. The compatibility framework executes real-emulator scenarios, measures reconstruction/replacement evidence, compares repeated observations and performance baselines, and exports reproducible reports. Existing emulator sessions retain gameplay, collision and simulation authority. No console system was added.

## Final verification

| Executed check | Result | Local evidence |
| --- | --- | --- |
| Pre-change M12 combined baseline | 31/31 Debug and Release | `out/m13-baseline-*` |
| Final combined Debug build/CTest | **37/37**, 206.66 seconds | `out/m13-delivery-debug-build.log`, `out/m13-delivery-debug-tests.log` |
| Final combined Release build/CTest | **37/37**, 101.55 seconds | `out/m13-delivery-release-build.log`, `out/m13-delivery-release-tests.log` |
| Compatibility core | **26 cases / 522 assertions** | `out/build/verified/Testing/Temporary/LastTest.log` |
| App-free mock-only | **5/5**, 3.13 seconds | `out/m13-final-mock-tests.log` |
| App-free native | **19/19**, 42.45 seconds | `out/m13-final-headless-tests.log` |
| Public Debug Vulkan scenarios | **8 passed**, zero failed/skipped/blocked/cancelled | `out/m13-delivery-public.log`, `out/m13-delivery-public/` |
| Public Release Vulkan scenarios | **8 passed** | `out/m13-public-vulkan.log` |
| Vulkan A–D acceptance | **15 subruns**, five expected controlled failures; corrected/restored cases passed | `out/build/verified/out/m13-acceptance/17951051178225613/` |
| Local CI entry script | Native compatibility CTest and eight direct native scenarios passed | `out/m13-ci-entry.log` |
| Real Release performance comparison | One scenario passed; zero failures/skips/blocks | `out/m13-performance-comparison.log` |
| Public interchange validation | **4 schemas, 48 documents, 10 rejected negative mutations** | `python tools/validate_compatibility_examples.py` |
| Manual F11 | Six panels inspected; completed run, summary export and cancellation passed | `out/compatibility-ui/` |

Counts overlap: combined CTest includes compatibility core/native cases and A–D. Schema QA ran with host Python/jsonschema; configured CMake Python lacks jsonschema, so its optional test is not counted in 37. Cloud CI jobs were not dispatched; the local entry script and workflow syntax were checked.

Debug Vulkan validation was enabled on the RTX 5080 and produced no validation errors. Release application validation was disabled. Scene-only GPU capture also verifies that input/overlay callbacks run while captured pixels omit the UI.

## Systems implemented

The shared compatibility API serves the app-free CLI and F11 workspace. The bounded database uses exact content SHA-256 plus backend version/commit/binary digest. Six independently evidenced stages cover emulation, extraction, semantic objects, usable scene, replacement rendering and verified remaster within named scenarios.

Cold-load manifests declare controller timelines, warmup/comparison windows, checkpoints, required/optional source bindings, memory health, reference images and performance policies. Native stepping and GPU work remain on their owner thread. The runner supports cancellation, repeated cold loads, earliest raw-observation divergence, semantic checks, compatible baseline comparisons and history. Backend/profile/configuration changes block incompatible repeats. Required missing bindings fail; invisible replacements, native-only fallback and headless staging cannot verify replacement rendering.

Diagnostics cover source-ID precision/recall, transforms, camera/projection, tracking continuity, grounding/direction/playback, asset/actor/kind/rule/suppression, memory banks/encoding/pointers/ranges/signatures and explicit unavailable evidence. Optional exact-size RGBA comparisons provide overlays/diffs. Reproduction prefixes retain boot/input history. Reviewed profile-copy corrections can be rerun without editing production defaults.

JSON/Markdown exports default to summaries without captured observations, raw RAM or pixels. Private captures require preview and explicit local-data consent. F11 supplies Matrix, Scenario Runner, Rendering Accuracy, Object Diagnostics, Failure Inspector and History; F9/F10 remain the authoring paths. See [architecture](CompatibilityArchitecture.md), [commands](AutomatedRegressionTesting.md), [manifests](CompatibilityTestManifests.md) and [reporting](CompatibilityReporting.md).

## Games actually tested

Only these original MIT fixtures were executed. The [catalog](../compatibility/database.json) has **68 entries: eight scoped verified fixtures and 60 untested commercial planning targets**. Commercial entries have no verified hash and all stages remain not-tested. GBC is a separate capability record without a newly executed GBC fixture.

| System | Fixture | Public Vulkan scenario |
| --- | --- | --- |
| Game Boy | Sky Dock | 624 frames, including 560-frame warmup |
| NES NTSC | Signal Yard | 144 frames |
| Master System | Signal Relay | 144 frames |
| Genesis NTSC-U | Signal Relay | 144 frames |
| SNES NTSC | Signal Relay | 144 frames |
| GBA | Signal Relay | 144 frames |
| N64 | ModernRetro3dRenderer N64 Demo | 144 frames |
| PS1 | ModernRetro3dRenderer PS1 Demo | 144 frames |

Public Vulkan variants execute once each. Separate native/headless manifests require two cold loads. NES/SMS/Genesis/GBA compare 144 repeated observations; GB/SNES compare 64 initialized gameplay observations with an explicit startup-noise exclusion reason. N64/PS1 repeats compare selected RAM and graphics; native video digests are recorded but excluded from replay equality. Single-run GPU success does not establish repeated-pixel determinism.

Six suites and 17 source manifests are in [compatibility](../compatibility/README.md). [Published examples](../compatibility/examples/README.md) include eight actual validated GPU reports/manifests and four wrong/corrected A/B report pairs, isolated test profiles and acceptance summary. Raw pixel/RAM recordings remain local. Wrong profiles are outside production profile discovery.

At selected checkpoints on all eight fixtures, maximum bound-object world-position error and camera-position error were **0**, and source-ID precision/recall were **1.0**. These controlled source/decoder-reference checks do not establish independent retail classification. Absent asset-class, scale, bounds or animation references remain unavailable. Unbound artistic offsets are not treated as source transform failures.

## Emulator and machine identity

- ares **v148**, source pin `0aafd85789215e84e1e43415c07d4c88461b7899`; loaded adapter DLL SHA-256 `192314c0d9ffe851ecc74b997fe594d63b48dc325d6c8980f6c577fd5277642d`.
- SameBoy **1.0.5**, source pin `ea667ad79aa28409f034b1fd6da7304e1844750d`; loaded adapter DLL SHA-256 `1accc1351650ac38772974098b43e38cacd2cca6ffbae9b10bfa1cf5011f807b`.
- Intel Core i7-13700KF, 24 logical processors; NVIDIA GeForce RTX 5080; Windows NT **10.0.26200**. Reports retain actual CPU/OS/GPU and encoded Vulkan driver identity where available.
- Configured HEAD: `2da26febb648c237e2882bbd3820e539a2f95258`. The tested working tree contains uncommitted/untracked implementation files; HEAD alone does **not** attest to the tested source tree. No commit was created. DLL hashes identify loaded binaries, not a reproducible source-build attestation.

## Real Vulkan A–D acceptance

The [published acceptance summary](../compatibility/examples/acceptance.md) records 15 real 144-frame subruns, including five expected controlled failures. Faults are confined to BUILD_TESTING wrappers and isolated profile copies.

**A — 2D:** NES movement, native graphics, decoded objects, scene and replacement sprites were exercised. A wrong atlas actor plus world offset was detected; a validated profile-copy correction passed.

**B — geometry:** N64 geometry/camera observations and modern mesh rendering passed Vulkan checks. A controlled mesh offset failed, and the corrected profile passed.

**C — sprites in a 3D world:** The N64 player and two enemy identities retained native-feet directional sprites. Source X/Y/Z changed, grounding was observed, and camera rotation selected **five directional bins**. A wrong replacement identity was detected. Readback at 1152×720 measured **2,475 player-contributed pixels**, **0 foreground-occlusion residual pixels** and **507,501 environment-contributed pixels**. Counts depend on fixture/viewport. Original geometry remained visible around replacements.

**D — cross-game:** A shared test-only presentation-observation fault failed both real NES and SMS scenarios. Removing it restored both passes, with affected-game reports. The fault does not modify production shaders or emulation.

Each visual experiment compared its complete recorded controller/frame timeline, **selected RAM windows**, native pixels and decoded gameplay metadata with its corresponding baseline. This establishes the declared observation scope, not full-RAM, portable save-state or complete emulator-internal-state equivalence. No host gameplay simulation was introduced.

## Camera, animation, memory and replacements

Camera position/projection and projected source positions are checked against available references. Native 3D association uses the geometry source frame. Unknown N64 protocols and ambiguous PS1 GPU/GTE packets retain native video. PS1 checkpoints select qualified packets; fallback frames do not establish reconstruction success.

The actual sprite sampler exposes playback clock, duration, loop/terminal state and directional hysteresis. Validators support explicit expected clocks, one-shot completion, pose resets and directions. Fixture suites observe real sampler clocks; not every checkpoint supplies independent animation truth. C exercises directions and grounding. Core tests cover unavailable/incorrect reference behavior.

Memory rules check declared region, bank, width, endianness/encoding, ranges, signatures, enums, pointers and continuity. Boot RAM can be unavailable and is never replaced with invented zeros. Required missing data blocks evaluation. Suspicious evidence/root-cause hypotheses remain distinct from confirmed invalid mappings.

Replacement checks cover actor/asset/kind/rule identity, offset, scale, suppression, presence and visibility. Required absent sources fail; intentionally spawned-later targets may be optional. Material overrides retain native mesh parts. Native-only output or headless staging cannot verify replacement rendering/remaster stages. Cancellation/incomplete runs retain partial evidence without all-stage verification.

## Performance measurements

A real Release NES baseline and subsequent comparison each executed **288 frames across two cold loads**, with **128 post-warmup samples**. Explicit emulation, diagnostics-wall and private-byte policies passed with matching identity/configuration. These are short semantic-only smoke measurements on the machine above.

| Stage | Baseline median / P95 / P99 ms | Comparison median / P95 / P99 ms |
| --- | --- | --- |
| Emulation | 3.0647 / 3.2734 / 3.4520 | 3.1866 / 3.3912 / 3.5808 |
| Diagnostics after native host | 0.0696 / 0.1198 / 0.1425 | 0.0683 / 0.1120 / 0.1524 |
| Decoding | 0.0050 / 0.0070 / 0.0092 | 0.0055 / 0.0075 / 0.0082 |
| Extraction | 0.0056 / 0.0108 / 0.0151 | 0.0068 / 0.0118 / 0.0154 |
| Reconstruction | 0.0021 / 0.0147 / 0.0198 | 0.0026 / 0.0192 / 0.0240 |
| Total host wall | 3.2981 / 3.5333 / 3.7051 | 3.4369 / 3.6433 / 3.8079 |

Private-commit P95 was **132,050,944 bytes** in the baseline and **132,124,672 bytes** in the comparison. Working-set P95 was 58,478,592 and 58,589,184 bytes. Captured payload accounting was 1,500 bytes per sample. Reports are under `out/m13-performance-reference/` and `out/m13-performance-comparison/`.

Diagnostics-wall covers runner work after the native host returns; snapshot/extraction costs are separate. Process memory includes emulator/applicable driver allocations. These are not isolated overhead, total GPU allocation, controlled retail benchmarks or long-run leak studies. Headless N64 still uses the core's paraLLEl-RDP Vulkan device; without comparable GPU identity its performance comparison is skipped. See [measurement semantics](PerformanceRegression.md).

## Manual UI and export

All six F11 panels were inspected. The default NES Vulkan run completed **144/144 frames** and exported `out/compatibility-ui/signal-yard-vulkan-1795105399740-1/`. Its directory contained manifest and JSON/Markdown reports only; observations were excluded, without BMP/raw recordings.

A separate local 16-repeat scenario was cancelled through F11. Its final exported report recorded **492/2,304 executed frames**, outcome cancelled, and partial rather than verified stage statuses. The UI counter was sampled during cancellation; the final committed export count is authoritative. `out/compatibility-ui/m13-ui-cancellation-1795105612791-2/` also contains only three metadata files. The test application was closed.

## Files created and modified

Paths below identify M13 work relative to the repository. Earlier milestone files already present in the untracked workspace are not all new M13 files.

| Area | Created |
| --- | --- |
| Public API | `include/ModernRetro3dRenderer/Compatibility.hpp`, `NativeCompatibility.hpp` |
| Core/native/CLI | `src/compatibility/CompatibilityJson.hpp`, `Models.cpp`, `Metrics.cpp`, `Runner.cpp`, `Reports.cpp`, `NativeHost.cpp`, `Command.cpp`, `Main.cpp` |
| Workspace | `src/application/CompatibilityWorkspace.hpp`, `CompatibilityWorkspace.cpp` |
| Tests | `tests/Compatibility.cpp`, `CompatibilityAcceptance.hpp`, `CompatibilityAcceptance.cpp` |
| Catalog/evidence | `compatibility/database.json`, `catalog-sources.json`, six suites, 17 `scenarios/*.json`, four `schemas/*.schema.json`, eight public GPU and four A/B report/manifest pairs, four isolated profiles, acceptance summary and READMEs |
| Automation | `tools/compatibility_ci.ps1`, `tools/validate_compatibility_examples.py`, `.github/workflows/compatibility.yml` |
| Documentation | `CompatibilityArchitecture`, `GameCompatibilityDatabase`, `CompatibilityTestManifests`, `AutomatedRegressionTesting`, `RenderingAccuracy`, `ObjectIdentificationAccuracy`, `MemoryMappingValidation`, `CameraRegressionTesting`, `AnimationSynchronization`, `GeometryReconstructionValidation`, `FailureReproduction`, `DifferentialTesting`, `PerformanceRegression`, `CompatibilityReporting`, `GameTestCatalog`, `CommercialGameTesting`, `PublicTestFixtures`, `CIIntegration`, and this record under `docs/` |

Modified integration: `CMakeLists.txt`; `include/ModernRetro3dRenderer/{AnalysisStorage,Sprite,Profiles,Graphics,Scene}.hpp`; `src/analysis/{AnalysisStorage,AnalysisTracking}.cpp`; `src/scene/SpritePresentation.cpp`; `src/profiles/ProfileManager.cpp`; `src/rendering/VulkanRenderer.cpp`; `src/application/{ConsoleSession,Main,SpriteGpuTest}.cpp`; root `README.md`, `DEVELOPMENT_STATUS.md` and `docs/{DependencyAudit,Licensing,Building}.md`.

Integration adds bounded atomic writing, active-background replay references, read-only sampler metadata, native-feet profile edits, driver identity, scene-only capture, F11 host ownership, CLI routing and conditional tests/data copies. Active-background filtering removes false replay differences from inactive SNES planes; raw register capture remains available.

## Dependencies, licenses, limits and blockers

No new distributed runtime dependency or emulator pin was introduced. Process-memory counters use system PSAPI. Python/jsonschema and GitHub Actions are optional development tools. New implementation/original fixtures are MIT; existing third-party obligations remain unchanged. No commercial content was downloaded, distributed or executed. See [dependency audit](DependencyAudit.md) and [licensing](Licensing.md).

No implementation blocker remains for the declared milestone scope. Unsupported or unverified capabilities remain:

- Arbitrary retail reconstruction and independent retail object/animation accuracy; all 60 commercial targets are untested.
- Portable save-state initialization/replay; unsupported state requests block. Cold-load reproducibility is scoped to declared observation windows.
- Unknown N64 microcode/protocols and ambiguous PS1 geometry; native fallback remains available.
- General skeletal/glTF animation, additional consoles and automatic unfamiliar-game world recovery.
- Long-duration stability/leaks, isolated all-diagnostics overhead and retail performance baselines.
- Cloud CI execution, reproducible source-build attestation and full emulator-state equivalence.
- Historical capture replay from metadata-only reports: only the latest owned checkpoint image is retained live; old reports cannot borrow another run's pixels. Profile-copy edits may omit alias/style details and should be reviewed in existing authoring tools.

## Recommended Milestone 14 work

Expand reviewed scenarios and independent ground truth for legally held games on existing systems. Improve ambiguous PS1/unknown N64 coverage while retaining uncertainty/native fallback. Add longer memory/performance studies, richer asset-class/animation references and stronger capture history. Add save states only through versioned adapter APIs with deterministic replay validation. Preserve local private-data boundaries and emulator-authoritative gameplay.
