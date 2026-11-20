# Milestone 14 verification record

Version **0.14.0**, verified November 19, 2026, adds actual commercial-library discovery, bounded execution and evidence-backed corrections. Acceptance is limited to the observations below; arbitrary retail semantic reconstruction and verified remastering remain unavailable.

## Library and identity

The user-configured local library was accessible. Discovery covered its `FullRomSet` subtree; the separate BIOS directory was excluded. Two complete scans found **9,056 files, 9,056 unique raw file hashes and zero exact duplicates**. A final comparison checked 9,044 non-CUE raw hashes and rehashed all 12 CUE descriptors: **all original content was unchanged**. No game or BIOS was copied, modified, uploaded or packaged.

There are **9,016 non-track records**, including unknown/unsupported formats, plus **40 grouped BIN tracks**. These are exact content identities, not independently verified unique game titles. Region/revision variants remain separate and filename title groups are labels. All **12 complete PS1 CUE sets** had every referenced track present and NTSC-U license metadata. Disc identity includes descriptor and ordered track hashes/sizes.

| Source collection | Files |
| --- | ---: |
| NES / SNES | 1,392 / 1,746 |
| Genesis / 32X | 934 / 34 |
| Master System / Game Gear / SG-1000 | 336 / 366 / 74 |
| GB / GBC / GBA | 1,051 / 928 / 1,543 |
| N64 / PS1 | 390 / 52 |
| Mega CD / SuperGrafx | 3 / 5 |
| WonderSwan / WonderSwan Color | 111 / 91 |

Final signature classification differs from folder labels: 1,371 NES NTSC, 21 NES PAL, 1,691 SNES, 924 Genesis, 319 SMS, 1,047 GB, 929 GBC, 1,542 GBA, 390 N64, 12 PS1, 34 unsupported 32X, three unidentified discs and 773 unknown records (including tracks). The **8,246 executable candidates** are eligibility metadata, not boot results. No new console backend was added. CHD/archive extraction and multi-disc switching remain unsupported.

Evidence: `out/m14-rescan-private/{inventory.private.json,summary.json}`, `out/m14-rescan-final.log`, `test-results/milestone14/rescan-final/`, `test-results/milestone14/rescan-configured-root/`, `out/m14-source-integrity.json`, `out/m14-final-qa.json`. Final discovery retains the configured root and BIOS discovery, with no truncation or scan issues. Six actual catalog projections pass the library schema; sanitized records omit root, source paths and member paths. Private absolute paths occur only in ignored local evidence.

## Actual commercial execution

Across investigations, **35 distinct exact-content selections were attempted; 24 executed native frames and 11 stayed blocked before execution**. Most scenarios are short boot/menu coverage. Directional responses were specifically checked in two authored NES experiments; this matrix does not establish whole-game completion.

| System | Actual selections and observed scope |
| --- | --- |
| NES | SMB (World), Mega Man 2 (USA), Kirby's Adventure (USA Rev 1): corrected loading and repeated original/raw observations. SMB3 (USA Rev 1): authored input/capture analysis and real Vulkan. Castlevania (USA Rev 1), Contra (USA): blocked mapper 2/submapper 2. |
| SNES | Zelda: A Link to the Past (USA), Super Metroid (Japan/USA), F-Zero (USA), Super Mario Kart (USA): existing retail board/firmware loading limits, zero frames. |
| Genesis | Sonic 2 (World Rev B), Streets of Rage 2 (USA), Gunstar Heroes (USA), Shinobi III (USA): each passed declared checks over 1,924 frames. |
| GBA | Mario Kart: Super Circuit (USA), Minish Cap (USA), Advance Wars (USA Rev 1), Aria of Sorrow (USA): initially blocked, then all passed repeated execution with explicit local BIOS. |
| N64 | Super Mario 64 (USA), Ocarina of Time (USA Rev 2), Mario Kart 64 (USA), Star Fox 64 (USA Rev 1), Banjo-Kazooie (USA Rev 1): existing retail boot path blocked, zero frames. |
| GB / GBC | Tetris (World Rev 1), Super Mario Land (World Rev 1), Link's Awakening DX (USA/Europe Rev 2): each passed declared checks over 1,924 frames. |
| SMS | Alex Kidd (USA/Europe/Brazil Rev 1), Wonder Boy III (USA/Europe): each passed declared checks over 1,924 frames. |
| PS1 | Crash 2 (USA), FFVII (USA Disc 1), GT2 (USA Arcade v1.1), Mega Man X6 (USA v1.1), MGS (USA Disc 1 v1.1): initially blocked, then each executed 962 frames through CUE loading. Ridge Racer (USA) and Tekken 3 (USA) additionally exercised multi-track sets in the final campaign. Startup coverage is not representative gameplay. |

