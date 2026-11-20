# Upstream emulator limitations

`UPSTREAM_EMULATOR_LIMITATION` is a diagnostic category, not automatic proof of an upstream defect. Records must distinguish suspected native limitations from confirmed issues and retain emulator/pin, exact game/revision identity, reproduction, expected/observed behavior, evidence, instrumentation-off results and reconstruction impact.

Never use a record to silently repair native state, weaken comparisons or mark a renderer result verified. When original emulation is known to be unsupported, keep downstream qualification blocked. A failed repeatability experiment alone does not establish that a game is unplayable. Official playability ratings do not establish exact-content replay determinism.

[Crash 2 record](crash2-replay.json) is public-safe metadata only. Original captures, RAM, content, BIOS, private paths and experimental binaries remain local. It records a suspected native-runtime limit; it has not been submitted upstream and is not a verified stock-frontend bug report. [Scope audit](../../docs/Milestone15ScopeAudit.md).
