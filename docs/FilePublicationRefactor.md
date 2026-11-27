# Safe file publication refactor

November 25, 2026. This is application/profile/project storage work (scope A),
with no emulator execution, dependency, state or compatibility changes. All
earlier source and test evidence was checkpointed privately before regression.

## Implementation

`include/ModernRetro3dRenderer/FilePublication.hpp` exposes
`mrr::files::publishNewFile(source, destination)` and `PublicationError`.
`src/io/FilePublication.cpp` belongs to the small `mrr_file_publication` target,
below `mrr_core` and `mrr_projects`. It has no emulator, renderer or project
dependency. Both libraries use it; core does not depend on projects.

The helper consumes an already written, closed, owned, validated regular staging
file. It rejects empty/traversing paths, linked/reparse-point parents, missing
parents, non-regular sources, multiply linked sources and existing destination
entries. A dangling destination symlink is rejected too. The final OS operation
arbitrates concurrent destination creation, rather than trusting the initial
existence check. Native failure codes/categories are retained. Callers still own
content/schema/hash validation, confinement, provenance, private staging and
cleanup; these checks were not replaced by the helper.

The five migrations are `ProfileManager.cpp`, `AudioProfile.cpp`,
`CinematicProfile.cpp`, `EnvironmentProfile.cpp` and `ConsoleArt.cpp`. Each closes
and checks its output before publication. Successful publication consumes the
staged file; existing directory/error cleanup remains. Art cleanup now uses
nonthrowing error-code overloads to preserve the original failure. The
`ProjectIo.cpp` wrapper retains its path/alias checks and POSIX file/directory
flush. Vault materialization remains independently verified copying. The
intentional hardlink-negative tests in Analysis, RemasterProject and SaveStorage
are unchanged, as is README attribution.

## Platform contract

Windows uses `MoveFileExW(source, destination, MOVEFILE_WRITE_THROUGH)`, preserving
the existing project publication operation. Neither `MOVEFILE_REPLACE_EXISTING`
nor `MOVEFILE_COPY_ALLOWED` is set. Existing destinations therefore fail, and
cross-volume publication cannot silently become a copy/delete operation. A
source attribute handle, held with read/delete sharing and no write sharing,
checks regular-file identity/link count and excludes concurrent open writers
during commit. The caller's writing handle has already been closed. No bytes
are copied into the visible destination. See the documented
[MoveFileExW flags and errors](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw).

