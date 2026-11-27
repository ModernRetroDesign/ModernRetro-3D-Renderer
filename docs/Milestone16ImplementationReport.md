# Milestone 16 implementation and acceptance report

The PS1 continuation now has actual retail model/material and independent camera evidence: [selected-model results](Milestone16Ps1ModelResults.md), [source/integration review](Milestone16Ps1SourceReview.md). The earlier checkpoint table below is preserved historical evidence. The primary Release suite passes 44/44 (113.47 s), including the added standalone model-profile test. The full isolated Debug suite passes 43/43 (262.25 s), followed by passing final activation checks and six affected primary Debug checks. App-free native passes 24/24 plus its added profile check; mock-only passes 9/9 plus its added profile check. The pinned public retail recipe also passes 2,400 primary Debug frames with Vulkan validation. The original SDK and prior primary binaries/cache remain preserved; both primary Debug/Release builds now use the explicitly qualified expanded SDK. The [requirement audit](Milestone16CompletionAudit.md) records acceptance scopes and remaining limits.

November 20, 2026. The bounded implementation delivers measured real-game continuity and display-coordinate corrections, shared replacement safeguards, an explicit experimental profile, and reproducible regression evidence. **Commercial 3D material replacement is qualified for the selected Ridge Racer title model. General native entity/world recovery, commercial mesh suppression and whole-game reconstruction remain unverified.** See the [campaign and exact revisions](Milestone16Campaign.md), [structured defects](Milestone16DefectBacklog.json) and [scope rules](../AGENTS.md).

## Changes and evidence

| Correction | Evidence and resulting behavior |
| --- | --- |
| Frame-wide association and canonical births | Six NES/GBA/Genesis inputs: 8,127 differing numeric assignments become zero; birth-normalized continuity differences fall 4,681→0. Two additional walking/jumping sequences add 500→0. This is an ordering invariant on source candidates, not semantic precision/recall. |
| Preserve contested edges | A controlled crossing/tie regression verifies that a weaker candidate cannot reclaim a track already contested by stronger equal matches. Both iteration orders preserve uncertainty. |
| Protect observed identities | Unlabelled nearby effects cannot consume the reviewed-ID track. Authored constant instance aliases remain inferred instead of being presented as observed native IDs. |
| Component ownership in sprite grouping | Unknown bridge parts cannot join two distinct verified objects through transitive union operations. |
| Visual continuity boundaries | Content changes, explicit known scene changes and rewind start a new tracking epoch. Removed tracks are untracked; obsolete velocity entries are pruned. Unknown scene evidence stays unknown. |
| Unknown-source geometry suppression | Zero/absent source identity cannot suppress a draw; unrelated instances sharing geometry/texture handles remain. |
| Duplicate replacement protection | Missing, zero or duplicate decoded IDs retain source and emit no replacement. A duplicate fixture changes from three actors to one retained original. Replacement resumes when a unique valid ID returns. |
| Missing decoder observations | The PS1 regression exposed unavailable decoding being treated as an empty scene. NativeScenarioHost now preserves qualified tracks during unavailable observations; a successfully decoded empty scene still advances removal evidence. Exact identity comparisons are retained. |
| Selected SMB display coordinates | A profile-declared age selects exact copied RAM observations. Six calibration points improve from maximum 3.606 pixels / 4 of 6 within two pixels to maximum 1 pixel / 6 of 6. A separate previously frozen six-point sequence measures maximum 1.414 pixels / 6 of 6. |
| Explicit reference availability | Optional checkpoint `decodedObjects` measures decoder output independently of rendered presentation. Missing decoder/objects fail explicit expectations. An explicit presentation expectation without a scene also fails, instead of being mistaken for an accuracy pass. |

The seven initial focused failures were recorded before their fixes in `out/m16-pre-fix-*-tests.log`. The SMB zero-age candidate fails frozen positional checks at 406/618; its corrected counterpart and independent sequence pass with the same fixed tolerance. The PS1 tracking-gap failure is retained in `out/m16-acceptance-release-tests.log`. None of these corrections changes native execution or relaxes comparisons.

## Real-game scope

