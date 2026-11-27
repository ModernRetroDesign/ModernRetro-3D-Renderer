# Milestone 26 implementation plan

November 23, 2026. See the [implementation and qualification report](Milestone26CompletionReport.md).
Overall acceptance remains `PARTIAL`, including the mandatory disc visual
continuation requirement. The sequence below records the original work plan.

The supplied Milestone 26 specification supersedes the earlier proposed allocation
of offline capture to this milestone. This work covers persistent game progress,
PS1 cards and disc sets, controller profiles/ports, and launch preflight. Offline
capture remains future work.

## Preserved baseline

Before implementation, the 1,067-file source checkpoint was retained privately in
`out/m26-baseline-source.zip`, SHA-256
`7c40ea3a4d087b3b60bb092e5a341c985b2f12efdccf7bbc6a78895032b19ab5`.
The per-file inventory is `test-results/milestone26/baseline-source.private.json`.
It matches the final M25 checkpoint. Release baseline build passed; the complete
baseline regression suite ran 109/110 successfully; the live-source scope check
detected edits begun during the run. The untouched checkpoint independently
passes the full scope/source/overlay check. Interrupted attempts remain evidence,
and are not counted as successful runs.

## Execution order

1. Review the post-M24 audits, M25 source/evidence, existing persistence, input,
   media and launcher boundaries. Preserve all existing private data/evidence.
2. Extend the existing private save store and common backend capability contract;
   retain existing SNES/N64 paths. Add SameBoy normal battery-file lifecycle and
   an original game-generated, cross-process progress fixture.
3. Integrate supported ares cartridge media through pinned public interfaces;
   qualify each claimed device separately, including existing SNES/N64 progress.
4. Connect normal pinned PS1 memory cards, with private management, genuine game
   writes and fresh-process acceptance. Inspect normal tray operations before
   implementing disc sets and safe insertion/ejection. Never fake a swap by reset.
5. Persist validated input profiles, configurable analog transforms, host-device
   assignments and independent native ports. Test virtual devices separately from
   physical hardware, which remains unverified unless actually available/tested.
6. Extend the existing library/launcher with unified evidence-aware preflight,
   controller/progress/card/disc controls and the M25 package compatibility checks.
7. Run transaction/failure, fresh-process, native, package/project, extraction,
   reconstruction, scope and available Vulkan regressions. Record measured
   resource/performance limits. Complete the 66-row acceptance/evidence ledger.

## Scope and evidence rules

Changes are A (renderer/interface) or B (integration through upstream interfaces).
No emulator hardware implementation, serializer, dependency revision, commercial
media or license changes are authorized. No new emulator or runtime dependency.
Each necessary integration change receives a separate documented scope review.

N64 and retail/disc PS1 production states remain disabled under M23.7. The narrow
owned PS1 executable exception is unchanged. Normal SRAM/EEPROM/Flash/cards are
distinct from full machine states and remaster project storage. Neither RAM
equality nor inequality alone establishes gameplay restoration correctness.

Raw formats are not assumed to carry a game identity or a game-level checksum.
Structural validity, host transaction integrity, native recognition and original
game progress acceptance must be reported separately. Configuration, UI controls,
buffer export or an API success alone do not establish fresh-process progress.

Unsupported mandatory criteria remain in the report. Limitations attributable to
an adapter are integration limitations; upstream classifications require actual
upstream evidence. No unavailable feature is silently removed to declare success.

## Verified increment 1 checkpoint

Release `progress-release-01.xml` passes 3/3 in 2.55 seconds. It includes the
existing SameBoy tests, five private-storage cases, and eight native subprocesses
for the original MBC1/8-KiB cartridge: DMG/CGB, graphics capture on/off, separate
write/read processes. Three ordinary A-button edges save progress; normal boot
reads progress and reproduces its displayed bits. Each explicit checkpoint
preserves 8,192 bytes of published WRAM, native RGBA, published PCM and frame in
that process. This does not assert hidden-state identity, all-mapper/RTC support,
retail qualification or completed desktop end-to-end acceptance. Native states
are never used by this fixture.