Linux uses `renameat2(..., RENAME_NOREPLACE)` through the system call when the
build headers expose it. Only ENOSYS/EOPNOTSUPP use the existing safe link/unlink
alternative; permission, destination conflict, cross-device and other errors
are returned without retry. Other POSIX platforms retain link/unlink. No generic
replacing rename is used. See the
[Linux renameat2 contract](https://man7.org/linux/man-pages/man2/rename.2.html).

The fallback's link is the atomic no-replace commit. Interruption before unlink
can leave two names for the same complete file; a failed unlink explicitly
reports `PublicationError::published() == true`. The committed final is never
removed as rollback. Callers may clean their own staging name. This is not an
asset deduplication feature.

These guarantees concern complete-file namespace visibility and no replacement,
under the supported local filesystem's move/link semantics. Callers must exclude
hostile simultaneous mutation of their staging files/ancestor directories;
path inspection does not claim to defeat such attacks. A process killed before
commit can leave a private staging file for explicit cleanup. It is never
promoted automatically. There is no broad permission retry, direct-to-final
copy, permission change or security-policy workaround. No physical power-loss
durability is claimed; WRITE_THROUGH alone is not evidence of that guarantee.

## Verification

Verification results and the retained limitations are recorded in the companion
acceptance file `compatibility/file-publication-acceptance.json`. Private logs,
JUnit output, source/evidence checkpoints and exact run results are under
`test-results/file-publication/`; none are public media fixtures.

The new test sources are `tests/FilePublication.cpp`,
`tests/FilePublicationChild.cpp` and `tests/FilePublicationProcesses.py`.
They exercise original owned bytes only. Process kills occur at signalled,
supported boundaries immediately before publication and after successful return,
without production hooks, mid-system-call injection or power-loss simulation.

### Publication and inherited-failure evidence

The first Release publication run passes both new CTest targets: eight doctest
cases / 310 assertions (one host-unavailable symlink subcase group explicitly
warned), plus three process-harness cases. Thirty-two thread races and eight
independent process races each yield one complete winner and one rejected writer.
Twelve reader observations of 4 MiB payloads match all bytes. First publication,
existing-destination preservation, source consumption, caller-owned cleanup,
invalid source/destination and hardlink-alias cases pass. An intentionally held
owned file forces a move failure: native system error **32** (sharing violation),
no final entry, complete source retained. A cross-volume move returns system
error **17**, committed=false, complete source retained, final absent.

Eight real process kills (four before, four after commit) yield respectively a
complete retained stage with no final, or a complete final with no source. These
are process-interruption results, not operating-system-crash or power-loss tests.

New symlink source/dangling destination/parent-alias subcases could not execute:
Windows fixture creation returns **1314**, required privilege not held. Checks
remain implemented; no privileges, permissions or security controls changed.
Hardlink-negative fixtures execute successfully. POSIX execution is unavailable
on this host (WSL is not installed); Linux rename and POSIX fallback paths are
implemented but unverified here.

All twelve formerly failing workflows pass without modifying their expectations:

| Test | Release result | Seconds |
| --- | --- | ---: |
| `vulkan_savestate_gameboy` | PASS | 2.788 |
| `vulkan_savestate_ui` | PASS | 2.476 |
| `vulkan_savestate_audio` | PASS | 2.314 |
| `vulkan_savestate_cinematic` | PASS | 2.319 |
| `vulkan_savestate_ps1` | PASS | 4.914 |
| `vulkan_audio` | PASS | 3.255 |
| `vulkan_cinematic` | PASS | 13.976 |
| `vulkan_cinematic_n64` | PASS | 43.683 |
| `compatibility_vulkan_acceptance` | PASS | 74.038 |
| `vulkan_art` | PASS | 2.199 |
| `vulkan_character_n64` | PASS | 20.075 |
| `vulkan_character_ps1` | PASS | 17.596 |

The targeted run totals 189.68 seconds. The ordinary Debug build fails with
C1902 in both `FilePublication.cpp` and existing `Scene.cpp`, using the unchanged
`/Zi /FS` toolchain configuration. Debug tests are not credited from stale
binaries. No compiler or security workaround was attempted.

### Complete regression and scope results

The complete Release suite passes **153/153**, zero failures and skips,
**961.37 seconds**. This includes all twelve prior failures,
profile/art authoring, project/package/history/crash/privacy workflows, persistent
cartridge/card saves, controller/disc routing, existing native/extraction tests,
and all eleven M28 cache/startup/CRT/photo/recording/HDR targets. Project performance
passes in **136.33 seconds** against the unchanged 180-second limit. Tests and
expected outputs were not relaxed. Available validation remains enabled by the
existing M28 probes; smoke tests that disable validation are not relabelled
validated.

The full CTest run uses `-j1`. Its early prefix briefly overlaps the last targeted
PS1 process; the targeted run finishes before project/performance and subsequent
full-suite tests. This timing detail is retained in the private source manifest.
No general performance or exhaustive scheduling-stability claim is made.

The explicit pinned-source gate passes: 87 reviewed integration files, 24 ares
overlays, 3,633 unchanged upstream ares files, 637 unchanged SameBoy files, and
existing native media derivation checks. Production N64/retail PS1 save-state and
PS1 disc restrictions remain unchanged. M27.5 is not resumed. All 1,244 recorded
source paths are frozen during regression; documentation/acceptance updates
follow. The pre-change checkpoint contains 1,239 source paths and separately
preserves 5,328 historical evidence files. No media or evidence is uploaded.

Windows Release implementation is verified for the named owned cases. Overall
qualification remains **PARTIAL**: Debug compilation is blocked by C1902,
POSIX execution and new symlink subcases are unavailable. Linux conservatively
propagates EINVAL without a fallback; such a filesystem may remain unsupported
even if link/unlink would work. Retain these limits rather than claim full
regression stability or physical power-loss durability.

The complete Release JUnit output contains no VUID, synchronization-hazard or Vulkan-validation-error diagnostics. Tests that disable validation are not relabelled validated. Release packaging/notices pass after report updates (2/2).

## Changed files

- `compatibility/renderer-m28-acceptance.json`
- `docs/Milestone28ImplementationReport.md`
- `src/application/ConsoleArt.cpp`
- `src/audio/AudioProfile.cpp`
- `src/cinematic/CinematicProfile.cpp`
- `src/environment/EnvironmentProfile.cpp`
- `src/project/ProjectIo.cpp`
- `CMakeLists.txt`
- `DEVELOPMENT_STATUS.md`
- `src/profiles/ProfileManager.cpp`
- `include/ModernRetro3dRenderer/FilePublication.hpp`
- `src/io/FilePublication.cpp`
- `tests/FilePublication.cpp`
- `tests/FilePublicationChild.cpp`
- `tests/FilePublicationProcesses.py`
- `docs/FilePublicationRefactor.md`
- `compatibility/file-publication-acceptance.json`
