# Performance regression measurements

Milestone 19 adds `tools/benchmark_performance.py` for original fixture reports.
It rejects mismatched hardware/settings/layer environments and retains timing,
variance, process-memory and upload regressions in JSON/Markdown. Its tolerances
are explicit CLI options, separate from unchanged native manifest performance
policies. [Method and commands](PerformanceArchitecture.md) /
[actual results and limits](Milestone19ImplementationReport.md).

Native timing includes emulation, adapter snapshot/pixels/audio where exposed, memory capture, extraction, decoding, tracking, reconstruction, mapping, scene preparation and rendering. Renderer preparation and the last completed GPU timing query are recorded when available. Headless staging has no GPU claim.

Post-warmup samples yield median/P95/P99 and counts. Policies specify stage, minimum samples and relative plus absolute millisecond noise allowance. A policy with unit bytes uses memoryBytes distributions and absoluteBytes instead. CPU comparisons require matching CPU brand/logical count, application build, exact Windows NT version and configuration; GPU checks additionally require device and Vulkan driver encoding. Missing hardware/sample evidence produces a skipped comparison.

Working-set/private-commit measurements include emulator/driver allocations. Captured-payload and renderer target-byte accounting cover narrower allocations. They are not total GPU memory or isolated diagnostic overhead.

diagnostics-wall measures the runner's CPU work after the native host returns: replay fingerprinting, recording, tracking validation and checkpoint evaluation. Snapshot/extraction costs remain separately measured host stages; the number is not the isolated overhead of every analysis subsystem. No counterfactual render-without-diagnostics benchmark is implied.

Headless N64 emulation still uses the native core's paraLLEl-RDP Vulkan device. Without comparable GPU identity, its native timing policies are skipped. An application-renderer GPU field identifies that renderer, not an attestation of every driver allocation made inside the emulator.

Short fixture runs are smoke baselines, not controlled retail benchmarks. Use Release, matching viewport/settings/validation, an idle machine and several baselines before tightening thresholds.

See [verification](Milestone13Verification.md) for observed numbers. Long-run leak studies, isolated overhead and retail baselines remain unverified until measured.

