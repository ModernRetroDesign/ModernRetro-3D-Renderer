# Camera-aware reconstruction

Explicit model/world/view/clip/NDC/screen spaces are retained. Only qualified transforms support free-camera world presentation. Screen observations never authorize guessed 3D models. Procedural worlds require decoded map scale/origin and, by default, camera data.

Scroll transforms update cached local modules. Scene/map/rule changes invalidate affected layers. Existing profiles select perspective or orthographic presentation. Missing required camera data preserves native video and publishes no generated world.

Directional sprites use camera-relative angle and native facing. Native-feet anchoring follows source bounds while all gameplay axes remain emulated. Vulkan projection flips Y once; the authoring canvas uses (ndc.y + 1) / 2 rather than flipping it again. This overlay error was corrected during validation.

N64 world/camera scope remains its recognized original protocol. PS1 worlds remain metadata-assisted with independent GTE checks; general retail recovery is unavailable. Native framebuffer comparison and unsupported-capture diagnostics remain available. [Direction convention](DirectionalSpriteGeneration.md) / [camera investigation](CameraReconstruction.md).
