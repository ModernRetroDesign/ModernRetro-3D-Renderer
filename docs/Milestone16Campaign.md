# Milestone 16 real-game campaign

Started November 20, 2026. This is a bounded reconstruction qualification, not a full-game compatibility claim. [Implementation and acceptance report](Milestone16ImplementationReport.md) / [plan](Milestone16Plan.md) / [structured defect backlog](Milestone16DefectBacklog.json).

## Reproduction and privacy

The campaign uses the existing M14 private catalog/configured library and supplied local firmware. The initial selection contains 12 exact revisions, two per primary system. No game, firmware, screenshot, extracted texture, model, memory dump or source-library path is added to public source. The [local suite index](../compatibility/local-m16.json) references ordinary M13 manifests under `compatibility/local/scenarios/`, separate from redistributable CI fixtures. The existing public CI suites still select only original homebrew.

For a selected manifest, run `mrr_compatibility_runner --manifest MANIFEST --rom LOCAL_FILE --firmware-root LOCAL_FIRMWARE --profiles profiles --output test-results/milestone16/RUN`. The exact content, backend commit/version and native DLL digest must match. For CUE sets the identity includes every referenced track. A legitimately different native binary requires a separately recorded baseline, not silent reuse of this evidence. The existing library batch command can resolve the selected hashes from the private catalog without changing configuration conventions.

Initial scenarios execute 1,800 warmup frames, the existing bounded menu/directional inputs and checkpoints 1,922/2,162, with two cold-load repeats (4,324 planned frames). Eight declared native scenarios pass; both retail N64 scenarios and Super Metroid are blocked before execution, and Donkey Kong Country initially diverges. Their exact hashes and outcomes are recorded in the manifest/database metadata and the table below. Native passes do not establish decoded semantic objects, world geometry, cameras, replacements or completed gameplay.

## Measured real-game correction

The existing input-diagnostic runner now compares persistent visual association on identical captured frames with normal versus reversed group iteration after a shared initial frame. This is a metamorphic invariant: changing iteration order should not arbitrarily change candidate track identities. It is not a semantic annotation, precision/recall score, or proof that a candidate is the player/enemy.

All six selected NES/GBA/Genesis scenarios initially violate that invariant. The shared correction canonicalizes track births and resolves frame-wide candidate edges by support; contested equal-support matches retain ambiguity. Verified identities cannot be consumed by unlabelled nearby effects. Observations remain immutable. Seven narrow controlled reproductions also expose distinct verified-object groups being bridged through unknown parts, retired tracks reported as verified, track continuity crossing content/scene boundaries, zero-ID source suppression and duplicate replacement generation.

The first correction measurement reduces **8,127 to zero** differing numeric assignments across **10,167 group observations / 2,172 post-warmup observed frames**. Of those baseline differences, 5,293 were reported unambiguous by both trackers. Numeric IDs alone overcount continuity errors because newly born tracks can receive different numbers while representing equivalent paths. The refined measurement normalizes each identity by its birth frame/source. Replaying the pre-M16 policy on the same copied groups produces **4,681 continuity differences**, including **2,409** where both trackers were unambiguous; production produces **zero**. The reference reproduces the independently recorded pre-fix numeric counts exactly in all six games. These are metamorphic continuity measurements, not semantic identity accuracy.

The final runner confirms native/capture equality and zero numeric/continuity differences in all six games. Two preserved held-out walking/jumping sequences add **19→0** (SMB World) and **481→0** (SMB3) reference-policy continuity differences, over 916 and 1,325 group observations respectively. Those held-out baseline numbers are policy replays, not separately recorded pre-fix native runs. Combined measured coverage is 12,408 group observations over 2,930 post-warmup observed frames. All eight final native/capture trials preserve 14,510 selected-scope frame comparisons. The held-out six-frame native-video reference retains mean best-box IoU **.822917**, coverage **6/6** at .5, and unverified semantic selection. Its reference-associated candidate has one birth origin at all six checkpoints; that is oracle-associated candidate consistency rather than automatic player recognition.

