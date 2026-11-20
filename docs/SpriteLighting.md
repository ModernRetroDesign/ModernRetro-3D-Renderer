# Sprite lighting

Sprite styles support unlit, ambient, directional and emissive lighting. Unlit samples the atlas and tint. Ambient applies the configured scene ambient color. Directional uses the billboard's approximate plane normal and the scene's light list. Emissive adds visible radiance using a per-style strength. World sprites retain alpha cutoff, nearest or linear filtering, depth testing and their billboard orientation.

Directional sprite shading approximates a flat surface. Authored volumetric normals remain future work. Sprite emissive appearance is paired with separately authored scene lights when illumination of nearby scenery is desired.

Set `rendering.spriteLighting` and `rendering.spriteShadow` for profile defaults. A sprite appearance may override `spriteLighting`, `spriteShadow`, `proxyScale`, `proxyShape`, `shadowGround` and `shadowSize`. Blended sprites and blended meshes share depth sorting. Alpha-tested sprites keep depth writes. HUD sprites and original emulator pixels are drawn after replacement post-processing. [Shadow modes](ShadowRendering.md) · [Working hybrid theme](../profiles/visuals/arena-modern-hybrid.json)
