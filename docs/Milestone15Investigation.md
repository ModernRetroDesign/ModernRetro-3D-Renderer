# Milestone 15: scope and initial Crash 2 investigation

Historical investigation and deferral below. The November 20, 2026 [replacement-core review and user fallback decision](PS1CoreReview.md) supersede the requirement to wait for another emulator. The failure evidence and prohibition on emulator repairs remain in force.

Milestone 15's initial investigation reproduced the M14 Crash 2 replay failure and checked upstream compatibility. The user then set the boundary: **emulator-core repair is outside this project; defer further PS1 compatibility development until another emulator backend is integrated**. Existing PS1 functionality and controlled fixtures remain available. This decision does not authorize adding or upgrading an emulator now. Subsequent renderer-only work is documented in the [active-goal completion audit](Milestone15CompletionAudit.md); it does not expand PS1 acceptance.

## Official compatibility cross-check

Checked November 19, 2026:

- The [official ares compatibility index](https://ares-emu.net/compatibility) labels PlayStation **Experimental**.
- The [official Crash search](https://ares-emu.net/compatibility/sony-playstation?search=Crash) lists **Crash Bandicoot 2 - Cortex Strikes Back (USA)** as **Completable, Unverified**, with tested version **v134** and one linked issue. The site explains that an unverified completion rating is an expectation, not a confirmed completed playthrough.
- Linked [issue #576](https://github.com/ares-emulator/ares/issues/576) concerns lobby hologram/polygon flickering and is **closed**. Its original report used v128. It does not establish that the local replay difference is a currently confirmed upstream issue.
- Our pinned integration is **ares v148**, commit `0aafd85789215e84e1e43415c07d4c88461b7899`. The official game listing does not identify our exact disc-set hash, BIOS configuration, bridge or replay initialization. Upstream playability, local boot/gameplay, replay repeatability and renderer correctness remain separate evidence.

Local provenance: `out/m15-official-compatibility.json`, `out/m15-ares-crash.html`. No issue, comment or game data was sent upstream.

## Reproduction and observations

The preserved M14 manifest and exact local disc-set identity reproduced the original result with the unchanged integration: **3,964/4,324 executed frames**, divergence at compared frame **1,802** on the second cold load. Its comparison window starts at 1,801, so that result does not establish equality during earlier startup. Evidence: `test-results/m15/crash-baseline/`, `out/m15-crash-baseline.log`.

A direct native probe compared two full 2,162-frame cold loads, both with capture enabled and with capture disabled. Native RAM hashes first differ at frame 1, selected CPU execution observations at 486, and video at 1,546 in both capture configurations. The raw bridge probe can read snapshots during blank startup, while the ordinary adapter withholds observations until its availability conditions are met; these sample ranges must not be conflated. With explicit RAM/scratchpad selections and comparison from startup, the ordinary runner reports its first available difference at **230**. Evidence: `test-results/m15/{native-on,native-off,startup-baseline}/`, `out/m15-startup-baseline.log`.

At native frame **1,802**, the checked image pair differs in **24 pixels, all at x=511**, the rightmost column of a 512×240 output. The rest of that pair matches. This is no evidence that two different attract screens were selected. It also does not prove all later images or hidden gameplay state agree.

The pinned source uses clock-seeded retail power-on RAM/VRAM initialization. It also contains a function-static CD clock remainder that is outside the disc power-on reset state. These findings motivated isolated experiments; they are not a renderer defect diagnosis. Experimental seed/core-reset patches were **withdrawn**, along with their application/API plumbing. No seed option, timing-reset patch, native-state layout change or new emulator behavior remains in project source.

Ignored experimental records remain locally as investigation history, not accepted fixes or production compatibility results. They must not be copied back into CMake, the native SDK or public fixtures. At this restoration point the source tree and active SDK retained the established M14 integration, with native DLL SHA-256 `d07d3686fbdda94f5acf87cc85fcb1618adc6dcfbc4eafc7bba3619118f1e52c` restored in the SDK and both application configurations. The subsequent [scope recovery](Milestone15ScopeAudit.md) preserves that historical binary and separately identifies its fresh observation-only SDK and new tests; it does not relabel old reports.

After restoration, **3/3 Debug checks pass**: compatibility units, native PS1 and Vulkan PS1, with the established validation environment. `out/m15-restored-checks.log`. M14's strict commercial failure remains recorded. It was not masked, cropped away, reclassified as a pass, or replaced by the official playability rating. No new version or M15 completion is claimed.

## Continuing scope

Milestone 15 will prioritize renderer-side diagnostics and real-game reconstruction on established backends, beginning with the existing reproducible NES scenarios. Consult official compatibility for selected titles/versions before treating a failure as a renderer bug. Compare source observations, extraction, inferred objects, reviewed mappings and rendered output as separate stages. Preserve uncertainty and measure any correction with held-out input and cross-game regressions.

Further PS1 retail qualification, world/camera recovery, command-coverage expansion and replay repair are deferred pending an alternate backend. Existing source video, local catalog records, recorded failures and controlled PS1 regression fixtures remain intact. Emulator addition, core fixes, synthetic memory initialization and silent comparison relaxation are outside this work.
