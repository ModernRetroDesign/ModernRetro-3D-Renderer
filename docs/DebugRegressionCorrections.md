> Final November 25 evidence: all four original failures pass in current complete Release **154/154**, zero skips, **753.56 s**, and freshly user-built Debug **154/154**, zero skips, **1508.18 s**. All eleven M28 and available GPU checks pass. Mandatory Windows Debug qualification is verified; physical HDR/fallback remains partial, and the preserved historical project-performance timeout trigger is unconfirmed. The [current report](Milestone28ImplementationReport.md) distinguishes the later fixture, recording-start and equivalent-validation corrections. Earlier pending handoffs and failures below are historical checkpoints.

> Current recording follow-up: a controlled Debug reproduction confirms the owned fixture's source markers were already 53.2365 ms apart. The fixture now emits one audiovisual source event; the unchanged 50-ms oracle and an added source-audio fidelity check pass targeted Release 3/3 and rebuilt interactive Debug 4/4. Complete new Release passes **154/154**, zero skips, **746.22 seconds**; full current Debug is running. No production recorder or emulator change. See [the evidence](Milestone28RecordingTimingInvestigation.md). All earlier checkpoints below remain historical.

> November 25 current evidence: the real interactive Debug build succeeded without C1902; the original four affected tests pass 4/4. The complete Debug suite is **153/154**, zero skips, with only `renderer_m28_recording_hdr` failing the unchanged 50-ms A/V bound. Debug qualification remains incomplete. The cause is unconfirmed; see [the timing investigation](Milestone28RecordingTimingInvestigation.md). Records below preserve earlier checkpoints and pending handoffs as history.

# Interactive Debug regression corrections

November 25, 2026. The original interactive Debug build succeeded with the
ordinary compiler configuration. Its preserved run passed 143/147 registered
tests, with four failures and zero registered skips. Six schema tests were
absent because its selected Python 3.14 interpreter lacked `jsonschema`.
That result is historical evidence, not a test of the corrected candidate.

These changes are renderer/authoring/storage work (scope A). Emulator source,
versions, execution, production state/disc restrictions and README attribution
remain unchanged. M27.5 is not resumed. There is no further Codex environment
investigation, compiler-flag substitution or security-setting change.

## Root causes and corrections

**`file_publication`: confirmed test-observation defect.** The diagnostic-only
Release build reproduced a failed reader open with native error **32**, sharing
violation. The original `std::ifstream` helper returned empty data when opening
failed, conflating that failure with partially published contents. Original
Debug boolean failures do not individually establish their error codes.

