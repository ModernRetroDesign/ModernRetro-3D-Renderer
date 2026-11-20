# Replay and determinism

Repeating buttons alone does not prove determinism. Replay checks backend/system/ROM/revision/configuration before mutation, requires an explicit reset/cold-load anchor and consecutive frames from one, then compares timeline, video digest, memory identity/digest (exact bytes when available) and optional decoded metadata. Missing comparable outputs cannot establish success.

Interactive replay advances one emulator frame per UI update and supports cancellation. It reports the first divergent sample/reason. Reference-only saved recordings remain verifiable by hashing fresh outputs. Startup observations without outputs are skipped as evidence and counted separately.

The real NES test records 96 frames, saves without RAM bytes, parses the JSON, cold-reloads the same ROM and matches all 96 memory/video outputs. An earlier soft-reset experiment diverged in startup video at sample zero. That result was not hidden; the UI explicitly uses cold load and does not promise soft-reset equivalence.

Portable save-state restoration is unavailable here. Arbitrary unanchored running-state recordings are archival observations, not automatically replayable sessions. Changed content/settings, unsupported initial state and nondeterminism are reported. NES verification is not a determinism guarantee for every core/game combination.

