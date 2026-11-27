# Milestone 19 measured baseline

Before production changes, original Release/Debug suites pass 54/54 each
(155.80/552.52 seconds). The initial Debug compiler environment error and retry
are preserved. The 685-file checkpoint identity is in Milestone19Plan.md.

The instrumented original-fixture harness is built without any optimization.
Normal Release timing removes `VK_INSTANCE_LAYERS`; Debug validation stays
enabled for correctness. Earlier forced-layer diagnostic runs are retained in
`baseline-128`/`baseline-512`, and are not production timing claims.

First normal Release run, 96 measured frames after eight warmup frames, 128
character/object parameter, same 640x400 captured output on RTX 5080:

| Workload | Update median ms | Advanced preparation ms | Command recording ms | GPU ms |
|---|---:|---:|---:|---:|
| Mock 3D skeletal scene | .0823 | .01 | .03 | .0229 |
| Camera updates, same immutable 1 MiB texture/geometry frame | .8245 | .01 | .03 | .0221 |
| 1,024 repeated static objects | .0135 | .25 | .35 | .0551 |
| 128 independent skeletal characters | .1834 | .26 | .24 | .0473 |
| 512 directional sprite characters | .4113 | .12 | .11 | .0253 |

Twelve synchronous profile activations have median 20.7309 ms; this exceeds a
16.667 ms presentation budget. These are measured costs, not estimates from
source inspection. Three repeated runs at parameters 128 and 512, native
component timing and timed N64/PS1 sessions are retained under the ignored
`test-results/milestone19/baseline-clean-*` and `baseline-native-n64` trees.
The JSON records exact driver/API, hardware, output size, executable hash,
configuration, stage distributions and output pixel digests.

Targets justified by this baseline: avoid rehashing an owned immutable frame on
camera-only presentations, reduce consecutive shared-mesh command/state overhead,
reuse joint globals for palettes/attachments, move CPU profile preparation off
the application thread and bound interactive catch-up bursts. Presentation calls
are commonly limited by FIFO waits near 8.5 ms; CPU savings alone do not imply
higher FPS. Native execution, physical scanout latency and driver VRAM remain
distinct from application GPU timestamps/resource accounting.
