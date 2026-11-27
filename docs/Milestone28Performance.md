# Milestone 28 measured performance

November 24, 2026. Local Release observations, uncontrolled OS filesystem/driver
caches, one existing GPU/desktop. Private exact identities/configurations are
retained in `test-results/milestone28`. No OS-cold or general speedup claim.

## Persistent pipeline cache

Nineteen fresh processes cover cold/warm, disabled, corrupt/recovered,
driver/device/UUID/shader identity rejection, explicit clear and actual shader
word invalidation in a private application copy. All measured 1100 × 760 RGBA
images have SHA-256
`19ee1ba8048e56dec78f79f4f0baf81278d8332e343ccf66a616075ad91b41e3`.
The saved driver payload is 350,534 bytes in this tested build. Later renderer
builds have independent identities and fresh cache/workflow tests.

| Observation | Host pipeline creation ms | First successful present API return ms |
|---|---:|---:|
| First measured empty project cache | 449.50 | 1065.30 |
| Warm process 1 | 28.41 | 641.70 |
| Warm process 2 | 19.06 | 653.59 |
| Warm process 3 | 2.01 | 559.18 |
| Warm process 4 | 2.58 | 524.92 |
| Disabled process 1 | 19.81 | 572.97 |
| Disabled process 2 | 20.64 | 563.81 |
| Disabled process 3 | 21.50 | 561.77 |

The first large difference is confounded by uncontrolled caches and run order.
Some warm pipeline timings improve, while disabled end-to-end startup overlaps
warm. A portable end-to-end performance improvement is **unestablished**. Report
cache eligibility/acceptance separately from actual pipeline work and total time.

### Balanced continuation comparison

A subsequent preserved Release binary runs three warmups followed by **eight
balanced shuffled AB/BA pairs** (16 fresh measured processes). Only project cache
enablement changes; geometry/shaders, pipeline count and original pixels stay
identical. Seed 28 controls test order only; no emulator is linked. OS/driver
caches remain uncontrolled. These production timings omit validation; separate
GPU correctness runs enable it.

| Metric | Actual result |
|---|---:|
| Enabled pipeline creation median | 2.01445 ms |
| Disabled pipeline creation median | 17.87825 ms |
| Median within-pair pipeline saving | **15.76165 ms** |
| Pipeline saving in all eight pairs | 13.967–17.611 ms |
| Median within-pair first-present saving | 11.05170 ms |
| First-present saving range | −1.423–15.232 ms (seven of eight positive) |

This verifies a **local pipeline-startup improvement** with exact output. It does
not establish a portable/general startup improvement, OS-cold behavior or a driver
entry-hit count. Private `cache-paired-01.private.json` retains every sample and
the executable SHA; the tested executable is preserved. Earlier mixed/negative
observations remain evidence.

## Real profile discovery and preparation

`mrr_startup_catalog` invokes actual ProfileManager discovery/schema validation
four times and actual preparation/assets three times per fixture. Only public
release-allowlisted profiles and owned clones are used. Bounds remain **192
files / 8 MiB JSON**, not a claimed multi-thousand-profile catalog.

| Catalog | JSON bytes | Constructor ms | Four discovery/validation runs ms | Three prepare/assets runs ms |
|---|---:|---:|---|---|
| 90 entries | 451811 | 0.12 | 36.02, 36.04, 34.59, 34.02 | 66.68, 40.40, 57.16 |
| 180 entries | 487621 | 0.14 | 52.38, 49.76, 51.60, 51.08 | 74.13, 51.97, 55.07 |

No schema/integrity validation or profile selection is skipped. Existing async
profile preparation stays intact. These catalog-only tools have no first-present
measurement; absent stages are explicitly unobserved.

## Recording and HDR readback

Initial HDR recordings exposed slow direct CPU reads of mapped GPU memory. A
bulk copy into CPU-owned storage followed by an exact 65,536-entry binary16-to-SDR
lookup removes that new renderer bottleneck. The lookup is checked against the
scalar oracle for every half pattern; source PCM and native video are untouched.
All earlier slow/failing outputs remain private.

The corrected short 640 × 480 HDR runs present 77 / 125 times, average render
8.49 / 9.07 ms, maxima 12.6 / 32.1 ms; worker maxima 1.18 / 1.49 ms. The resulting
20 / 35 frame AVI clips have zero queue drops and held duplicates in that run.
SDR and scRGB independent A/V marker offsets measured 2.708 ms and 24.188 ms,
respectively, within the explicit 50 ms fixture tolerance. Real-device latency,
120-second stress, peak VRAM and universal 60-FPS throughput remain unverified.

Startup and performance diagnostics do not insert extra native steps, change
emulator clocks or serialize native state. Full-suite timing and failures are
reported separately; targeted measurements are not overall regression stability.

## November 25 project validation follow-up

Current full Release154/154 completes753.56s; actual user-built Debug154/154
completes1508.18s, zero skips. Debug project-performance passes141.76s under
unchanged180. Reusing identical fixed grammar/reserved-name rules reduces the
private 30,000-call diagnostic from1.33million allocations to300,000. All134
before/after decisions/paths/errors match;130 concurrent regression assertions
pass in both builds. Isolated user CPU falls9.90625s, but wall time rises11.52587s
in an uncontrolled pair. No resolved intermittent timeout or general latency
improvement is claimed. See [the detailed findings](Milestone28ProjectPerformanceInvestigation.md).
