# Post-Milestone 24 feature completeness audit

Date: November 22, 2026. **Audit only. No features, emulator code, dependencies,
licenses or capability gates are changed.**

The repository is a working emulator-driven rendering and reconstruction
framework with substantial, bounded authoring tools. It is **not yet a complete
end-user remaster-project, installation and recovery product**. Completed
milestones qualify named fixtures, formats, observations and interfaces; they do
not establish universal retail reconstruction or every surrounding product feature.

The [feature inventory](PostMilestone24FeatureInventory.md) provides all seven
requested fields for **98 feature entries**: status, source files, actual
user-facing behavior, verification, limitations, priority and proposed milestone.
The [acceptance review](PostMilestone24AcceptanceAudit.md) and
[machine-readable audit](../compatibility/post-m24-feature-audit.json) cover
**1,136 success/goal/investigation entries and 58 separate critical-test groups**.
Counts reflect audit granularity, not a weighted completion percentage.

## Evidence and method

- All 1,036 files in the completed M24 source manifest matched before this audit.
  The old source checkpoint and acceptance evidence are preserved.
- Existing focused Release checks pass **18/18, 22.58 seconds**: foundation,
  authoring/reconstruction, package/notice/privacy, integrity, recording/analysis,
  compatibility/library, state storage, private cartridge storage, performance,
  character, UI, audio, cinema, environment and art tests. No tests were added.
- Retained M24 Release/Debug **106/106 each**, 46 GPU checks each, final affected
  validation, native fixtures and eight retail runs were reviewed. Those full
  suites, commercial cases and physical hardware tests were **not rerun** here.
- Direct API/source inspection and targeted searches supplement tests. An absent
  feature has no passing feature test; listed source files are inspected seams.
  A rendered button, enum, policy field or template name is not a completed workflow.
- The full original M15 feature specification is unavailable. Its supplied
  recovery instructions and actual accepted-goal audit are reviewed; a broader
  original feature contract is not invented. M23.6/23.7 are completed
  investigations, not repaired save-state functionality.

Status totals: **39 IMPLEMENTED_AND_VERIFIED**, **26 PARTIAL**, **25 MISSING**,
**6 IMPLEMENTED_UNVERIFIED**, **1 UNSUPPORTED_UPSTREAM**, **1 NOT_APPLICABLE**.
Verified always retains the scope stated in the inventory/evidence register.

## Findings in the requested areas

| Area | Current finding | Detail IDs |
|---|---|---|
| Complete remaster packages | **PARTIAL**. Bounded single-visual profile packages work; they do not close over all audio, movies, environment and variants. No installed-pack lifecycle or cross-pack conflict UI. | PACK01–06 |
| Offline scene capture/inspection | **PARTIAL**. Live copied history and observation files work. No self-contained durable scene/resource packet or standalone scene viewer. | CAP01–06 |
| Undo/redo, autosave, recovery | **PARTIAL / MISSING**. F9 manual decoder checkpoints, review restoration and saved revisions exist. No global authoring history, unified project autosave or unsaved-project crash recovery. Legacy multi-file exports are not crash-atomic. | PROJ01–09 |
| Asset inventory and coverage | **PARTIAL**. Registered assets, mode readiness and decision diagnostics work; no complete project/game coverage ledger with an explicit denominator. | INV01–04 |
| Original/remastered comparison | **PARTIAL** overall. Native/replacement split, texture differences and controlled render metrics work; no unified captured-scene comparison/history workflow. | CMP01–04 |
| Controller mapping/multiple controllers | **PARTIAL**. Runtime digital remaps and virtual-pad tests work. Persistent device profiles, multiple native ports and comprehensive analog configuration are missing. Physical-device breadth is unverified. | INPUT01–06 |
| Persistent cartridge saves | **PARTIAL** across systems. SNES/N64 file integration is real; desktop persistence for other existing cartridge backends remains unwired or restricted. | SAVE01–02 |
| PS1 memory cards / disc changes | **MISSING integration**. Neither is established by CUE loading, a digital controller or a library `DiscSet`. Do not classify these as upstream hardware defects. | SAVE03–05 |
| Native save states / rewind | Qualified states work on named configurations. Production N64/retail PS1 remain unavailable; continuous rewind is partial. The existing owned PS1 exception has a timing-qualification caveat. | SAVE06–11 |
| Shader cache/startup | **PARTIAL**. Shared in-process pipeline cache and asset caches work; persistent device-keyed pipeline-cache IO and dedicated cold/warm startup qualification are missing. | CACHE01–05 |
| Compatibility preflight | **PARTIAL**. Library, loader, profile and mode checks exist separately; no unified pre-play/pre-install progress/media/firmware/controller/module checklist. | COMP01–04 |
| Missing assets/integrity | Detection, strict imports and safe fallback work. Complete remaster-pack digests/dependency validation and project orphan/lifecycle tools are partial or missing. | INTEGRITY01–04 |
| Screenshot/video/photo | Diagnostic readback/export exists. Normal screenshot workflow and runtime video recording are missing; pause/camera tools do not constitute a dedicated photo mode. | OUTPUT01–04 |
| CRT/scaling/HDR | Scaling and linear HDR intermediates are verified. CRT effects and HDR10/scRGB monitor output are missing. Optional ray effects are also absent. | DISPLAY01–05 |
| Accessibility/localization | **PARTIAL**. Scale, contrast, bars, font fallback and reduced renderer effects work. Product localization, complex shaping, screen-reader/focus/gamepad authoring and broad physical acceptance are missing/unverified. | ACCESS01–08, INPUT06 |
| Crash diagnostics/privacy | Scoped compatibility redaction works. Raw local logs/performance exports are not a privacy-reviewed crash bundle; integrated crash capture/report/recovery is missing. | DIAG01–03 |
| Release completeness | Clean allowlisted application packaging is tested, but `mrr_art_batch.exe` is absent from its executable allowlist. No fresh M24 extracted-package acceptance is recorded. No package is built or fixed during this audit. | DIST01–04 |