The **final 14-selection campaign** used warmup 1,800, two cold loads of 2,162 frames per game and a 90-second child limit:

- **11 declared passes**: four GBA, SMB/Mega Man 2/Kirby and FFVII/GT2/Ridge Racer/Tekken 3, each **4,324/4,324 frames**.
- **Two blocked reports**: Castlevania and Contra, zero frames; bus-conflict/submapper behavior was not guessed.
- **One diverged report**: Crash 2, **3,964/4,324 frames**, first compared framebuffer difference at **frame 1,802** on the second cold load. The earlier repeated campaign found the same failure. Root cause remains unresolved and equality checking remains enabled.

NES/GBA passes verify original and scoped raw graphics observations. FFVII/GT2 checkpoints verify original output without qualified extraction; Ridge Racer/Tekken 3 retain **partial** extraction. No commercial title was promoted to verified semantics, usable world scene, replacement rendering or verified remaster merely because original emulation passed.

Evidence: `out/m14-commercial-before/campaign.json`, `out/m14-commercial-first-fixes/campaign.json`, `out/m14-ps1-before/summary.json`, `out/m14-ps1-path-fix/campaign.json`, `out/m14-final-batch-summary.json`, `test-results/milestone14/runs/` and its consolidated local database. Reports preserve exact hashes, manifests, binary/profile/firmware identities and outcomes. Separate experiment directories retain their own database scope. Public historical planning records were not rewritten as measured successes.

## Defects, corrections and before/after evidence

| Reproduced problem | Established correction and measured result |
| --- | --- |
| Selected ordinary NES files rejected | Bounded NES 2.0/common mapper 0–4 layout/board handling replaces restricted iNES loading. Five initial blocks become three repeatable executions; two unsupported submapper variants remain blocked. Payload/mapper negative tests and original fixtures pass. |
| Four retail GBA files could not start | Homebrew BIOS substitute cannot boot these retail files. Explicit local 16 KiB BIOS, identity recording and volatile SDK-signature save devices allow four 4,324-frame passes; original BIOS-free homebrew remains functional. |
| PS1 CUE content could not load | Add complete/confined CUE/BIN identity, explicit local 512 KiB BIOS and ordinary retail boot. Normalize Windows paths for nall member resolution. Five initial blocks become five 962-frame executions, later exposing the Crash repeatability failure; multi-track sets also execute. |
| Incorrect NES sprite pattern banks | Analysis read a scroll byte (`ppu[0]`) instead of sprite control (`ppu[4]`). Shared helper also preserves 8x16 tile-bit bank/even base and flips. Real SMB3: **724,836 mismatches / 962,688 color-index samples before; zero after**. Hardware-source agreement **24.7071% to 100%**. SMB: zero mismatches in both models / 221,696 samples. |
| Full catalog exceeds ordinary JSON nodes | Explicit library-only two-million-node allowance retains 16 MiB/depth bounds and ordinary smaller allowance. Full 9,056-record export/parse passes; regression checks ordinary rejection and library acceptance. |
| Deep Windows atomic report paths fail | Confined extended paths support staged exports/reads and mixed separators. Fourteen final reports export. Existing M12 GPU workflows caught a mixed-separator regression; corrected workflows all pass. |
| Missing/partial capture could inflate stages | Preserve committed-video availability, unsupported/dropped counts and partial stages. PS1 startup/raw evidence stays unavailable/partial; negative core tests reject inflated claims. |
| Resume loses refreshed catalog status or trusts a removed report | Restore the outcome only after validating the named, matching report still exists; persist resume-only catalog updates. The opt-in cross-game integration check verifies reuse/status and removes only its own generated report to require fresh execution. |

The bank comparison replays the **removed expression on the same actual commercial observations**, using captured PPU state and the pre-existing NES sampler as reference. No production fault was inserted. This is end-of-frame hardware pattern interpretation, not semantic/perceptual accuracy or scanline-perfect reconstruction across mid-frame bank changes.

