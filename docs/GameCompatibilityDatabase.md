# Game compatibility database

The version-1 public catalog is compatibility/database.json. Game records include system/title, region/revision, exact content SHA-256 when supplied, backend identity, format/firmware, game/visual profiles, license, proposed techniques and test rationale. System capabilities are separate and do not grant game compatibility.

Each game has six independent stage records: not-tested, unsupported, partial, experimental, verified-for-scenarios, regression-detected or blocked. Verified/regression status requires named scenarios and evidence. A planning entry without a hash cannot claim executed compatibility. Lookup uses system/hash/backend and exact version/commit/binary identity for ingesting results. Different emulator binaries keep separate evidence; an untested placeholder can acquire its first actual binary identity. A blocked new binary never inherits an older binary's verified scope.

The source catalog starts with no fabricated executed results. The CLI writes updated evidence to its output directory's database.json. F11 updates its in-memory matrix and persists it on report export. A blocked attempt appends a limitation without erasing earlier verified scope.

A passing movement scenario does not verify every level, region, revision or render mode. Incomplete/cancelled runs downgrade newly observed verification to partial evidence. Preserve supporting reports and retain limitations when carrying results between releases. See [catalog](GameTestCatalog.md).

