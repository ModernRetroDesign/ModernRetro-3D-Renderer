# Compatibility CI integration

Core compatibility tests build mock-only/app-free. Native CTest cases register only with their built adapter/fixture toolchains: GB, ares 2D, N64 and PS1 are separate cases. Native tests are serial and bounded. Exit 77 is skipped; missing SDK coverage must not be reported as passed.

BUILD_TESTING plus MRR_ENABLE_GPU_TEST enables optional real Vulkan A–D acceptance. It requires a display/device, runs serially, has a timeout and fails on validation errors. The public GPU suite supplements existing system smokes.

The native N64 core requires its own Vulkan-capable device even in the app-free lane. The manually dispatched native runner must provide that capability as well as the pinned SDK/tool paths. A missing device is visible as failure/blocked coverage, never a CPU-only N64 success.

tools/compatibility_ci.ps1 runs a prepared build and checks native skip/block/failure counters. Public jobs use original redistributable fixtures only. Commercial testing is local; private captures must not be published as CI artifacts.

Retain suite-summary and JSON/Markdown evidence. Compare baselines only for matching content/backend/profile and compatible hardware/settings. Pin SDK/tool sources and preserve offline builds.

Compatibility adds no cloud account or runtime Python dependency. See [building](Building.md), [automated tests](AutomatedRegressionTesting.md) and [verification](Milestone13Verification.md).