## Commercial correction, input authority and scene attempt

SMB3 exact SHA-256: `1ddc4b429490e298c05fa70389034107c0cb50f671c7c1baaa3f228224afc2e9`. Its authored cold-load scenario has 600 warmup frames, labeled Start/settle/right/still/left/primary intervals, four checkpoints and **864 total frames**. Capture disabled/enabled preserved **all 864 recorded input/frame observations, selected 2 KiB CPU RAM and native framebuffer digests**. This does not establish complete hidden emulator-state equality. A neutral-direction trial matched the common prefix and differed on **48 response frames**.

The M11 search reduced **56 changed-memory candidates to two inferred candidates** using paired controls. Eight recent immutable observations produced **seven F10 visual groups**. A separate SMB experiment preserved **444 observations**, showed **81 directional-response frames**, reduced **82 candidates to 33**, and produced two groups. Survivors remain inferred; neither experiment independently identifies player/enemy semantics.

F9/F10 opened the selected commercial game. Existing scene/grouping tools were attempted while missing semantics retained native output. The corrected bank measurement, inactive draft (`complete=false`), input/control runs, candidates and repeatable manifest are saved in `test-results/milestone14/smb3-input-analysis/`, `out/m14-smb3-input-manifest.json` and `test-results/milestone14/input-authority-paired/`. Incomplete drafts cannot activate replacements.

Commercial world coordinates, independent camera, persistent object ownership and gameplay animation clocks remain unverified. Raw PS1 screen/GTE commands do not establish separate model/view/projection. A deeper Crash run observed 60/376 primitives and 2,259/5,245 unsupported/dropped commands at two late checkpoints; extraction stays partial. No arbitrary commercial modern mesh, roaming sprite, automatic tile classification or alternative-camera accuracy is claimed. Existing controlled homebrew tests remain the evidence for those capabilities.

## Tests and user workflow

| Executed check | Result / evidence |
| --- | --- |
| Pre-change M13 baseline | **37/37 Debug and Release**, `out/m14-baseline-*-tests.log` |
| Final combined Release | **38/38**, 103.88 s, `out/m14-final-release-tests.log` |
| Final combined Debug | **38/38**, 255.45 s, `out/m14-final-debug-matrix.log`. Earlier full run passed 37 entries and timed out only large-catalog parsing at 30 s; that test passed at **46.94 s** with a 180 s budget before the clean full reruns (`out/m14-debug-library-recheck.log`). |
| App-free native / mock | **20/20**, 43.80 s / **5/5**, 2.12 s; `out/m14-final-native-tests.log`, `out/m14-final-mock-tests.log` |
| Compatibility / library units | **29 cases / 542 assertions**; **9 cases / 55 assertions**, including malformed headers/CUE, privacy/duplicate/cancel bounds, large JSON and long/mixed confined paths |
| Public interchange | **6 schemas, 50 documents, 12 rejected negative mutations**, `python tools/validate_compatibility_examples.py`; actual catalog projections also schema-checked |
| Actual commercial Vulkan | SMB3 **864/864**, one passed scenario, Debug validation enabled; `out/m14-final-commercial-vulkan.log` |
| Timeout / recovery / resume | Timeout produces no completed report; recovery executes; subsequent resume preserves the identical run ID. `test-results/milestone14/timeout-check/checks.json` |
| Resume evidence regression | **Two real-game checks passed**, NES and GBA: reuse, catalog status restoration and missing-report re-execution. `tools/verify_library_resume.py`, `test-results/milestone14/resume-check/verification.json` |
| Complete campaign resume | All **14 run IDs/outcomes preserved**, including two blocks and one divergence; refreshed catalog statuses restored. `out/m14-final-resume-verification.json` |
| F11/F9/F10 | Catalog load, title filter, exact selection, job cancel, cancelled summary and selected-game authoring/F10 native preview observed. `out/m14-ui-cancel-summary.json`, `out/m14-library-ui*.log` |

Debug GPU checks enable Khronos/synchronization validation on RTX 5080. Tests and the clean commercial run disable unrelated implicit overlay layers. An initial direct launch hit an installed ReShade DLL initialization error; repeating with the established test environment removed that external failure. Clean commercial/GPU checks report zero validation errors. Release validation is disabled. Commercial Vulkan presents original output/fallback, not a verified modern replacement.

