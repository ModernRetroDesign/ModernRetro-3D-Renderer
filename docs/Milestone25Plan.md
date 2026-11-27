# Milestone 25 implementation plan

Scope A: project authoring, immutable renderer assets, package management and
presentation activation. No emulator changes, dependency upgrades or new native
save-state capability. N64 and retail/disc PS1 production states remain disabled.

The post-M24 feature, inventory and acceptance audits are the baseline. Existing
profile interchange, reconstruction, wizard, registry and component formats stay
authoritative. New project metadata coordinates them. Complete remaster directory
packages have their own version, bounds and rights review; legacy interchange
limits are not widened.

Implementation proceeds in separately tested increments:

1. Private immutable asset/revision storage, one saved HEAD, bounded document
   undo/redo, independent Save As, writer lease, autosave and recovery candidates.
2. Existing-validator dependency closure, complete package integrity/rights and
   project/package preflight. Explicit optional fallback, exact game/core identity.
3. Persistent transactional installed registry, deterministic conflicts and
   reversible activation, update/rollback/uninstall with verified ownership.
4. Connect existing authoring workspaces and the Project and Packages UI. Keep
   drafts, validated documents and live resource installation distinct.
5. Actual process-termination tests and owned full-component end-to-end workflow,
   two conflicting packages, native authority checks and failure/performance work.
6. Release art CLI inclusion, private extracted release verification, documentation,
   machine acceptance matrix and affected/full regression checks.

The private baseline checkpoint preserves 1,040 source files in
`out/m25-baseline-source.zip`; hashes are in
`test-results/milestone25/baseline-source.private.json`. Evidence from M24 and the
post-M24 audit must not be overwritten. New evidence uses `test-results/milestone25`.

Acceptance is measured, not inferred from schemas, unit tests, UI buttons or this
plan. A criterion stays partial/unverified until its real workflow has executed.
The full 67-criterion prompt remains the acceptance contract.