The campaign attempted twelve exact revisions, two each for NES, GBA, Genesis, SNES, N64 and PS1. Initial eight native scenarios pass: SMB World, SMB3 USA Rev1, Advance Wars USA Rev1, Aria of Sorrow USA, Sonic JE/Korea, Sonic2 World RevB, Final Fantasy VII USA Disc1 and Ridge Racer USA. N64 Mario64/Ocarina and SNES Super Metroid are blocked before execution at existing integration boundaries. DKC USA Rev2 initially diverges at 1801; subsequent capture-off and captured two-repeat runs pass. The table/manifests in the campaign preserve exact hashes, frame counts and narrower qualifications.

Commercial improvements are grounded in actual source observations and frozen native-video annotations. Shared tracker qualification covers 12,408 group observations over 2,930 post-warmup frames. The eight authority comparisons cover 14,510 input/frame, selected-RAM and native-video observations. The six original NES screen references retain mean best-box IoU .822917 and 6/6 coverage at .5. Their best-reference-associated candidate has one birth origin across checkpoints, which is oracle-associated consistency rather than automatic semantic classification.

No commercial world mesh, recovered 3D camera or animation-state decoder is certified. Retail PS1 native execution is separate from its screen-space capture and unknown semantic/world association. N64 retail execution remains blocked; original N64/PS1 homebrew provides independent source, camera and hybrid regressions.

## Profile, camera, animation and environment qualification

The [standalone SMB profile](../examples/reconstruction/m16-smb-display/README.md) matches one exact ROM hash and requires explicit selection. It maps selected screen-coordinate fields into an authored 16-pixel/unit plane with an authored orthographic camera. Instance alias 1, Z=0, bounds, health/action defaults and fixed camera are conventions. They do not establish sprite ownership, native world/depth, physics, health or full-game semantics. There are no replacement assets or destructive commercial suppression rules in this pack. Default profiles and their verified mappings remain unchanged.

`frameDelay` is an optional, bounded 0–8 mapping extension; existing zero-age documents omit the new key. Constants reject nonzero age. History owns copied snapshots, respects the existing memory budget, requires an exact frame and clears across reset/rewind/invalid state. Missing history and skipped observations return waiting/native fallback. Display frame IDs remain current; decoder diagnostics report actual memory ages. F9 exposes the mapping age. Old readers reject unfamiliar extensions. Profile validation and exact revision matching use the existing schema/loader and content hashes; existing staged activation, rollback and save-copy mechanisms are retained.

F10 explains each last-presentation replacement decision with source, rule, asset, action and reason. An actual original-PS1 UI inspection displayed all ten source instances retained with fallback reasons; it was closed normally. That inspection used Release with validation disabled, independently of Debug Vulkan validation.

2D environment coverage and original layer/composition regressions remain supported. The new SMB evidence improves selected actor/display alignment; it does not reconstruct untouched tiles or promise parallax, collision, transitions or occlusion for the commercial game. Geometry grouping/suppression fixes have controlled original-source regressions. Original N64 and PS1 fixtures each expose ten geometry components with one moving component. The independent original-PS1 projection measurement reaches maximum 1.55887 pixels against a fixed two-pixel threshold. No new commercial camera solution is claimed.

Existing sprite animation regressions check directional sampling, hysteresis, native feet bounds, one-shot clamping, state/pose resets, clocks, per-instance source suppression and depth occlusion. The hybrid Vulkan acceptance preserves emulator-owned X/Z movement and camera controls on original assets. These remain controlled/original-fixture results. Commercial animation states, transition timing and replacement clips are unverified; the SMB profile does not label its generic animation defaults as observed native animation.

## Performance

The opt-in frozen NES benchmark v2 measures the original four stages plus a persistent final update after untimed prefill. It uses eight warmups and 64 samples on at most eight copied frames, checks stable output fingerprints and verifies the native frame does not advance. The measured distributions and environment are in the campaign. Final persistent medians/P95 are .0055/.0061 ms for SMB and .0032/.0034 ms for SMB3; held-out samples are .0055/.0062 and .0059/.0062 ms. These are hot-cache CPU stages, not end-to-end pacing or a performance speedup claim. A comparable archived pre-fix persistent benchmark is unavailable; correctness before/after metrics must not be misrepresented as a speedup.

