# Milestone 19 baseline and execution plan

November 21, 2026. Preserve all previous work and source authority. Changes are
renderer/reconstruction (A), or integration through existing read-only interfaces
(B). No upstream source, games, dependency revisions or existing licenses change.

The pre-change 685-file checkpoint is `out/m19-baseline-source.zip`, SHA-256
`97280bc62edf1fe73c26f9de26da1b2195299b3fd2cc6c1666bb10e204dc1b60`.
Per-file hashes are local in `test-results/milestone19/baseline-source.private.json`.
Release baseline passes 54/54 (155.80 seconds). The initial Debug build fails
because its shell lacks compiler standard-library paths (`ctime`); this is an
environment failure, not a test pass. The preserved M18 Debug executables pass
54/54 in 552.52 seconds with the corrected environment and Vulkan synchronization
validation.

Inspection: emulation and Vulkan submission share the application thread; the
renderer waits on one frame fence and retains previous/current source states.
Native tick observes every executed frame and delivers its events before the
next tick. FixedStep caps incoming wall time at 250 ms, but allows a long burst
of catch-up steps. Character palettes and every visible attachment independently
traverse the same hierarchy. Advanced draws redundantly bind identical Vulkan
state and submit each shared-mesh instance separately. Existing geometry caches
hash vertices/textures correctly, but camera-only application rebuilds hash the
same immutable source frame again. CPU preparation for profile activation is
synchronous. Existing analysis/baking workers already operate on copied inputs.

First add bounded opt-in stage history, actual renderer wait/record/submit/pass
timers, resource counters and reproducible original A/B/F/G/H workloads. Preserve
instrumented baseline results before optimizations. Reuse compatibility reports
for C/D/E native and eligible exact-ROM retail timing rather than create a second
game configuration format. Then measure targeted pose reuse, shared-mesh draw
batching/state reuse, immutable geometry-frame reuse, bounded scheduler debt and
single-worker profile preparation. Test both reference and optimized outputs.

Acceptance requires native authority, prior suites, invalidation/lifetime and
worker cancellation tests, scaling, repeated load/reset/profile transitions and
configurable timed stability runs. Report actual duration, statistics, memory,
hardware, settings and negative results; display latency, unavailable retail
semantics, device-loss recovery and unsupported GPU features remain explicit.

Execution: final Release and Debug pass 59/59 each (28 GPU tests), app-free
mock-only Release 17/17. Matched original benchmarks, actual native replacement
180.91/60.57-second tests and twelve-revision retail baseline/final campaigns
are recorded in [the report](Milestone19ImplementationReport.md), with all
[61 criteria audited](Milestone19CompletionAudit.md). The plan's broader
physical-latency, process-memory and hardware limits are retained.
