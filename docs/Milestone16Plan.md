# Milestone 16 implementation plan and evidence index

Started November 20, 2026 from the supplied complete Milestone 16 implementation prompt. The active goal is real-game reconstruction/replacement quality within the existing C++20/Vulkan framework. Emulator execution, timing, hardware and games remain unchanged and authoritative. Pinned ares v148 and SameBoy 1.0.5 remain selected; the reviewed observation-only SDK remains active. The existing experimental ares PS1 backend is authorized.

## Baseline and campaign

The configured local library was resolved from the existing M14 private catalog and is available. No sample path or alternative configuration was introduced. Previous uncommitted PS1-review work is preserved. `out/m16-baseline-source.zip` and `test-results/milestone16/source-baseline.private.json` preserve starting source/hashes, without commercial content. The actual source paths, firmware configuration and exact selected identities remain under ignored `test-results/milestone16/`.

Release baseline build succeeded and the existing full suite passed **40/40** (108.76 seconds); Debug baseline passed **40/40** (260.28 seconds). Local logs use `out/m16-baseline-*`. Prior M15 results are historical evidence, not substituted for these new baseline checks.

Initial bounded selection: two NES, two GBA, two Genesis, two SNES, two N64 and two PS1 scenarios (12 attempts, at most two per system). Existing supported retail scenarios are preferred; N64/SNES execution may remain blocked by the established media/boot scope. Initial run uses the existing isolated library runner with 1,800 warmup frames, the existing input sequence, two repeats and a 90-second per-game bound. These boot/menu scenarios are an initial baseline, not gameplay or reconstruction acceptance. No Crash 2 repair campaign is planned; its recorded limitation is retained.

## Work sequence and acceptance

1. Finish Debug baseline, inspect exact campaign reports, and record per-game native/extraction/semantic/geometry/camera/animation availability. Select actual reproducible renderer defects; do not infer semantic correctness from a native pass.
2. Extend existing diagnostics with bounded persistent-track and source/replacement association evidence where needed. Capture real before-fix behavior. Inspect source-index grouping, track lifetime/ambiguity, coordinate spaces and suppression before choosing corrections.
3. Add focused reproductions, implement narrow corrections, and measure identical real-game scenarios plus held-out/cross-game cases. Candidate checks include observation-order stability, authoritative identity protection, distinct-instance grouping and source suppression. These are investigation candidates until reproduced, not claimed fixes.
4. Author revision-scoped reusable profile/rule corrections only where evidence supports them; retain ambiguity and source fallback elsewhere. Exercise precedence, validation, reload and rollback. No automatic overwriting of verified mappings.
5. Evaluate 2D alignment, source N64/PS1 geometry, camera and animation using available evidence and independent controlled fixtures. Retail world/camera/geometry gaps remain explicit. Critical acceptance A/B/C/D each needs its own actual evidence or recorded limitation.
6. Measure appropriate accuracy/performance, run affected and full native/Vulkan regressions, inspect privacy/license/scope gates, and update compatibility/profile status, defect backlog and completion report. Mark the goal complete only when its actual deliverables and justified limitations are documented.

## Required evidence

Each defect needs exact content/backend/profile identity, scenario and checkpoints, first incorrect layer, source evidence, expected/observed behavior, before/after metric, regression and remaining uncertainty. Distinguish synthetic original fixtures, real-game observations, independent annotations and metamorphic invariants. Ordering stability is not semantic precision/recall. A commercial 3D replacement cannot be certified from an original-homebrew fixture.

Campaign outcomes are in [Milestone16Campaign.md](Milestone16Campaign.md); implemented corrections and criterion-level limits are in the [implementation report](Milestone16ImplementationReport.md). The earlier checkpoint passed Release/Debug 42/42, app-free native 24/24 and mock-only 9/9. The subsequent selected retail PS1 model/material qualification is recorded below and in the completion audit. It does not certify whole-game/world/entity recovery.

## PS1 continuation toward the remaining 3D acceptance

The [current source review](Milestone16Ps1SourceReview.md) supersedes the checkpoint's qualification for the new extension. A separate bounded observer build now captures the complete repeatable Ridge Racer title flag: 560 quads, 607 GPU submissions and 580 GTE operations without drops. Prior-interval source association is measured; the subsequent selected-model camera and material replacement are implemented and measured in [the model results](Milestone16Ps1ModelResults.md). The former SDK remains preserved; the qualified expanded SDK is now used by both primary build configurations. The extended race replay diverges with observation disabled and is not an emulator-repair target.

The continuation used actual native input/depth/transform observations to reconstruct the complete selected model, verify its camera/projection against independent GPU/native-video evidence, author a revision-scoped source/asset mapping and render source/material variants in Vulkan. The source-model frame is not labelled as game-world coordinates or native entity identity. Material replacement is reported as such; controlled suppression tests are not relabelled as commercial mesh-replacement evidence.

Delayed profile activation was reproduced and corrected with safe staging and actual subsequent observations. The prior presentation continues until readiness, cancellation or a rejected staged contract. Real NES/Vulkan tests verify no extra Step/reset or fabricated historical sample.

Final results and requirement-level qualifications are recorded in [the completion audit](Milestone16CompletionAudit.md). The next-work paragraphs above preserve the investigation sequence; the selected model and safe delayed activation are now implemented and tested. Broader gameplay semantics/world/animation evidence remains an explicit limitation.
