# Performance profiling

## Milestone 9 measured N64 path

Release measurements on the development Windows x64 machine and RTX 5080, November 18, 2026. Three independent runs of the real N64 hybrid smoke each render 80 moving frames after exercising the five presentation/debug profiles. The table contains medians of run means. UI drawing is excluded; the smoke runs unpaced. Native time includes the ares CPU/RSP/RDP and private GPU synchronization, with separately measured copies/observer costs removed. GPU timestamps cover the application renderer, not native paraLLEl-RDP work.

| Phase | Mean milliseconds per video step |
| --- | ---: |
| Native execution/render synchronization | 9.160 |
| Physical memory snapshot | 0.641 |
| Native video copy | 0.0539 |
| RSP observer | 0.00135 |
| RDP observer | 0.00391 |
| Graphics decode/reconstruction, including texture handling | 0.0444 |
| Texture handling/cache check (subset of extraction) | 0.00137 |
| Semantic verification/decoding | 0.00905 |
| Scene/profile update | 0.0325 |
| Application render CPU | 1.113 |
| Application GPU | 0.106 |

Per-run CPU frame ranges had median endpoints 8.49–14.02 ms. Two UI-free warm-up renders separate the diagnostic screenshot from GPU timing. This is an unpaced diagnostic, not a whole-game or display-pacing guarantee. Interactive execution still uses the native rational fixed-step scheduler; the ROM may complete a game update over multiple video steps. Source mesh buffers are reused for rigid motion, and unchanged CPU texture conversions/GPU uploads are cached.

Separate capture enabled/disabled replays each perform 64 native steps, including startup, and compare all 48 observed telemetry/video snapshots exactly. Three run totals were 600.504/591.280, 600.802/596.314 and 599.084/593.538 ms (on/off). The median pair is 600.504/593.538 ms, about 1.17% apart, or 0.109 ms per requested step. This noisy end-to-end delta includes timing variability and cannot be equated with the isolated observer timers. Disabled capture retains native emulation, ordinary memory/video snapshots and the compiled hook checks. No claim of zero or universally negligible overhead is made.

Median measured peak process working set was 496,803,840 bytes (473.79 MiB), and peak private commit was 1,066,872,832 bytes (1017.45 MiB), including both native contexts and driver CPU allocations. Application render targets accounted for 19,660,800 bytes (18.75 MiB). Total native GPU VRAM is not exposed by this bridge and was not measured. The host's physical/graphics snapshot regions total about 4.04 MiB plus video/audio, while pending/completed observer task/IMEM/command storage is bounded to about 80 KiB. These component sizes do not replace the measured process totals.

Reproduce with `python tools/benchmark_n64.py --exe out/build/verified/Release/ModernRetro3dRenderer.exe --out out/n64-benchmark --runs 3`. It writes per-run logs and `report.json`, sampling Windows process working-set/commit counters. `mrr_n64_tests` prints projection and capture on/off results. The exact verified ROM digest lives in the game profile. [Capture ownership](GraphicsCaptureProtocol.md) · [Compatibility scope](CompatibilityMatrix.md)

The renderer uses timestamp queries only when the graphics queue reports nonzero valid timestamp bits. Results are read after the frame fence and converted using the device timestamp period with wrap masking. Total frame timing covers recorded GPU work. Separate intervals cover shadow rendering, opaque geometry with direct lighting, blended geometry and sprites, and post-processing including bloom, screen-space reflections and tone mapping. Forward lighting has no separate lighting pass.

The CPU measures advanced frame preparation and reports image allocation requirements for its persistent render targets. The console panel retains native core, memory snapshot, RGBA, audio, graphics extraction, semantic decoding, world reconstruction and asset mapping measurements.

`--graphics-smoke` performs deterministic readback tests and benchmarks basic, multi-light, shadow, 128-sprite, 512-particle and reflection scenes. It reports 16-frame GPU means and particle spawn/sampling CPU time. These small controlled workloads measure implemented paths. They provide no whole-game performance guarantee. FIFO present waits and CPU emulator time are outside the GPU timestamp interval.

Emulation continues using its native rational fixed-step clock. Display refresh does not alter simulation physics. Catch-up is capped at 250 ms per application update after a stall. Sustained renderer overload can reduce wall-clock progress with this existing policy. [Measured results](../DEVELOPMENT_STATUS.md) · [Khronos timestamp requirements](https://docs.vulkan.org/spec/latest/chapters/queries.html)
