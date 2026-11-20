# HDR and post-processing

Advanced scene color uses RGBA16F in linear space. Bright lights and emission can exceed one before post-processing. Manual exposure is stable until the user or profile changes it. Tone mapping can be disabled or select Reinhard or a filmic ACES-inspired curve.

Bloom extracts pixels above a configurable threshold into a half-resolution float target. A separable Gaussian filter uses two reusable targets, adjustable radius and one to four iterations. The final pass adds bloom before exposure and tone mapping. Saturation, contrast and RGB tint follow tone mapping. The final sRGB attachment performs display encoding. An UNORM swapchain uses explicit shader encoding.

The current effect scope is the full replacement scene, including world sprites and scene background layers. Original emulator pixels, HUD sprites and UI use the final display pass. Retro themes can leave `graphics.enabled` false, and nearest-neighbor low-resolution presentation remains available. HDR10 monitor output, automatic exposure and arbitrary per-layer effect masks remain future work. [Example settings](GraphicsPresets.md)