Capture-disabled versus enabled trials preserve all 2,162 recorded frame/input observations, selected `cpu-ram` bytes (offset 0, length 2,048) and native framebuffer digests in each of the six games. Across the six trials this is 12,972 compared frames per measurement phase. It is not complete CPU/hidden-state/save-state equality; GBA/Genesis have additional RAM outside that window. Neutral-direction controls have equal initial prefixes, but Advance Wars and both Sonic scenarios do not establish a distinct directional response in this menu sequence, so those diagnostic commands return 2. Their native/capture equality and order metrics remain separate measured facts.

| Exact local scenario | Baseline differing assignments | After shared correction | Group observations |
| --- | ---: | ---: | ---: |
| Super Mario Bros. (World) | 104 | 0 | 722 |
| Super Mario Bros. 3 (USA) (Rev 1) | 1,030 | 0 | 1,348 |
| Advance Wars (USA) (Rev 1) | 1,113 | 0 | 1,365 |
| Castlevania: Aria of Sorrow (USA) | 1,434 | 0 | 1,874 |
| Sonic The Hedgehog (Japan, Europe, Korea) (En) | 2,363 | 0 | 2,730 |
| Sonic The Hedgehog 2 (World) (Rev B) | 2,083 | 0 | 2,128 |

| Birth-normalized continuity on the same copied source | Pre-M16 policy | Production |
| --- | ---: | ---: |
| SMB World / SMB3 USA Rev 1 | 16 / 465 | 0 / 0 |
| Advance Wars USA Rev 1 / Aria of Sorrow USA | 601 / 295 | 0 / 0 |
| Sonic JE Korea / Sonic 2 World Rev B | 1,665 / 1,639 | 0 / 0 |

`tools/measure_track_continuity.py` rejects altered frozen input hashes, incomplete authority/input evidence, invalid frame/source/coordinate/video identities, duplicate JSON keys and nonfinite constants. Crossing and harmless-renumbering fixtures plus ten negative evidence cases pass. It preserves existing measurements with exclusive output creation. The tool's legacy policy is analysis-only and never changes emulator execution or production tracking.

Local source evidence is in `before-diagnostics-summary.private.json`, `after-diagnostics-summary.private.json` and the final `qualified-diagnostics-summary.private.json` under `test-results/milestone16/`, with `qualified-heldout-summary.private.json` for the additional inputs. Each row records its runner digest and authority result; per-game reports retain bounded examples and checkpoints. The current Release runner SHA-256 is `38c3d8cf9ae7bcb869850e8273e53e879483a6a557e8034272bff2b456bed565`. Its six legacy-policy numeric counts still agree exactly with the independently recorded pre-fix counts, and all eight production continuity differences remain zero. No source observation is relabelled as independently verified semantics.

## Replacement and authoring safeguards

The explicit [SMB reference pack](../examples/reconstruction/m16-smb-display/README.md) adds a selected player display-coordinate correction. Immediate RAM is ahead of the displayed point in two of six frozen calibration frames; maximum error is 3.605551 pixels and 4/6 lie within the pre-existing two-pixel annotation uncertainty. An optional per-mapping `frameDelay: 1` selects exact prior copied RAM, reducing maximum error to 1 pixel with 6/6 within uncertainty. A separate previously frozen six-checkpoint input sequence measures maximum 1.414214 pixels, also 6/6. Both corrected scenarios execute 644 frames twice. Native-video digests match every frozen reference; before/after checkpoint RAM/video/graphics digests match. Positions use an authored 16-pixel/unit plane, not recovered world/depth/camera. Alias 1 remains inferred rather than an observed native ID. The calibration set is not described as independent profile validation.

The bounded decoder history supports ages 0–8, requires exact copied frames, and retains native fallback during startup/gaps/reset. Zero remains the default; constants reject nonzero age. F9 exposes the age, and runner metrics disclose actual memory ages independently of current display frame identity. Optional `references[].decodedObjects` now compares decoded output directly in extraction mode; absent observations fail explicit expectations. Earlier extraction-only summaries with ordinary presentation references had no usable coordinate metric and are not accuracy evidence. A separate corrected-profile on/off experiment also preserves all 644 input/frame, selected-RAM and native-video observations. Its neutral input control intentionally has no original-input image assertions; those remain enforced by the separate frozen-reference scenarios. Raw annotations, zero-age candidate library and point metrics stay under ignored `test-results/milestone16/` and `out/`. The standalone profile has no replacement assets, no destructive commercial suppression and no automatically activated default mapping.

