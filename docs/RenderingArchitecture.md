# Rendering architecture

Milestone 8 adds an opt-in multipass forward renderer. Existing themes use the established presentation path. The new renderer consumes the same read-only scene, material, sprite and camera structures.

```mermaid
flowchart LR
    A[Decoded snapshot] --> B[Profile and scene preparation]
    B --> C[Bounded draw records and culling]
    C --> D[Directional and spot shadow atlas]
    D --> E[HDR opaque and alpha-tested geometry]
    E --> F[Sorted transparent meshes and sprites]
    F --> G[Bright extraction and separable bloom]
    G --> H[Screen-space reflection and tone mapping]
    H --> I[Native video comparison and UI]
```

Forward shading fits the small scene and bounded eight-light list. It reuses mesh and atlas uploads and allows alpha-tested sprite silhouettes in the same lighting pass. Forward+ would require a light-list builder and more synchronization. Deferred shading would add material targets and a distinct transparent-lighting route. The current renderer keeps direct lighting in each geometry shader. Scene color and a normal/roughness target support post-processing.

The renderer owns RGBA16F color and normal targets, sampled scene depth, a three-tile depth atlas, and two half-resolution RGBA16F bloom targets. A frame fence gates target resize, transient descriptor recycling and mapped frame data. Render-pass dependencies connect attachment writes and fragment sampling. Source texture uploads have explicit transfer barriers. Swapchain recreation waits for device completion. Targets reuse their allocations while size and shadow resolution match.

Draws retain independent source identity. Frustum culling uses conservative transformed bounds for the main camera and each shadow camera. Blended meshes and sprites share back-to-front sorting. UI and original emulator video are composited in the final display pass. Single-sample rendering is the implemented path. MSAA remains future work. [Profiling](PerformanceProfiling.md) · [Source ownership](../src/rendering/VulkanAdvanced.cpp)
