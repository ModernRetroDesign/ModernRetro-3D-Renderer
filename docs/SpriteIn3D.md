# Sprites in 3D

`SpriteInstance` defines a quad in world units or logical screen pixels. Its position is the point under the normalized pivot. Character sprites put the pivot at their feet. The instance also carries a normalized UV rectangle, filter, tint, alpha threshold and depth policy. World sprites can use arbitrary X/Y/Z positions. Screen-space quads use a top-left origin and draw in scene order.

## Facing the camera

- A **screen-facing billboard** uses the camera's right and up vectors. The courtyard beacons use this mode.
- An **upright billboard** faces the projected camera direction around world Y. The 3D characters use it by default. Near vertical views fall back to the character's facing for a stable plane.
- A **fixed plane** follows its explicit yaw, pitch and roll. Override the orientation in the **Sprites and depth** panel to inspect it.

Atlas direction and billboard orientation are independent. Perspective uses the actor-to-eye vector. Orthographic uses the parallel view direction. The animator quantizes camera-relative yaw to 4, 8, or 16 views. It updates angular hysteresis at fixed ticks, retains a valid previous view when looking directly overhead, and uses view zero for a new actor in that case. A one-direction clip can use the same art from all angles. [Directional mapping and animation format](SpriteAtlasFormat.md)

## Depth and transparency

Vulkan draws opaque 3D meshes first. Alpha-clipped world sprites then depth-test against the same attachment. Their surviving pixels can write depth, so a wall can cover part of a character and transparent texels leave the scene behind them visible. Blended world sprites are sorted far to near by quad-center camera depth. Default depth writes are disabled for blending, and the debug panel exposes both write and test controls. Screen-space sprites draw in input order after world geometry. The UI draws last at output resolution.

Center sorting gives predictable results for separated sprites. Intersecting transparent quads can still sort imperfectly. The material uses straight alpha. Authors can pad transparent edges with the nearest silhouette color when using linear filtering.

## Pixel presentation

Nearest-neighbor sampling is the default. Linear sampling clamps to each cell's half-texel bounds to prevent bleed from adjacent cells. The virtual canvas renders the scene into a configurable color and depth target, then composites it with nearest sampling. It can stretch to the window or preserve the aspect ratio with centered bars. Integer scaling applies when a whole-number scale fits and uses fractional fit on smaller windows. Screen-space snapping rounds unrotated quad bounds to logical pixels. World-space sprites retain smooth subpixel motion, including in perspective views.

Build in Debug and run `vulkan_sprites` to verify captured pixels from perspective and orthographic views, hard and soft alpha, overlapping sprites, and nearest and linear sampling. The on-screen guides show bounds, anchors, axes and facing over the scene, including parts hidden by geometry. Toggle the depth test to isolate a wall occlusion. [Test commands](Building.md)

The playable arena reuses these passes for its 16-view player and 8-view enemies. It uses decoded actor actions and a separate pose revision for teleports. Contact surfaces from the backend drive soft depth-tested decals. Use **Arena diagnostics** to inspect the actor bindings, contact shadows, and collision bounds. The framebuffer test samples shadowed pixels on the ground and a raised platform. [Arena guide](Arena.md)
