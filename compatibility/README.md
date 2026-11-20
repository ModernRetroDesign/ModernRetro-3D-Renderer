# Compatibility scenarios and evidence

The catalog contains eight original MIT homebrew fixtures and sixty **untested commercial planning targets**. A title/filename is never content identity: executable scenarios require exact SHA-256 and a matching local backend/profile combination.

- `public-all.json`: all eight native/headless scenarios, with explicit repeat-observation windows.
- `public-gpu.json`: actual Vulkan replacement rendering on all eight fixture families.
- `public-gb.json`, `public-ares-2d.json`, `public-2d.json`, `public-3d.json`: smaller SDK/scenario subsets.
- `scenarios`: bounded version-1 inputs, memory health rules, independent replacement expectations and performance policies.
- `schemas`: standalone JSON schemas; C++ codecs additionally enforce semantic/resource relationships.
- `examples`: original-fixture metadata reports and reproduction examples; captured private data is excluded by default.

Build and run `mrr_compatibility_runner --suite compatibility/public-all.json --profiles profiles --content-root out/build/verified/Release/assets/homebrew --output out/compatibility-run`. The windowed application accepts `--compatibility-suite` for GPU execution. F11 in a console session exposes the six panels. Native N64 emulation still requires Vulkan even without the application renderer.

Read [commands](../docs/AutomatedRegressionTesting.md), [manifest semantics](../docs/CompatibilityTestManifests.md), [privacy](../docs/CommercialGameTesting.md), [verification and limits](../docs/Milestone13Verification.md). Reports are local; no cloud service or game-content download is required.
