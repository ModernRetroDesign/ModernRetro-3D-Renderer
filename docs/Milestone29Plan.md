# Milestone 29: application accessibility, localization and release qualification

The later direct-opening request supersedes the original library-first primary
journey. Qualify Home/Settings → Open Game → ordinary media/firmware/preflight →
original or compatible remaster presentation → menu return. Library indexing and
setup remain optional under Tools. This does not remove any original authoring,
input, privacy, migration, package or Release/Debug requirement. See
[the current interface](ApplicationExperience.md) and
[direct-opening acceptance](DirectGameOpening.md).

Work is in progress, not release qualified. The frozen pre-change repository is
bddace8792a9e1386b77d8fd4c9fc3acf229eb43 plus the preserved dirty workspace.
The private baseline checkpoints 1,382 source/configuration/report files and all
867 Git status entries. None of that pre-existing work is discarded.

At the initial baseline, the same-runtime-source complete suites were Release
144/154 and Debug 146/154, zero skips. These and the earlier M28 154/154 results
remain historical evidence. Later complete gates and the current-source scope
are recorded in [the verification report](Milestone29Verification.md); old
successes do not replace current-source qualification. The benchmark's
180-second limit and strict recording/input comparisons remain unchanged.

Implementation proceeds in small verified phases:

1. Audit application workspaces, input, preferences and release boundaries;
   checkpoint existing evidence and establish the 84-item acceptance matrix.
2. Add private persistent UI scale/themes/large targets/reduced-motion settings,
   accessible primary controls and keyboard focus/input ownership. Core preference
   and contrast tests precede actual UI qualification.
3. Extend existing SDL controller UI navigation and prove gameplay isolation,
   capture, hotplug and return-to-game behavior with owned virtual fixtures.
4. Add strict UTF-8 catalogs, stable keys, English fallback, placeholder/plural
   validation, runtime switching and persistent language. Spanish starts as an
   explicitly provisional draft. The user has indefinitely deferred human linguistic
   review and removed it as a requirement; technical localization checks remain.
   No full-workspace or professional-translation claim.
5. Implement cancellable/reopenable onboarding and reuse the existing game
   library, launch preflight, projects and hardware/output diagnostics.
6. Add bounded local allowlisted diagnostics, app-owned abnormal-exit markers,
   preview/consent and no-replace export. No arbitrary binary/log collection,
   telemetry, native dumps or PS1 crash investigation.
7. Qualify the existing portable packaging boundary with new UI resources,
   no-private-data gates, fresh-directory launch and disposable-copy migrations.
8. Execute explicitly required recording/display/controller qualification and
   record hardware availability and physical-testing limits separately.
9. Run one complete rebuilt Release and genuine Debug gate at completion using
   the regression wrapper, Vulkan validation and emulator scope verification.
   Debug builds use the user's ordinary working developer environment when
   needed; no compiler flag/security changes or Codex C1902 investigation.
10. Update user/developer/accessibility/localization/privacy/release documents
    and individual machine-readable acceptance evidence. Readiness follows actual
    implementation, privacy, data safety and executed tests, not a test-count badge.

Primary acceptance is an actual keyboard/gamepad welcome-settings-library-
preflight-launch-menu-return flow. Standalone unit/model tests do not establish
that UI acceptance. A screen-reader bridge requires real native semantic and
assistive-technology evidence; Dear ImGui navigation alone does not qualify it.

All emulator execution, memory, hardware, timing and original game data remain
upstream-owned. ares v148 and SameBoy 1.0.5 stay pinned. N64 and retail/disc PS1
production states stay disabled; PS1 disc restrictions and the interrupted M27.5
investigation remain unchanged. Original output, private media/saves/cards,
projects, previous evidence and README attribution remain protected. Storage
planning does not authorize cleanup during this milestone.
