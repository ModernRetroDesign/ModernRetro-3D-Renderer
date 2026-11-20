# Milestone 13 real-emulator A–D acceptance

A: NES real emulator; wrong atlas actor and world offset detected, validated profile correction passed.

B: N64 original geometry and modern mesh rendered in Vulkan; controlled offset failed and corrected profile passed.

C: Native player and two enemy identities preserved, native-feet sprites; all three source axes changed, camera rotation selected 5 directional bins; grounding observed. Vulkan pixel probes:
- probe.sprite-visible-pixels: 2475.000000 pixels
- probe.occluded-residual-pixels: 0.000000 pixels
- probe.environment-pixels: 507501.000000 pixels

D: test-only shared presentation observation fault detected in real NES and SMS scenarios; both passed after removing the fault. This tests the shared diagnostic path, not a modified emulator or production shader.

Every visual experiment compared full M11 authoritative recordings against its corresponding baseline. Public exports contain only original MIT fixtures. Each subrun has JSON/Markdown and a cold-load reproduction recipe.

Authority scope: complete recorded timelines, selected RAM windows, native pixels and decoded gameplay metadata. This is not a full portable emulator save-state comparison.
