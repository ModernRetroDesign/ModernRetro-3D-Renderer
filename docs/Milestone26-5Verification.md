# Milestone 26.5 — verification ledger

November 24, 2026. **Investigation complete; milestone qualification PARTIAL.**
Complete current Release and Debug suites pass. Passing diagnostics do not
qualify native visuals that fail the unchanged original counter check, and
later passes do not establish causes for the old intermittent failures.

## Historical evidence and checkpoint

The complete M26 source archive is retained and its SHA-256 verified:
`70fe24200c4390a09376ce951553dcbf826384e25590b71e50605cad73552596`.
All **1,152** archived source files matched the workspace before this work.
Existing generated reports and CTest logs were independently archived before
replacement. Historical full Release **132/134**, **131/134** and full Debug
**134/134** remain in the [M26 ledger](Milestone26Verification.md); no failed
attempt is removed or reclassified solely because a rerun passes.

## Executed M26.5 checks

All artifacts listed below are private under `test-results/milestone265` unless
otherwise stated. Native media/captures/cards remain outside public source.

| Evidence | Actual outcome / scope |
|---|---|
| `baseline-release-01.xml` | **134/134**, no skips, **683.78 s**; preserved M26 binaries, sequential complete Release without competing compilation |
| `final-release-01.xml` | **134/134**, no skips, **586.98 s**, current integration; **50 GPU**, **58 native**, **21 state** cases. Project benchmark **87.32 s**. No competing build/native campaign |
| `final-debug-01.xml` | **134/134**, no skips, **1,352.91 s**, **50 GPU** checks with available Vulkan validation. Project benchmark **120.12 s**. Sequential suite after all compilation/native campaigns ended |
| `targeted-release-01.xml` | **6/6**, **98.16 s**: strict bridge/adapter card workflows, native PS1, hot cards, disc observation and project benchmark. Performance case **76.37 s**, unchanged 180-second timeout |
| `ps1-strict-repeat-01.xml` and log | Two strict bridge/adapter PS1 card tests, **five executions each**, all ten pass (40 fresh native/adapter processes), **19.74 s**; native image comparisons unchanged |
| `ps1-contended-repeat-01.xml` and context | Additional **ten** strict executions, all pass, **22.60 s**. Despite its run name, no compiler process was recorded at launch; **not counted as verified compiler-load exposure** |
| `contended-performance-01.xml`, `contention-experiment-01.private.json` | **1/1**, **150.94 s**, same Release benchmark/workload/180-second timeout during actual two-worker Debug compilation plus five-second process sampling; 18/28 samples record compiler processes. Confirms resource sensitivity in this experiment, not the original timeout's cause |
| `final-debug-build-01.log` | Complete Debug build succeeds; no tests are run concurrently with compilation except the explicitly labeled resource experiment |
| `strict-disc-release-01.log`, retained child exit/cards | **FAIL**, unchanged original counter image at frame 1066; successful original progress/card/sector telemetry does not override failed pixels. Observer disabled |
| `presentation-pair-02.private.json` | Six integrated original-disc processes complete data/card/tray sequence; **all six final counter verdicts fail**. Actual source callback conversion equals adapter pixels in every recorded comparison |
| `independent-pair-03.private.json` | Six matched-input command-frontend processes complete; **29/30 stage counter verdicts fail**, one read-startup stage succeeds. All 30 stage telemetry arrays match. No project graphics hooks, native states or core changes |
| `quiet-independent-01/result.private.json` | Final diagnostic binary, separate quiet saved-card continuation: **7/7 stage counter failures**, matching stage telemetry, mode 1/zero draw bounds. Binary/BIOS/initial-card/input/configuration hashes retained |
| `app-presentation-01/result.private.json` | Six full production-session stages; exact native → adapter parity and **zero Vulkan differences across 691,200 viewport pixels per stage**, including alpha. Failed native counter remains separate |
| `app-presentation-debug-01/result.private.json` and log | Same six-stage exact comparison in Debug with Vulkan validation enabled; zero viewport differences and no reported validation errors |
| `retail-ridge-01` through `08` | Eight retained original-control attempts; attempt 06 game SAVE OK!, fresh attempts 07/08 game LOAD OK! (observation off/on). Bounded initial record-file acceptance, not earned racing progress |
| `retail-progress-01.private.json`, `retail-image-assessment-01.private.json` | Existing Super Metroid/Mario/Ocarina cases, **6 configurations / 12 processes**, no file-loading/checkpoint failures. Current native images: title screen / NEW / AAA respectively, capture on/off; only Ocarina bounded name/file acceptance verified |
| `native-default-control-01.private.json` | Strict old/new default-off controls **12/14**; both SNES capture modes retain cold WRAM-only differences. Whole-RAM equality is not silently exempted |
| `native-observer-control-01.private.json` | Same current binary observer off/on **12/14** strict configurations; same SNES limitation. Six other systems match measured full RAM/RGBA/PCM/boundaries, 80 calls/configuration |
| `snes-controls-01/classification.private.json` | Old/old itself varies in 131,024/131,072 WRAM bytes at calls 1/80; initialized 40 fixture bytes match at those calls, and all measured video/PCM/boundaries match across 80 calls. No forced entropy or memory mask |
| `native-scope-02.private.json` | **81** reviewed integration/diagnostic files; unchanged **24** overlays, **3,633** ares and **637** SameBoy files; verbatim media metadata and four rejected negative scope cases |
| `native-scope-final.private.json` | Final diagnostic source/policy audit repeats all **81 / 24 / 3,633 / 637** checks and unchanged media derivations; four negative scope cases rejected |

