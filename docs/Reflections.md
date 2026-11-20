# Reflections

The PBR shader samples an optional equirectangular environment texture. A procedural sky gradient is the fallback. View-angle Fresnel, metallic response, roughness and occlusion modulate its contribution. Roughness blends environment detail toward ambient as an initial approximation. Prefiltered cubemaps and a BRDF lookup table remain future work.

The optional screen-space pass reconstructs world positions from sampled depth and the inverse view-projection matrix. It marches up to 24 steps along the reflected direction, compares against scene depth and samples HDR color at a detected hit. Screen-edge fading and roughness limit the result. Missing hits retain the environment contribution. The pass uses current visible screen data, so offscreen and hidden geometry are absent. Thin geometry and transparent layers can produce incomplete results.

The scene environment handle is a simple extension point for future spatial reflection probes. Probe capture/baking and ray-traced reflections remain unimplemented. [Architecture](RenderingArchitecture.md) · [Performance](PerformanceProfiling.md)