## Prioritized gaps

P0 protects project/progress preservation and truthful capability decisions. P1
completes core creator/player workflows. P2 improves qualification, usability and
performance. P3 covers optional rendering expansion.

| Priority | Gap | Proposed assignment |
|---|---|---|
| P0 | Unified project ownership/save contract, autosave/recovery and crash-safe publication | 25 |
| P0 | Complete remaster dependency manifest and reversible pack install/upgrade/conflict lifecycle | 25 |
| P0 | Unified preflight, initially project/package validation, then full playability/media/progress checks | 25–26 |
| P0 | Persistent progress for existing backends, particularly PS1 cards and currently unwired cartridge files | 26 |
| P0 ongoing | Preserve state gates, exact identities, source authority, private data and old evidence | Every milestone |
| P1 | Persistent bindings, analog/per-port input and supported disc-changing integration | 26 |
| P1 | Durable scene captures, offline inspection, coverage tracking, unified comparison and screenshots | 27 |
| P1 | Persistent renderer pipeline cache, cold/warm startup profiling and catalog responsiveness | 28 |
| P1 | Accessible authoring/navigation, evidence-based language/font support and private diagnostic bundles | 29, with local diagnostics foundations in 25 |
| P1 | Correct release tool selection and reconcile current documentation | 25, then later actual package qualification |
| P2 | CRT, optional HDR output, photo/video workflows, physical device/display and sustained-session qualification | 28–29 |
| P3 | Ray tracing, volumetric effects and other optional rendering techniques | 28 optional; defer beyond 29 if they threaten core workflow scope |

## Recommended Milestone 25 — Project safety and complete packages

Establish a unified remaster project manifest over the existing registries and
formats. Preserve original assets, exact native/game identities and imported
quality as an external claim. Add project dirty/save semantics, shared reversible
authoring commands, private autosave/recovery and crash-safe publication. Extend
package dependency closure across supported visual variants, assets, audio,
cinematics, environment and art settings, with explicit format/size/rights limits.
Provide a reversible installed-pack registry and clear conflict/override review.
Add project/package preflight and review the missing art CLI allowlist entry.

Acceptance should use one original owned project with all supported component
types: save/reopen, undo/redo, autosave/recover, export/import, install/upgrade/
disable/uninstall and conflicting-pack resolution. Inject failures and terminate
at publication boundaries; prior project files, saves and installed packs must
survive. Validate complete dependency and rights manifests; corrupted/missing
payloads must fail before activation. This is a proposal, not authorization to
start packaging or implement changes during the audit.

