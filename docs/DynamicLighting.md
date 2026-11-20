# Dynamic lighting

A scene can provide up to eight directional, point or spot lights. A quality preset limits how many are shaded. Lights have position, direction, RGB color, intensity, range, cone angles and shadow request. The Graphics panel can override and edit the scene's light list for the current session.

Intensity uses linear rendering units. A directional intensity scales incoming illumination. Point and spot intensity is divided by squared distance in scene units, with a smooth finite-range cutoff. Spot attenuation uses the cosine of the inner and outer cone half-angles, measured in radians. Base material color and every light use the same linear calculations. Ambient tint is a separate controllable input.

The renderer evaluates each enabled light in its forward material shader. Geometry and lighting GPU timing therefore share the opaque and transparent intervals. Emissive materials and sprites add visible radiance. Scene illumination from an emissive object requires an authored light. [Shadows](ShadowRendering.md) · [Graphics settings](GraphicsPresets.md)
