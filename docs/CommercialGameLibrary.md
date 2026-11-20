# Local commercial game library

Milestone 14 extends the existing compatibility runner and F11 workspace. Source game files remain read-only. Local catalogs, scenarios, process logs, diagnostics and reports belong under the ignored `test-results/` tree; generated captures are never public CI fixtures.

## Discovery and identity

Run the app-free runner with `--library PATH --scan-only --profiles profiles --output test-results/milestone14`. Recursive discovery skips firmware directories and linked/reparse entries. The current bounded catalog supports up to 12,000 discovered files, streaming SHA-256 with a per-file size limit, and a 16 MiB JSON limit with an explicit two-million-node allowance. Ordinary analysis JSON retains its smaller node allowance.

Headers, checksums and content signatures establish likely systems. Filename titles and revision groups remain labels, separate from internal header metadata and exact content hashes. Unknown or ambiguous formats are retained as unsupported records. 32X is distinguished from the shared Sega header and is not a supported Genesis result. Unsupported GBA/N64/PS1 boot paths are never inferred successful from a filename.

CUE sets validate every quoted BINARY member, supported 2352-byte sectors, file availability, member confinement and size/count limits. Disc identity combines the CUE digest with ordered track sizes and SHA-256 hashes. A changed track changes identity. Sony license metadata identifies likely PS1 region; the current retail bridge selects NTSC-U only. Tracks remain inventory records but are grouped under their disc in the UI. M3U descriptors are cataloged; multi-disc switching is not implemented. CHD and archives are recognized but are not executed/extracted. No decompression or extraction occurs inside the repository.

A private catalog retains source paths. The sanitized projection omits the root, source paths and member paths. Missing content retains its previous metadata marked unavailable. Catalog identification does not establish emulator, gameplay, semantic or replacement compatibility.

## Bounded local batches

Use `mrr_compatibility_runner --catalog test-results/milestone14/catalog.private.json --run --systems nes-ntsc,snes,genesis,gba,n64,ps1 --max-games-per-system 5 --timeout 90 --profiles profiles --output test-results/milestone14/campaign`. Select exact revisions with comma-separated `--hashes`. Limits are one to ten games per system and at most 90 per batch. `--warmup` and `--repeat` declare the actual cold-load scenario; representative gameplay access must be reviewed for each game.

Each game uses the M13 manifest/Runner in an isolated child process. A Windows job owns its lifetime; timeout/cancellation terminates that game's job and preserves completed evidence. Failures do not abort unrelated games. The batch summary distinguishes process outcome from scoped report stages. A run can pass its declared original-emulation checks while semantic reconstruction remains unavailable.

`--resume` reuses completed results only when scenario, source content, runner/native binaries, relevant profile catalog and supplied firmware identities match. Missing/changed files, unfinished attempts and missing reports require new execution. It does not turn a prior failure into a pass.

Retail GBA requires the supplied `GBA_bios.rom`; NTSC-U PS1 requires the supplied `PSX_3.0(A).bin` under `--firmware-root`. The bridge verifies expected file sizes and records firmware SHA-256 in configuration identity. Firmware is read locally, never obtained, copied into project assets or packaged. Existing original homebrew boot paths remain available. Retail N64 and unsupported SNES boards/firmware paths remain explicit limitations.

## Workspace and authoring

F11 adds a Game Library tab with directory settings, hash tooltips, profile/availability/duplicate/status metadata, title/system filtering, bounded selection, cancellation, resume and timeout controls. Opening a selected game in F9/F10 loads the existing console session and authoring tools; opening its scenario uses the shared F11 runner. Original framebuffer, object/geometry/camera/animation inspectors, profile-copy editing, comparisons and performance panels reuse the existing workspaces.

Catalog results reflect batches in that output directory. Separate experiments keep their own databases. A fresh scan refreshes discovery metadata; the local results database retains prior evidence, and a matching `--resume` batch reattaches its outcomes. Large checked Debug catalogs take noticeably longer to parse/reload; cancellation is observed between bounded metadata operations and while waiting on owned emulator processes.

Keep the output root short on Windows. Atomic metadata files support extended paths, but an extremely deep report staging-directory root can still exceed the platform directory-creation limit and fail export explicitly. The tested `test-results/milestone14` layout works; a failed export is never counted as a completed pass.

The Mapping Suggestions tab generates candidate explanations with evidence, heuristic ranking, affected exact revision/scenario, regression risk and verification procedure. Candidates do not change profiles. Accepted corrections use the existing reviewed profile-copy workflow and require rerunning the same scenario and related regressions. Missing semantic references remain unavailable.

## Controlled diagnostics

For one authored exact-content manifest, `--analyze-input --confirm-local-data` uses the M13 Runner and M11 recordings/search. It compares native versus capture-enabled input/frame timelines, selected RAM and framebuffer digests, then adds a neutral-direction control with the same menu/primary inputs. A matching initial prefix is required before attributing later differences to the directional experiment. The paired control rejects changed values that also change identically without directional input. Survivors remain inferred candidates; timers, camera and incidental state can still correlate.

The tool writes local candidate metadata, an inactive/incomplete draft and bounded F10 visual-group candidates. It never invents player/enemy labels, independent precision/recall, world coordinates or camera truth. NES pattern diagnostics compare the legacy bank expression and corrected metadata against the captured PPU state and existing sprite sampler; this is a hardware-source color-index check, not semantic or perceptual accuracy. Use `--preview-export` to inspect this local-data scope.

For an existing NES scenario, add `--benchmark-analysis` to `--analyze-input --confirm-local-data`. After the capture trial, the tool retains at most eight copied source frames and measures 64 repetitions after eight warmups without stepping the emulator. `analysis-benchmark.private.json` records the exact frames/context/capture report, unchanged native frame, coverage/group ambiguity counts, stable output fingerprints and separate median/P95/maximum times. Snapshot extraction measures the latest frame; descriptor time averages the retained frame batch; grouping measures the history; tracking measures one publication into a fresh tracker. These hot-cache measurements exclude rendering, worker scheduling, IO, tile classification, asset matching and persistent tracking. They are not end-to-end frame times or verified object labels. Other systems and benchmark-without-analysis combinations are rejected. [Measured NES baseline](Milestone15AnalysisDiagnostics.md).

See [commercial testing](CommercialGameTesting.md), [manifest semantics](CompatibilityTestManifests.md), [reports](CompatibilityReporting.md), [performance](PerformanceRegression.md) and [Milestone 14 verification](Milestone14Verification.md).