## Recommended Milestone 26 — Progress, input and compatibility integration

Complete private cartridge-file integration for the existing backends, PS1 card
management and supported normal disc-tray swapping. Add persistent bindings,
explicit per-controller port routing and tested analog settings. Combine these
capabilities with firmware/media/board/profile checks in one preflight view.
Classify loader/accessory/peripheral gaps as integration restrictions.

Use existing pinned public upstream interfaces only. Every necessary adapter
change must follow the existing narrow scope-review policy; hardware emulation,
serializers, core versions, games and RNG/initial state remain untouched.
Acceptance needs separate-process game-generated save reloads, normal configured
peripherals, controller reconnect/port tests and disc identity checks where the
interfaces permit. Keep all saves/cards private. Recheck the narrow owned PS1
state exception separately; **do not enable N64/retail PS1 states or promise a
core repair** as part of this milestone.

## Recommended Milestone 27 — Offline inspection, coverage and comparison

Serialize immutable presentation resources/context into a bounded private scene
capture, independently of emulator save states. Provide offline open/inspection,
camera/material/source-identity views, captured-scene A/B/split/difference and
normal screenshot controls. Extend the existing registry/readiness tools into
project usage/coverage, with explicit authored scene/asset denominators and
unknown/unobserved categories. Review orphan candidates without automatic deletion.

Acceptance should close the game and reopen an owned captured scene without a
ROM/BIOS or native execution, retaining resource hashes, camera/clocks, dimensions
and comparison conditions. Corrupt/missing capture dependencies must fail safely.
Commercial captures stay private and opt-in. A scene archive is presentation data,
not an emulator serializer, hidden-world recovery or verified retail replay.

## Recommended Milestone 28 — Startup, display and capture presentation

Measure cold/warm startup, profile preparation, catalog parsing and renderer
pipeline creation separately. Add bounded driver/device/shader-keyed persistence
for the **project renderer's** pipeline cache, with invalidation and corrupt-cache
fallback. Native ParaLLEl-RDP compile warnings are a separate upstream-renderer
measurement; do not modify its execution or serialization to improve these numbers.

Add optional CRT display treatment, presentation-only photo controls and bounded
local video capture if authorized. Any encoder/configuration needs its own license
review while preserving the existing optional decoder's shared-LGPL/source gate.
Treat HDR monitor output as a separate capability from float scene targets.
Acceptance requires actual supported color spaces/displays and measured color/
luminance behavior; unavailable HDR hardware stays unverified. Preserve neutral
bypass, readable UI, native timing/audio and previous visual regressions.

## Recommended Milestone 29 — Accessibility, localization and qualification

Complete focus/navigation/semantic accessibility and controller-only authoring;
persist relevant presentation preferences. Introduce product string resources,
explicit language/fallback selection and declared font/script coverage. Validate
existing reduced-flash/contrast controls with their actual renderer-only scope;
do not advertise `reducedShake` as removing native camera motion.

Add structured local diagnostics and an explicit privacy-reviewed crash/report
workflow: bounded data, preview/consent, safe redaction and no automatic upload.
Default bundles must exclude process dumps, ROM/BIOS/RAM, saves/cards, captures and
private paths. If dumps are ever supported, treat them as a separate sensitive
opt-in artifact. Qualify actual available physical controllers, displays, assistive
workflows, supported OS targets and longer sessions. Verify fresh extracted
application/CLI packages and authorized CI executions only when actually run.

## Boundaries retained

- Production N64 and retail/disc PS1 save/load remain disabled. The existing
  limited owned PS1 executable exception is unchanged and is not full hardware
  continuation qualification. M23.7's confirmed PS1 resume issue and qualified/
  unconfirmed causes are retained separately; RAM equality alone proves neither
  correct restoration nor broken gameplay.
- Memory cards, disc swap, other cartridge persistence, missing formats and ports
  are integration gaps. No unsupported product feature is automatically blamed
  on an emulator. No emulator hardware behavior, source patch, serializer repair,
  game patch, dependency upgrade or new core is proposed as audit work.
- Existing working outputs, private source checkpoints, saves and failed evidence
  are preserved. Historical milestone reports remain historical. Only verified
  audit findings are added to DEVELOPMENT_STATUS.md.
- These five milestones are recommendations. **No M25–29 feature work has begun.**