Diagnostic setup/build failures are retained separately: initial wrong fixture
directory, independent tray/path setup, and a JSON/string comparison compile
error in the new retail diagnostic, plus a diagnostic-header include-order
failure after formatting. Corrected setup is not a production
integration fix. Neither setup failures nor successful diagnostic reruns are
substituted for the old unclassified native child exit.

## Complete current-source regression campaigns

Both complete current suites pass, with no skip. They include build/native,
2D/N64/PS1/SameBoy, extraction/reconstruction/replacement, controller routing,
project/package/privacy, card persistence and existing state-gate checks.
The existing private cartridge campaign separately passes twelve processes.
No Vulkan validation error is reported by the complete Debug suite or the
explicit original-frame comparison. These are measured configurations, not
clean-machine, physical-controller, complete-game or universal stability claims.

The strict disc qualification still fails. Registered `disc_native_observation`
deliberately records PARTIAL presentation while checking data/card/tray behavior;
its successful diagnostic exit does not turn the failed pixel acceptance into
a pass. Historical direct-EXE image and read-child failures were not reproduced
in the current complete suites or strict repeats and remain causally unconfirmed.
The contended benchmark measures slower execution but does not reproduce the
old timeout. Workload, 180-second limit and native pixel comparisons are unchanged.

## Preservation and changes

No confirmed **production** adapter/renderer defect was demonstrated, so no
speculative production correction is applied. The optional default-off observer
and explicit diagnostic tools are class B integration/read-only work; their
setup corrections are separately recorded. No class C emulator change occurs.
Pinned versions, upstream bytes/overlays, native algorithms/serialization,
original fixture sources, existing license texts and README AI/human-supervision
attribution are preserved. N64 and retail/disc PS1 production states stay disabled.

Existing source/evidence checkpoints and SDKs remain. Generated reports/CTest
logs are archived before subsequent runs (`after-final-release-01-reports` and
`after-final-debug-01-reports`, plus earlier checkpoints). New save/card/retail
campaigns use isolated private roots. Nothing is uploaded or published.
The final source checkpoint is `out/m265-final-source.zip`, with its explicit
approved source inventory/hashes in `final-source.private.json`; private media,
cards, captures, recipes and experimental binaries are excluded from source.

## Milestone 27 recommendation

**Conditional go for renderer/authoring work confined to verified workflows.**
Retain the existing state gates, original-output availability, disc-context
suspension and explicit PS1 native visual limits. Do not describe M26 as fully
accepted, declare every intermittent failure repaired, or enable complete
multi-disc/earned retail-progress/universal save-state claims. Work depending on
those unavailable qualifications should remain on hold. No M27 feature was
implemented in this investigation.

The [root-cause report](Milestone26-5Investigation.md) documents exact comparison
boundaries, startup/threading limits and remaining uncertainty. The additive
[acceptance ledger](../compatibility/game-progress-m265-acceptance.json)
retains both measured successes and unresolved obligations, without rewriting
the historical 66-row M26 ledger.
