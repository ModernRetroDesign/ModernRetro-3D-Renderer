# Shadow rendering

The depth atlas has three square tiles. One directional light may use one or two nested orthographic ranges centered on the camera target. A spot light may use the third tile with a perspective shadow camera. Each frame updates moving casters from the current scene. Conservative culling retains casters intersecting each light's range.

Resolution is configurable from 128 to 2048 per tile and is capped by the GPU's image limit. Receiver depth bias, world-space normal bias, distance and the directional range count are configurable. A bounded 3×3 PCF kernel softens the result and clamps its samples within the atlas tile. These nested ranges are an initial coverage strategy. Stabilized frustum-split cascades and transition blending remain future work.

Sprite shadow choices are none, contact, billboard and proxy. Contact uses a radial alpha decal on the configured ground height, with size and opacity controls. Existing arena grounding decals continue using decoded surface heights. Billboard casts the alpha-tested visible sprite plane into the atlas. Its silhouette depends on the viewing plane. Proxy casts a hidden box or crystal with configurable scale and object yaw. Proxy geometry belongs to presentation and participates only in shadow drawing.

Point-light cubemap shadows, multiple shadowed directional lights and multiple shadowed spots remain unimplemented. Extra lights continue shading. [Sprite settings](SpriteLighting.md) · [GPU validation](RendererDebugging.md)