Cancellation preserves completed evidence and terminates owned emulator jobs. Metadata parsing/export finishes at bounded safe points; checked Debug handling of the large real catalog has noticeable startup/reload/cancellation-completion latency. Extremely deep Windows report staging-directory roots can still fail directory creation, although metadata files support extended paths; use the tested short output layout. Both remain limitations. Cloud CI was not dispatched.

## Performance, provenance and implementation

Machine: i7-13700KF, 24 logical processors, RTX 5080, Windows NT 10.0.26200. Independent full hashing took **171.2 s**. These bounded observations ran alongside other verification jobs; no isolated overhead or long-session FPS claim is made.

| Measurement | Median / P95 / P99 |
| --- | --- |
| Release Advance Wars runner total, 724 samples | **9.148 / 9.884 / 10.674 ms** |
| Release Kirby runner total, 724 samples | **4.525 / 4.645 / 4.811 ms** |
| Debug SMB3 Vulkan-host observation work, 264 samples | **4.192 / 4.437 / 4.537 ms** |
| Same SMB3 extraction | **0.090 / 0.126 / 0.164 ms** |
| Same process private bytes | median **364,257,280**, P95 **365,133,824** bytes |

Runner wall stages exclude uninstrumented presentation/wait work and do not establish end-to-end frame pacing. ares remains v148 / `0aafd85789215e84e1e43415c07d4c88461b7899`; SameBoy remains 1.0.5 / `ea667ad79aa28409f034b1fd6da7304e1844750d`. Reports record native binary SHA-256 `d07d3686fbdda94f5acf87cc85fcb1618adc6dcfbc4eafc7bba3619118f1e52c` and repository HEAD `2da26febb648c237e2882bbd3820e539a2f95258`. The tested working tree is dirty/untracked; HEAD alone does not attest these changes. No commit was requested.

New interfaces: `GameLibrary.hpp`, `CartridgeLayout.hpp`, `CompatibilitySuggestions.hpp`. New compatibility units: `Library.cpp`, `LibraryCommand.cpp`, `InputDiagnostics.cpp`, `Suggestions.cpp`; new library tests, opt-in `tools/verify_library_resume.py`, and library/suggestion schemas/examples. Existing Runner/NativeHost, AnalysisStorage/JSON, cartridge sessions, ares bridge/native hosts, shared NES graphics, F11 and console authoring launch were extended. CMake registers new units/tests; no broad renderer rewrite or console addition occurred.

## Privacy, limits and next priorities

`test-results/` and `out/` remain ignored. Sanitized catalogs still contain title/hash metadata and are not automatically published. Commercial RAM/pixels/recordings require explicit local-data export. Suggestions explain evidence/ranking/risk and rerun recipes; they never silently edit profiles. Public new examples are explicitly format-only original fixtures, not measured commercial success.

No new distributed runtime dependency/pin, proprietary SDK, BIOS or game asset was added. Existing emulator notices/licenses remain; Windows hashing/process/job APIs are system facilities. See [library workflow](CommercialGameLibrary.md), [licensing](Licensing.md), [dependency audit](DependencyAudit.md) and [commercial testing](CommercialGameTesting.md).

Milestone 15 priorities:

Historical priorities below predate the user's subsequent scope decision. The [M15 investigation](Milestone15Investigation.md) and [recovery rules](Milestone15ScopeAudit.md) supersede emulator-repair, mapper/retail-boot and PS1-expansion items. They remain here as provenance, not authorization to resume that work.

1. Isolate Crash 2's repeatability failure with finer native state evidence, preserving the failing scenario.
2. Establish NES submapper/bus-conflict and SNES/N64 retail boot support with independent tests before expanding claims.
3. Move large-catalog startup/reload parsing off the UI thread, complete deep staging-directory path support, and measure cancellation latency separately from core timeout.
4. Author longer commercial gameplay inputs and independent held-out semantic/camera/animation annotations before accepting mappings or replacements.
5. Reduce PS1 unsupported/dropped commands and framebuffer-feedback gaps before inferring world geometry/cameras.
6. Expand region/save/disc support only with explicit configuration and repeatable evidence. Untested titles and unvisited states remain unverified.

