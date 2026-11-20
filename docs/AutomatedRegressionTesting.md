# Automated regression testing

Build mrr_compatibility_runner with the prepared native SDKs. It executes real emulator input/decoding/profile staging without SDL or the application renderer. The native N64 core still requires a Vulkan-capable device for paraLLEl-RDP. Core compatibility tests also build without native adapters.

Run the executable with --suite compatibility/public-all.json, --profiles profiles, --content-root pointing to the built assets/homebrew and --output selecting a local directory. Use --manifest FILE for one scenario; --rom explicitly selects a matching local content file. The windowed application accepts --compatibility-suite and --compatibility-test for actual Vulkan execution.

Options include bounded --repeat, --baseline REPORT, --preview-export, --observations, --captures and --confirm-local-data. A reviewed visual-profile experiment additionally needs --allow-profile-change; otherwise differing profile revisions block the comparison. SIGINT cancels between frames. Each run writes JSON/Markdown and a reproduction recipe; suite-summary JSON distinguishes pass/fail/skip/block/cancel. Unavailable required performance evidence yields a skipped comparison.

Exit codes are 0 for passes without failures/blocks, 1 failure/divergence, 2 blocked/precondition/usage, 3 cancellation and 77 all skipped. Requiring full coverage also requires checking skip/block counters.

BUILD_TESTING adds the real Vulkan --compatibility-acceptance A–D harness. Wrong mappings use isolated profile copies; cross-game faults exist only in the test wrapper. See [CI](CIIntegration.md).


## Local library campaigns and input diagnostics

The same runner accepts `--library PATH --scan-only` and `--catalog FILE --run`, with exact hash/system selection, per-system caps, process timeouts, cancellation and compatible resume. Commercial runs stay local and never join default public CI. `--analyze-input --confirm-local-data` compares capture/native authority, a neutral-direction control, inferred memory candidates and bounded visual groups for one manifest. See [complete commands and limits](CommercialGameLibrary.md).

Optional local Python QA: `python tools/verify_library_resume.py --runner RUNNER --catalog PRIVATE_CATALOG --profiles profiles --output test-results/resume --hash EXACT_SHA256`. Repeat `--hash` for cross-game coverage and add `--firmware-root BIOS_DIRECTORY` when required. It executes a short original-output scenario, confirms matching evidence reuse and restored catalog status, temporarily moves only its own generated report, verifies missing evidence forces another execution, then restores the original report. No game data is copied or acquired. It stays outside public CI.
