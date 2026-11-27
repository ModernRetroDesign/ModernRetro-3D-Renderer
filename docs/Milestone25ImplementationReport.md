# Milestone 25 implementation and acceptance

**Complete within the measured owned-workflow scope.** The criterion-level record is
[`remaster-project-m25-acceptance.json`](../compatibility/remaster-project-m25-acceptance.json).
This report must not be read as a general game-compatibility or save-state claim.

## User workflow and formats

The [project guide](RemasterProjects.md) describes New/Open/Save/Save As/Close,
shared authoring history, private autosave/recovery, complete packaging and
installed presentation. Existing individual profile, wizard, reconstruction,
registry and legacy interchange formats are retained.

The coordinating document is schema 1. Immutable, hashed files carry size and
rights metadata; components carry kinds, documents, resource claims and graph
edges. Private authoring snapshots preserve partially edited text without
pretending it is a valid runtime profile. The authoritative saved HEAD and the
autosave index are separately published. Save As copies assets into an
independent project. Reconstruction draft restoration resolves project-local
assets through a private prepared view rather than relying on the original
application profile folder. Asset preparation runs in background jobs.

The separate directory package format is `mrr-complete-remaster`, version 1.
Default bounds are 4,096 files, 512 MiB/file, 2 GiB total and a 4 MiB manifest;
hard bounds are 16,384 files, 2 GiB/file, 8 GiB total and a 16 MiB manifest.
Existing format validators collect actual dependencies, including model buffers,
textures, rigs, atlases, audio, movies, subtitles/dialogue resources, environment
and art profiles. Full notice text, provenance and explicit redistribution
review accompany the portable projection. Private drafts and protected source
formats are excluded. Legacy interchange remains 128 files / 4 MiB each /
16 MiB total.

## Transactions and recovery

Projects use OS writer leases, exclusive new-file creation, immutable revisions
and content-addressed blobs, flushed writes and atomic HEAD publication. A
compare with the expected previous HEAD prevents silent external overwrites.
The default history is 64 edits and eight autosave generations. Shared/manual
saved references and unknown files are preserved during cleanup.

Installed registry changes have explicit prepare, commit, acknowledgement and
cleanup phases. Preparation validates complete target views and dependencies.
For the loaded target, disposable visual, audio, cinematic, environment and art
consumers prepare before settings commit. Failure/cancellation retains the old
registry and live set. After commit, the consumer handoff swaps prepared handles
between render calls; the operation finishes acknowledgement/cleanup rather than
pretending a committed change was rolled back. Resource ownership records and
current/retained references protect shared blobs and unrelated files.

Explicit order resolves supported whole-profile overrides; ties use package ID.
Implicit consumer conflicts are reported even without author-supplied claims.
Different decoder, game and rule semantics are blocked. Missing selected/shared
resources and incompatible dependency/version graphs fail before publication.
No hardware behavior is merged or synthesized.

Process-death coverage is distinct from injected exceptions: 24 subprocess
termination boundaries cover project assets/revisions/HEAD/autosave and registry
staging/commit/activation/cleanup records. Tests assert previous-or-next complete
saved data, retained revisions and recoverable persisted edits. These tests do
not certify storage-device power-loss behavior or hostile concurrent mutation.
Interrupted/failed staging is conservatively retained as private diagnostics.

See the [exact source change inventory](Milestone25Files.md) for added and
modified paths against the preserved baseline.

## Source inventory

