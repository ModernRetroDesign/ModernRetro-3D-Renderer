# Milestone 15: descriptor coverage and frozen analysis timings

The November 20, 2026 [PS1 backend decision](PS1CoreReview.md) supersedes the historical PS1 deferral mentioned below. These measurements are unchanged.

Measured November 19, 2026, after recovery commit `f712003`. This records the F10/benchmark stage; [final acceptance](Milestone15CompletionAudit.md) includes subsequent source-interpretation work. This stage changed no adapter, generated overlay, emulator source, pin, firmware or gameplay state.

## F10 verification

Source Graphics now counts and labels complete, first-tile-only and address-only descriptors for the selected history frame. Detected Objects reports its own analysis frame and worker duration. The history slider and result panel can refer to different frames, so these labels keep that distinction visible. F10 uses the same bounded display scaling already established for F11; the first inspection at the current large display surface exposed undersized controls, and the rebuilt panel was inspected again.

Actual Release UI checks used the local SMB3 USA Rev 1 content and the repository-authored GBA fixture. SMB3 displayed seven complete descriptors at source frame 1715, zero first-tile/address-only descriptors and camera unavailable. Collection was disabled to freeze eight observations while original emulation continued; analysis published a Suggested group at frame 2498, separately from selected source frame 2491. No mapping or replacement was accepted. The GBA fixture at frame 1782 showed **three complete / one first-tile-only / zero address-only**, including the partial primitive's label. Both sessions closed normally. Logs: `out/m15-f10-inspection-scaled.log`, `out/m15-f10-partial-inspection.log`; computer-use observations are retained in the local chat. No commercial screenshot or source asset was added to public fixtures. Address-only recognition remains covered by the existing malformed/missing-source unit cases; it was not fabricated inside a running emulator for this UI check.

## Isolated Release baseline

The opt-in app-free command adds `--benchmark-analysis` to the established `--analyze-input --confirm-local-data` workflow. Both builds had finished; no project build, GPU test or UI inspection ran concurrently with these timing runs. The measured application was Windows x64 Release, MSVC 14.44, on the local Intel64 Family 6 Model 183 Stepping 1 processor. Eight warmups precede 64 measured repetitions per case. The last eight actual capture frames are frozen in memory. Each repetition extracts the latest published snapshot, constructs observations from the copied history, groups that history and publishes the latest groups into a fresh tracker. The native frame must remain unchanged, and an output fingerprint over sampled signature/group/tracking fields must be stable across repetitions. That fingerprint is a consistency check, not proof of complete object equivalence.

| Scenario / retained frames | Sprite samples in history | Latest candidate groups / ambiguous | Extraction ms, median / P95 | Descriptor ms per frame, median / P95 | Grouping ms per history, median / P95 | Initial tracking ms, median / P95 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| SMB3 original / 857–864 | 152 | 7 / 2 | .0024 / .0030 | .039875 / .052975 | .0563 / .0996 | .0062 / .0066 |
| SMB3 held-out / 887–894 | 152 | 7 / 2 | .0030 / .0052 | .0412375 / .047675 | .0578 / .0757 | .0071 / .0101 |
| SMB cross-game / 437–444 | 72 | 2 / 0 | .0022 / .0030 | .01095 / .0118 | .0211 / .0223 | .0016 / .0019 |

Every sampled descriptor was complete, all 64 repetition fingerprints were stable per case, and the native frame stayed unchanged. The two ambiguous SMB3 groups are still candidates, not resolved semantic objects. The three authority runs again matched recorded input/frame, selected CPU RAM and native video observations over **864 / 894 / 444** frames with zero corrected sprite-signature mismatches or unavailable descriptors. Their exact hashes, input sequences and source-index reference limitations remain documented in [sprite verification](Milestone15SpriteVerification.md).

This measures warm snapshot decoding and a bounded sprite-analysis workload. It excludes emulator stepping, rendering, UI, IO, worker scheduling, tile classification, asset matching, persistent tracker updates and full F10 analysis. It is a baseline, not an optimization claim, real-time guarantee, cold-cache bound or full-game benchmark. The observed F10 worker duration includes different work and must not be compared directly with one benchmark column. Maximum values, including scheduling outliers, remain in the private reports.

Private evidence: `test-results/m15/analysis-timing-{original,heldout,crossgame}/analysis-benchmark.private.json`, the matching `input-diagnostics.json` and native capture reports, and `out/m15-analysis-timing-{original,heldout,crossgame}.log`. Source identities are linked through `captureReport` and context metadata. The native DLL remains `c09495c5da7dcc9edad31f845c72a9c083c809b3a34ede4d47de50ae26ecb63e`; application code is the working-tree continuation above `f712003`. No binary or old report was relabeled.

## Validation

Both rebuilt configurations passed the **20/20 affected regressions**: compatibility/library, original eight-family native coverage, observation authority, extraction/recognition and four Vulkan reconstruction/workspace cases. Release took 47.14 seconds; Debug took 122.20 seconds. Debug's captured test output confirms RTX 5080 validation enabled; no validation errors were reported. Logs: `out/m15-coverage-{release,debug}-tests.log`. The prior recovery's full 39/39 suites are historical separate runs; they are not relabeled as tests of this continuation. The reviewed 24 integration files/24 overlays and unchanged native DLL were checked again. CLI negative checks reject benchmarking without input diagnostics and reject the existing GBA manifest before native loading. Saved timing reports pass frame/count and finite ordered-distribution checks. No synthetic performance threshold or universal timing guarantee was added.

## Remaining scope

These historical observations support the descriptor correction and explain its cost. The subsequently identified Game Boy conversion gap is fixed and qualified in [shared interpretation](Milestone15GameBoyInterpretation.md); independent bounded native-video player references and the transparent-part correction are measured in [reference verification](Milestone15SpriteReferenceVerification.md). General semantic identity, world/camera/animation mappings and larger external annotation corpora remain unverified; no commercial mapping was accepted. PS1 retail expansion and core repairs remain deferred.