The controlled app-free 48-sprite/24-draw/64-asset/512-cell pipeline measured tracking median/P95/P99 .0257/.0324/.0352 ms. Original N64/PS1 component clustering samples measured .156/.1541 ms. A speculative cache, renderer or geometry rewrite was unnecessary for these correctness corrections. The subsequent selected PS1 source/material Vulkan runs measure 600 post-warmup frames each: total CPU-wall median/P95 10.9112/11.4195 and 10.9740/11.5315 ms. Extraction and model qualification add measurable cost; these are observed scoped costs, not an isolated comparative speedup. Detailed distributions and limitations are in the selected-model results.

## Regression and source identity

The expanded-SDK isolated checkpoint passes 43/43 Release (109.88 s) and 43/43 Debug (262.25 s), including all 23 GPU-labelled tests in each configuration. Debug synchronization validation and the actual 2,400-frame retail material run report no VUID/validation error. Final cancellation/status refinements receive separate passing Release/Debug Vulkan authoring checks. Exact new source/profile/native and executable identities remain in local reports; the source gate still verifies 24 integration files, 24 overlays, 3,633 ares and 637 SameBoy files with four negative checks. The table and digests below describe the earlier preserved checkpoint, not the changed observer binary.

Baseline full suites passed Release 40/40 (108.76 s), Debug 40/40 (260.28 s). The first implementation qualification passed 41/41 in each configuration before the optional profile/reference extension. Final consistent rebuilds and tests pass:

| Configuration / check | Result | Evidence under ignored output |
| --- | --- | --- |
| Full Release | 42/42; 109.24 s | `out/m16-release-final-tests.log` |
| Full Debug | 42/42; 262.75 s | `out/m16-debug-final-tests.log` |
| App-free native Release | 24/24; 48.75 s | `out/m16-headless-final-tests.log` |
| Mock-only Debug | 9/9; 22.77 s | `out/m16-mock-final-tests.log` |
| Debug GPU/Vulkan | All 23 GPU-labelled tests pass; validation enabled in renderer sessions; zero reported VUID/validation errors | Debug CTest log and `out/build/verified/Testing/Temporary/LastTest.log` |
| Additional actual commercial held-out Vulkan run | 1,288/1,288; validation enabled, no errors; source/extraction scope | `out/m16-heldout-vulkan.log` |
| Compatibility schemas | Six schemas, 65 documents, 14 negative mutations | `tools/validate_compatibility_examples.py` |
| Reconstruction/profile schemas | Ten schemas/examples, 26 negative mutations | `tools/validate_reconstruction_examples.py` |
| Continuity evidence | Crossing/harmless-renumbering fixtures and ten negative cases | `tools/measure_track_continuity.py --self-test` |
| Source/overlay gate | 24 integration entries, 24 overlays, unchanged 3,633/637 upstream files, four negative cases | `out/m16-scope-verification.json` |

The final Release runner digest is `38c3d8cf9ae7bcb869850e8273e53e879483a6a557e8034272bff2b456bed565`. Current six-game and two held-out diagnostics confirm the published continuity counts and native/capture equality; final profile measurements are in `test-results/milestone16/profile-reference-metrics.private.json`. The corrected profile additionally preserves 644 compared native/capture observations. A public-source scan found no configured private library/firmware root in changed/new source files. The earlier failures remain evidence, rather than being erased by these passing runs.

At the earlier checkpoint, the unchanged observation-only ares native DLL is `c09495c5da7dcc9edad31f845c72a9c083c809b3a34ede4d47de50ae26ecb63e`. ares v148 commit `0aafd85789215e84e1e43415c07d4c88461b7899` and SameBoy 1.0.5 commit `ea667ad79aa28409f034b1fd6da7304e1844750d` remain pinned. The scope gate verifies 24 reviewed integration files, 24 overlays, 3,633 unchanged ares files, 637 unchanged SameBoy files and four negative checks. No emulator adapter/core instrumentation change was necessary at that checkpoint. The continuation separately reviews and qualifies the host collector capacity change; no hardware-emulation behavior is changed.

All commercial files, firmware, captures, copied observations and source-library paths stay in ignored `test-results/` and `out/`. Public local-suite metadata contains content hashes and input recipes only and is separate from redistributable CI. No dependency, proprietary asset, network service, game patch, emulator repair or upstream submission was added. Original project additions remain MIT; existing dependency notices are retained.

Reproduce the existing configurations after following [Building.md](Building.md) for the pinned SDK/toolchain environment:

```powershell
cmake --build out/build/verified --config Release
ctest --test-dir out/build/verified -C Release --output-on-failure -j 1
cmake --build out/build/verified --config Debug
ctest --test-dir out/build/verified -C Debug --output-on-failure -j 1
python tools/measure_track_continuity.py --self-test
python tools/validate_compatibility_examples.py
python tools/validate_reconstruction_examples.py
python tools/verify_emulator_scope.py --self-test
```

Full local source/archive verification additionally supplies the pinned SDK/source/archive paths to the scope checker; `out/m16-scope-verification.json` records that stronger audit. Commercial trials use the campaign commands and locally supplied exact content. The explicit coordinate library needs its own `--profiles` root; the native baseline suite deliberately keeps the normal library. Private full recording export can exceed the existing JSON node budget on long graphics-rich scenarios; the current campaign uses bounded group evidence and summary reports rather than increasing that limit or claiming a missing recording exists.

## Remaining native uncertainty

Two native-boundary mismatches remain documented without attributing them to an unproved upstream defect: the initial DKC repeat difference and one broad Debug original-PS1 RAM/video/audio equality failure at snapshot index 77. Three isolated PS1 reruns passed all 1,177 assertions each; later qualification does not erase the failed evidence. Diagnostic logging now prints the three digest components without changing equality. See [native limitation records](../compatibility/native-limitations/m16.json).

The separate PS1 **tracking** gap above is a renderer interpretation defect, corrected without changing the native boundary. Crash2's older replay failure remains unqualified. Official ares title/version compatibility was cross-checked for all selected titles; ares PS1 is experimental. Local passing or divergent replay does not establish full-game upstream compatibility or a confirmed emulator bug. There was no stock-frontend verification or upstream report submission.

## Critical acceptance and success criteria

| Critical scenario | Actual scope |
| --- | --- |
| A: real commercial 2D correction | Verified for shared candidate continuity and selected SMB display coordinates against frozen native-video references, including independent inputs. Native authority checks are scoped to recorded inputs, selected RAM and framebuffer digests. Untouched environment/full semantic replacement is not certified. |
| B: commercial 3D replacement | Qualified for the selected actual Ridge Racer title model: 560 quads, derived model-frame camera, original material replacement, strict 4,328-frame repeat, two 2,400-frame Release Vulkan cases and a 2,400-frame Debug/validation material case. Twelve held-out native silhouette edges are within two pixels. This keeps source geometry and does not certify native gameplay identity, recovered world placement, commercial mesh suppression or whole-game replacement. |
| C: supported 3D hybrid | Original N64/PS1 native/Vulkan fixtures verify movement, directional sprites, feet, occlusion, suppression, animation and identity; authorized original assets only. |
| D: cross-game reusable correction | Verified ordering-continuity correction on six real NES/GBA/Genesis scenarios plus two additional NES inputs; controlled original fixtures cover shared grouping/suppression/identity safeguards. No untested commercial semantic generalization is claimed. |

| Prompt criteria | Evidence / qualification |
| --- | --- |
| 1–5: architecture and gameplay authority | Scope gate, pinned native binaries, unchanged core/game sources, consented on/off comparisons; no full hidden-state/save-state equivalence claim. |
| 6–12: campaign and correction evidence | Twelve attempted revisions, before/after metrics, fourteen correction/diagnostic records, separate exact-ROM coordinate and selected-model packs, retained failures. |
| 13: improved association | Verified on selected source-candidate invariants and controlled observed identities; commercial semantic precision/recall remains unverified. |
| 14–16: wrong/duplicate replacements and suppression | Controlled original-source and Vulkan regressions; no fabricated commercial replacement count. |
| 17: selected identity stability | Metamorphic normal/reversed continuity and controlled verified-ID tests; not full-game semantic identity. |
| 18: 2D alignment | Selected SMB point correction, preserved sprite-box reference coverage and existing environment regressions; commercial full environment unavailable. |
| 19–20: N64/PS1 evaluation | Native/source/reconstruction/hybrid fixtures evaluated; attempted retail results and missing 3D semantic evidence documented. |
| 21–22: camera and animation | Measured original-PS1 projection and native/Vulkan animation/hybrid regressions. Retail model-frame camera/deformation is measured for the title flag; gameplay-world camera and native animation clips remain unavailable. |
| 23: honest partial reconstruction | Explicit throughout profile, database, campaign and this report. |
| 24–27: profiles, revision matching and validation | Optional copied-observation age, exact-ROM pack, strict parser/schema negative cases, profile CLI and existing matching tests. |
| 28–30: preservation, rollback and reusable coverage | Default verified profiles unchanged; existing staged activation/rollback tests; new controlled and six-game continuity regressions. |
| 31–36: previous/new/native/GPU checks | Final qualification table; earlier intermittent failures retained separately. |
| 37: performance | Frozen CPU distributions with source/frame identity and native-frame guards; scoped retail CPU/GPU distributions added; no unmeasured speedup or whole-game pacing claim. |
| 38–41: privacy, licensing and status | Ignored private content; public metadata segregation; unchanged dependencies/notices; README/status/campaign updated. |