A Windows rename can expose the final name while its internal DELETE handle
is still open. The test observer now uses read-only `CreateFileW` with
READ/WRITE/DELETE sharing, checks every open/read error, and compares every
successfully read byte. There is no retry, sleep or accepted short/mismatched
read. A deterministic owned fixture holds a DELETE-access handle: an incompatible
reader must receive error 32 and the actual observer must read the full payload.
The publication implementation, no-replace flags and concurrent-writer assertions
are unchanged. See [Microsoft's rename explanation](https://devblogs.microsoft.com/oldnewthing/20211022-00/?p=105822).

**`renderer_m28_photo`: confirmed fixture budget defect.** The original output
was a finalized, indexed 145,465,666-byte AVI with 58 complete 1100 × 760 frames,
no audio, and the correct recorded SHA-256. It exceeded the test's 134,217,728-byte
limit. Render-iteration counts do not bound the recorder's existing host clock.

The viewer exposes the existing recording duration option as
`--recording-seconds 1..120` (default remains 120). The fixture explicitly selects
one second. It retains all 65 photo iterations, camera/viewpoint operations,
1600 × 1200 image checks, immutable-capture checks, strict AVI decoder, no-audio
assertion and 128 MiB bound. New assertions verify the requested limit actually
appears in metadata and decoded frame count is at most 30. Native timing,
recording clocks, media codecs and audio/video execution are unchanged.

**`release_notices`: confirmed dependency-path wiring defect.** Both CTest and
the release target assumed sources were in their binary directory's `_deps`.
Supported FetchContent source overrides placed them elsewhere; the real license
was present. CMake now passes the five effective source locations to the checker.
The legacy `--dependencies` root remains supported, but cannot ambiguously mix
with explicit sources. Complete pinned notice texts must still match the existing
notice file exactly; missing files and incomplete locations remain errors.
The new `release_notice_sources` test checks actual pinned texts, CLI behavior,
missing-license rejection and preservation of the checked file. Neither notices
nor licenses nor dependency revisions were changed. See
[FetchContent source overrides](https://cmake.org/cmake/help/latest/module/FetchContent.html).

**`vulkan_reconstruction_reuse`: confirmed nested-path defect.** Draft creation
wrote the supplementary template before the nested export copied it. The original
source/destination paths measured 235/265 characters. Release reproduced the
failure in the longer working directory. Subsequent absence of staging files
was cleanup, not evidence that the source asset had never existed.

Staged copy/directory operations now reuse local storage's existing native path
encoding through an internal helper. A deep owned-template regression exposed
two additional parts of the same problem: rule-pack reads and nested cleanup.
Rule-pack reads now use bounded local JSON I/O; asset confinement follows native
canonical paths before access. Cleanup retains its filename/parent guard against
the original canonical root, uses native paths and requires exclusive staging
directory creation. The regression verifies exact asset bytes, reload, no leftover
stage, and invalid-data rollback preserving the prior published asset. It does
not shorten paths, discard assets or weaken validation. No Windows registry or
long-path policy is changed. This qualifies the tested nested template workflow,
not every possible deep asset format. See
[Windows path semantics](https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation).

## Verification and Debug handoff

All original results and failed diagnostic/intermediate runs remain private under
`test-results/debug-regression-corrections-20261125-01/`. The first two targeted
runs failed the newly added deep-path coverage (reader, then cleanup); both are
retained. The final targeted run passes 10/10. The publication CPU suite passes
20 consecutive runs (nine cases / 316 assertions per run). Corrected Release
reconstruction also passes from the original longer Debug working directory.
The existing Python 3.14 notice check passes with explicit source overrides.
The full pinned-source gate passes for ares, SameBoy and reviewed integration.

The corrected Debug candidate has **not** been compiled or tested in this session.
From the repository root in the working x64 Native Tools Command Prompt, run:

```bat
call test-results\debug-regression-corrections-20261125-01\run-interactive-debug.cmd
```

This reviewable script preserves previous logs/results, reconfigures the existing
build with the already-installed qualified Python 3.11 (no package installation),
performs an ordinary incremental Debug build, runs the four affected tests, and
only after they pass runs the complete Debug suite. Separate logs/JUnit files
are written to a new `interactive-run-01` directory; an existing directory is
rejected. Expected registration is **154 tests**, including the restored six
schema checks and new notice-source regression. Compiler flags, pinned native
SDKs and existing FetchContent overrides remain intact. Existing M28 probes
exercise their available Vulkan validation. No stale Debug binary is credited.

**Milestone 28 Debug qualification remains incomplete until that actual build
and regression evidence is available.** Physical HDR and other previously
unverified device limitations are also not promoted by these corrections.

## Final available regression results

Final targeted Release: **10/10**, zero failures/skips, **24.27 seconds**.
Complete corrected Release: **154/154**, zero failures/skips,
**718.66 seconds**, including all eleven M28 targets and restored
schema coverage. Project performance passes at 99.12 seconds against its unchanged
180-second limit. JUnit contains no VUID, synchronization-hazard or Vulkan
validation-error diagnostics; smoke tests with validation disabled are not
relabeled validated. This single full run is not a Debug stability claim.

The original long-directory reconstruction case passes with explicit, fixed
profile inputs. The corrected photo fixture records 30 frames / 75,240,994 bytes
with audio disabled. All old and new licence checks pass, including the existing
Python 3.14 interpreter with explicit source overrides. The pinned-source gate
verifies 87 integration files, 24 overlays, 3,633 unchanged ares files and 637
unchanged SameBoy files. No corrected Debug binary or full Debug test result is
credited. Remaining mandatory action: execute the prepared incremental Debug
script and inspect its actual results. Qualification remains **PARTIAL**.

## Changed files

- `CMakeLists.txt`
- `DEVELOPMENT_STATUS.md`
- `cmake/Dependencies.cmake`
- `cmake/Release.cmake`
- `compatibility/debug-regression-corrections-acceptance.json`
- `compatibility/renderer-m28-acceptance.json`
- `docs/DebugRegressionCorrections.md`
- `docs/Milestone28ImplementationReport.md`
- `docs/RendererPresentation.md`
- `src/analysis/AnalysisStorage.cpp`
- `src/analysis/LocalPath.hpp`
- `src/analysis/ProfileAuthoring.cpp`
- `src/capture/OfflineViewer.cpp`
- `src/profiles/ProfileManager.cpp`
- `tests/FilePublication.cpp`
- `tests/ProfileWorkbench.cpp`
- `tests/ReleaseNoticeSources.py`
- `tests/RendererM28.py`
- `tools/release_package.py`
