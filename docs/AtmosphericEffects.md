# Atmospheric effects

Distance fog uses exponential-squared attenuation from the camera. Its color, density and start distance are configurable. Mesh fragments and fog-enabled world sprites use the same scene-linear blend before tone mapping. A sprite style can opt out through its fog flag.

The modern arena themes provide a dark industrial environment. The material showroom allows orbiting through a fogged stage and editing density and color in Graphics. Fog is configured independently of light and particle systems through `GraphicsSettings`, which provides an extension point for a future volume renderer. Height-dependent fog, volumetric scattering, temporal accumulation and local fog volumes remain unimplemented. [Post-processing](HDRAndPostProcessing.md)
