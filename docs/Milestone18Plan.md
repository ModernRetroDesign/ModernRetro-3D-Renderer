# Milestone 18 implementation and evidence plan

This work implements the supplied Milestone 18 specification as presentation and
integration through existing interfaces. No emulator/adapter source changes,
dependency upgrades, new cores, game patches or publication are authorized.

Before implementation the source was checkpointed in `out/m18-baseline-source.zip`,
SHA-256 `41373ee77e9b38990bd404c215d631bfffc884fbfca49a7646d60a70ba5d5073`.
The private file inventory is `test-results/milestone18/baseline-source.private.json`.
Preexisting uncommitted work, captures and experimental binaries are retained.

Baseline: Release 50/50 passed (132.68 s); Debug 50/50 passed (310.40 s).
Both builds succeeded using pinned dependencies and synchronization validation.
Logs: `out/m18-baseline-*-{build,tests,lasttest}.log`.

The static glTF reader rejects animation. Reuse existing sprite baking, atlas
loading, actor observations, stable event IDs, per-instance suppression, resource
staging, profile schemas and community package privacy controls.

Implement incrementally: bounded skeletal import and CPU reference; playback,
blending, root protection, retargeting; GPU skinning; profile/source integration
and attachments; skeletal directional baking; authoring; original N64/PS1
acceptance; eligible exact-revision retail regression; performance/scope/license
and privacy checks. Record measured results separately. All 65 criteria require
an evidence audit; absent commercial character ground truth remains unavailable.

## Executed outcome

Implementation and the 65-criterion audit are complete within their documented
scope. Final Release passes 54/54 (159.38 s), Debug 54/54 (471.20 s), app-free
Release 15/15 (12.08 s). Both full configurations include 25 GPU tests. The fresh
release passes all three extracted profile/N64/PS1 GPU smokes. Protected baseline
files and emulator pins remain unchanged. Acceptance E remains conditional because
no eligible verified commercial character/animation mapping is available; actual
SMB display/scene and Ridge Racer title-model regressions are recorded separately.
See [measured report](Milestone18ImplementationReport.md) and
[criterion audit](Milestone18CompletionAudit.md), which supersede planned results.
