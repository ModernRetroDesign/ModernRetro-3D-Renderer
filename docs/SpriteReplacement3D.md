# Directional sprites in the N64 world

`n64-sprites` replaces source IDs 6, 7 and 8 with the existing original directional robot atlas while retaining captured level and prop geometry. `n64-hybrid` replaces only player ID 6 with a sprite. Source IDs come from the exact ROM's independently checked semantic telemetry; only the corresponding original mesh instances are suppressed. Switching back to `n64-original-geometry` restores them on the same running emulator.

The existing atlas/presentation system supports 4, 8 or 16 views, camera-relative direction, yaw, hysteresis, animation tracks, upright/screen/fixed billboards, depth occlusion and cutout/alpha styles. The N64 demo reuses the 16-view player and directional patrol definitions. ROM action telemetry drives idle, walk, jump, fall, attack, hurt and death. Foot placement offsets the cube-centered source pose to its feet; support-surface telemetry controls contact shadow height.

The sprite theme uses contact shadows and directional lighting; the hybrid theme uses the existing proxy-shadow path. The shared graphics panel exposes modern environmental lighting and renderer diagnostics. Alternative presentation cameras change view-relative sprite direction without changing original game position/yaw. Geometry behind/in front of sprites uses the normal world depth buffer.

The game continues to own X/Y/Z position, jump integration, solid collision, enemy patrol/combat, pickups and health. Sprites do not provide replacement physics. No host-side N64 gameplay simulation is added. Missing atlas/rule support preserves original geometry through the profile fallback. [Atlas format](SpriteAtlasFormat.md) · [Sprite lighting](SpriteLighting.md) · [Mesh suppression](MeshReplacement.md)