| Area | Sources |
|---|---|
| Project API/storage/history/recovery | `include/ModernRetro3dRenderer/RemasterProject.hpp`, `src/project/ProjectIo.*`, `src/project/RemasterProject.cpp` |
| Complete package/closure/preflight | `include/ModernRetro3dRenderer/RemasterPackage.hpp`, `src/project/ProjectValidation.cpp`, `src/project/RemasterPackage.cpp` |
| Registry transactions/owned cleanup | `src/project/PackageTransaction.cpp` |
| Working authoring/package UI | `src/application/ProjectWorkspace.*`, `src/application/ProjectDraftAdapters.cpp` |
| Prepared visual/media consumers | `src/application/ProjectPresentation.hpp`, `src/application/ConsoleSession.cpp`, existing console media classes |
| Prepared visual handoff | `include/ModernRetro3dRenderer/ProfileRuntime.hpp`, `src/profiles/ProfileRuntime.cpp`, `ProfileManager::swap` |
| Bounded staging texture capacity | `src/rendering/VulkanSprites.cpp` |
| Storage/failure/closure tests | `tests/RemasterProject.cpp`, `tests/RemasterFixture.hpp`, `tests/ProjectCrash.py`, `tests/ProjectCrashChild.cpp` |
| Actual owned GPU/native/controller workflow | `src/application/ProjectAcceptance.*` |
| Performance workload | `tests/ProjectPerformance.cpp` |
| Release tool/guide selection | `tools/release_package.py`, `cmake/Release.cmake`, `cmake/ReleaseFiles.txt`, `cmake/CopyPublicRuntime.cmake`, `tests/ReleasePackaging.py` |
| Full unchanged project MIT notice embedding | `cmake/ProjectLicense.hpp.in`, `CMakeLists.txt` |

The final private source checkpoint records the exact added/modified file list
against the preserved 1,040-file M25 baseline. No existing user changes are
reverted. Dependencies, native cores, license texts and state gates are unchanged.

## Evidence and measured limits

The unchanged Release baseline passed 106/106. Executed results,
superseded failures, final suite results, isolated performance and archive
identity are recorded in [Milestone25Verification.md](Milestone25Verification.md).
The final workflow uses 26 actual controller operations and 42 frozen native comparisons, including a real idle-timer checkpoint and startup recovery. It uses original owned material, not additional commercial
games. The complete package has nine components and 53 validated files; UI
operations use the same controller methods as the buttons. Rendered controls
are inspected separately from automated controller actions.

Frozen native observations cover the original NES UI fixture
`d7c2c2813c3a4f6f3dc60bfee017e9687d3df8d0e567736c419d13571ad7c24b`
through pinned ares v148 commit
`0aafd85789215e84e1e43415c07d4c88461b7899`: 80 ordinary neutral-input frames,
then no native execution inside authoring/package operations. Comparisons include
full observed physical `cpu-ram`, native RGBA/publication frame/dimensions,
published PCM/rate/channels and source frame. There are zero native state
operations. Hidden device state, save-state continuation and general retail
correctness are not inferred from these observations.

The fixture's audio/cinematic bindings remain unverified for UI-game semantics.
Manual asset previews, actual PCM mixing and resource installation are tested;
native music/dialogue/FMVs are not newly qualified. Unsupported selective media
replacement continues to fall back to Original. Prepared and live renderer
resources have bounded capacity; unusually large candidates can still fail
without replacing the previous set.

The 200-component workload is synthetic metadata/reference IO with 208 files and
eight shared original 2 MiB documents. It measures import/save/recovery/export/
registry time, peak process memory, autosave growth and cached conflict queries.
It is not a retail, GPU, audio-streaming or movie-throughput benchmark.

## Remaining product work

M26 should build on the audit's offline scene capture/inspection and asset
inventory/coverage gaps, including broader original-vs-remastered comparisons.
M27 should address persistent controller mapping/multiple devices and remaining
save/card/disc integration limitations within upstream interfaces. M28 should
focus on shader/startup performance, capture/photo/display workflows and measured
compatibility preflight. M29 should cover accessibility/localization and broader
privacy-safe crash/release diagnostics. These are recommendations, not claims
that those features were implemented or verified in M25.

N64 and retail/disc PS1 production save/load remain disabled under M23.7.
Milestone 25 does not modify emulator code, dependencies, timing or game files.