Profile application preserves source when the decoded instance ID is missing, zero or duplicated. The duplicate-ID fixture previously emitted two replacements while retaining the original (three actors); it now retains one original and emits none. The source-geometry cache also retains zero/unknown-source draws even when a caller supplies zero in the replacement list, preserving unrelated instances sharing a mesh/texture. Authored valid unique-instance replacement rules remain supported.

F10 adds a last-presentation source/replacement decision panel with source ID, action, rule, asset and reason. An actual PS1 original-homebrew UI session displayed all ten decoded source instances retained under the original-geometry profile, with fallback reasons; the session was closed normally. This inspection used Release with validation disabled; Debug GPU tests provide separate validation evidence. Existing reviewed asset/profile generation, precedence, exact revision matching, staged activation and rollback remain the authoring mechanisms. Inactive inferred real-game drafts are not promoted to accepted mappings.

## Native limitations and 3D qualification

The initial Donkey Kong Country failure is a native-video/graphics repeatability difference at frame 1,801. A capture-disabled two-repeat rerun and a captured two-repeat rerun each passed 4,324/4,324 frames. That is inconclusive about causation and does not justify calling it a confirmed upstream defect or blaming instrumentation. A broad Debug suite also recorded one original-PS1-fixture capture-on/off mismatch at snapshot index 77; three isolated reruns passed 1,177/1,177 assertions each. The exact RAM/video/audio component was not printed by the initial failed test; diagnostic-only logging now prints all three while preserving its exact equality assertion. These local native-boundary issues remain uncertain; no core repair, forced initialization or comparison relaxation is proposed. [Local records](../compatibility/native-limitations/m16.json).

Retail N64 remains blocked by the existing integration's boot/media boundary. PS1 retail Final Fantasy VII and Ridge Racer pass their initial native scenarios, but no reviewed commercial world/camera/object decoder exists. Commercial 3D replacement acceptance is therefore unavailable. Original N64/PS1 native/reconstruction/hybrid fixtures remain useful independent regressions, not substitutes for commercial acceptance. Final Release testing exposed a separate renderer tracking issue in the original PS1 fixture: unavailable decoding was incorrectly counted as an empty scene, aging out identities across source fallback. Preserving qualified tracks across unavailable observations fixes that interpretation; valid empty scenes still age/removal-track normally. No native capture, core initialization or equality assertion changed.

The official ares pages were cross-checked for all selected titles; local snapshots are under `out/m16-upstream/`. Title/version playability claims do not establish our exact hash's replay or reconstruction. [NES](https://ares-emu.net/compatibility/nintendo-nes-famicom), [GBA](https://ares-emu.net/compatibility/nintendo-game-boy-advance), [Genesis](https://ares-emu.net/compatibility/sega-mega-drive-genesis), [SNES](https://ares-emu.net/compatibility/nintendo-snes-super-famicom), [N64](https://ares-emu.net/compatibility/nintendo-nintendo-64), [PS1](https://ares-emu.net/compatibility/sony-playstation). PS1 remains experimental; Ridge Racer USA's row is Unknown on v125, Final Fantasy VII USA is Completable/Unverified on nightly, and Ocarina of Time USA Rev 2 is In-Game on v148 with a menu-speed note. No upstream issue was submitted.

## Acceptance limits

Independent full-game semantic identity, commercial animation/world/camera truth and commercial character mesh suppression remain unverified. Selected title-model/material acceptance is subsequently qualified below. The [implementation report](Milestone16ImplementationReport.md) records the actual critical A/B/C/D scopes and final regression evidence. No speculative performance optimization or commercial replacement profile is claimed solely to satisfy a target count.

## Measured performance

Version 2 of the existing opt-in frozen analysis benchmark retains the original extraction/descriptor/grouping/initial-tracking metrics and adds persistent tracking. It pre-fills earlier copied observations outside the measured interval, times only the last update, checks stable output fingerprints and asserts the native frame does not advance. Each distribution uses eight warmups and 64 samples. Frozen eight-frame Windows x64 Release measurements on this workstation are:

| Scenario | Persistent update median / P95 / max (ms) |
| --- | --- |
| Initial SMB World | .0055 / .0061 / .0066 |
| Initial SMB3 | .0032 / .0034 / .0087 |
| Held-out SMB World walking/jumping | .0055 / .0062 / .0068 |
| Held-out SMB3 | .0059 / .0062 / .0066 |