## Modified implementation areas

The continuation also adds `ProjectionModel.hpp/.cpp`, causal `Ps1Projection.cpp`, complete-page texture capture separated from primitive identities, strict model schema/decoder and geometry-presentation qualification, model metrics/fingerprints, explicit inspector provenance, staged/cancellable live activation and critical-issue retention. It adds the standalone Ridge source/material pack, local replay recipes, source review, result report and full requirement audit. Host collector capacity changes are separately reviewed B integration; there are no emulator-source behavior changes.

Final contract review also requires a common GPU drawing origin within each selected group, accepts equivalent uniform VRAM back-buffer origins, rejects mixed origins and removes generic actor/health/AI/clip defaults from visual-only model groups. These receive final affected Release5/5, Debug2/2 and headless/mock2/2 checks, plus another passing4,328-frame strict repeat and2,400-frame pinned primary Debug/validation recipe. Source deformation is not an independently annotated native visible-frame phase or clip-state claim.

- `src/analysis/AnalysisTracking.cpp`, `DeclarativeDecoder.cpp`, `DeclarativeProgram.cpp` and their public decoder headers: association, evidence provenance and copied-observation ages.
- `src/reconstruction/Recognition.cpp`, `Reconstruction.hpp`: sprite-component ownership and scoped visual-track lifecycle.
- `src/profiles/ProfilePresentation.cpp`, `ProfilePresentation.hpp`, `src/scene/GeometryPresentation.cpp`: unique-instance replacement and source retention.
- `src/compatibility/InputDiagnostics.cpp`, `NativeHost.cpp`, `Metrics.cpp`, `Models.cpp`, `Compatibility.hpp`: bounded real-source measurements, persistence through unavailable decoding and explicit independent decoder references.
- `src/application/GameAnalysisUi.cpp`, `ReconstructionWorkspace.cpp`: observation-age authoring and replacement decisions.
- `tests/Analysis.cpp`, `Compatibility.cpp`, `Reconstruction.cpp`, `Ps1.cpp`, `CMakeLists.txt`: regressions, profile/schema checks and diagnostic-only native digest detail.
- `tools/measure_track_continuity.py`, compatibility/reconstruction validators and profile/manifest schemas: reproducible evidence checks; optional schema QA remains build-time tooling.
- `examples/reconstruction/m16-smb-display/`, `compatibility/local-m16.json`, fourteen local manifests and twelve exact database records: explicit experimental profile and private-content campaign metadata. Public CI content selection is preserved.
- Campaign/backlog/plan/report, README, development status, authoring/library/workspace/license/dependency documentation. Existing uncommitted PS1-review/scope documents were preserved; their restoration of experimental ares PS1 is an earlier user request, not a new core integration.

## Milestone 17 priorities

1. Freeze more independent annotations around scrolling, scene transitions, removal/reacquisition and camera changes. Validate the selected SMB coordinate pack outside its current states before expanding or promoting capabilities.
2. Extend the qualified PS1 title model toward independently reviewed gameplay entities, world placement and per-instance ownership before commercial character mesh/sprite suppression. Preserve the selected-model versus world distinction. Keep retail N64 boot/media work classified as integration; do not develop hardware emulation to unblock it.
3. Establish native animation-state/transition references and asset ownership separately from screen-group continuity; preserve alias-versus-observed-ID distinctions.
4. Investigate the retained native-boundary mismatches through observation-off and stock-frontend evidence when feasible. Report suspected upstream issues without repairs, forced initialization or relaxed assertions.
5. Isolate full-pipeline CPU/GPU pacing, page conversion and dynamic-mesh upload cost on the qualified title model before optimizing. Extend measurement to gameplay only after its source/semantic contracts are verified.