These are hot-cache CPU stages, not end-to-end frame pacing, GPU time, a performance improvement over the different earlier benchmark, or a real-time guarantee. The controlled 48-sprite/24-draw/64-asset/512-cell pipeline also measures grouping/tracking/clustering/matching/classification/cache/profile/baking; current app-free Release tracking median/P95/P99 is .0257/.0324/.0352 ms. Original N64/PS1 fixtures each expose ten geometry components and one moving component; their current clustering samples are .156/.1541 ms respectively. No speculative cache or geometry rewrite was needed to produce these measured correctness improvements.

<!-- M16 exact selection -->
## Initial exact-content results

Titles/revisions are catalog labels; the linked manifests provide exact file/disc-set hashes and pinned backend identity. No source path is published.

| System / title | Exact local manifest | Initial execution |
| --- | --- | --- |
| nes-ntsc / Super Mario Bros. (World) | [0b3d9e1f01ed](../compatibility/local/scenarios/m16-nes-ntsc-0b3d9e1f01ed.json) | native scenario passed; 4324/4324 frames |
| nes-ntsc / Super Mario Bros. 3 (USA) (Rev 1) | [1ddc4b429490](../compatibility/local/scenarios/m16-nes-ntsc-1ddc4b429490.json) | native scenario passed; 4324/4324 frames |
| gba / Advance Wars (USA) (Rev 1) | [4dd4bd22441f](../compatibility/local/scenarios/m16-gba-4dd4bd22441f.json) | native scenario passed; 4324/4324 frames |
| gba / Castlevania - Aria of Sorrow (USA) | [910f88d3701e](../compatibility/local/scenarios/m16-gba-910f88d3701e.json) | native scenario passed; 4324/4324 frames |
| ps1 / Final Fantasy VII (USA) (Disc 1) | [7708ae170f1c](../compatibility/local/scenarios/m16-ps1-7708ae170f1c.json) | native scenario passed; 4324/4324 frames |
| ps1 / Ridge Racer (USA) | [5329eafe1d94](../compatibility/local/scenarios/m16-ps1-5329eafe1d94.json) | native scenario passed; 4324/4324 frames |
| n64 / Super Mario 64 (USA) | [17ce077343c6](../compatibility/local/scenarios/m16-n64-17ce077343c6.json) | blocked before execution; 0/4324 frames |
| snes / Super Metroid (Japan, USA) (En,Ja) | [12b77c4bc9c1](../compatibility/local/scenarios/m16-snes-12b77c4bc9c1.json) | blocked before execution; 0/4324 frames |
| genesis / Sonic The Hedgehog (Japan, Europe, Korea) (En) | [1b7f6635bd71](../compatibility/local/scenarios/m16-genesis-1b7f6635bd71.json) | native scenario passed; 4324/4324 frames |
| genesis / Sonic The Hedgehog 2 (World) (Rev B) | [568e5e9557c4](../compatibility/local/scenarios/m16-genesis-568e5e9557c4.json) | native scenario passed; 4324/4324 frames |
| n64 / Legend of Zelda, The - Ocarina of Time (USA) (Rev 2) | [49acd3885f13](../compatibility/local/scenarios/m16-n64-49acd3885f13.json) | blocked before execution; 0/4324 frames |
| snes / Donkey Kong Country (USA) (Rev 2) | [628147468c35](../compatibility/local/scenarios/m16-snes-628147468c35.json) | native repeatability difference; 3963/4324 frames |

## Qualified retail 3D continuation

The selected Ridge Racer title now has one live 560-quad model, 609 unique native nodes and a derived model-frame camera. A separately scoped original checker material preserves native deformation. Strict repeat passes 4,328 frames; source/material Release Vulkan scenarios and the material Debug/validation scenario each pass 2,400 frames. At the independent later checkpoint, all 12 native silhouette edge references are within two pixels, and native captures match the previously frozen image. No full-game/world/entity/clip or broad-RAM equality claim is made. See [results and exact local recipes](Milestone16Ps1ModelResults.md) and [requirement audit](Milestone16CompletionAudit.md). Earlier failed page-fingerprint trials, race replay at2704 and broad randomized-RAM inequality remain local evidence.
