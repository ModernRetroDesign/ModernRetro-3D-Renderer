# Profile authoring

Profiles are local JSON files. A system describes the source and decoder capabilities. A game interprets IDs, terrain categories, and animation labels published by the decoder. A visual profile chooses what to render from that interpretation. The backend owns the simulation.

## Try the sample profiles

Select a theme from the **Theme** menu in the arena.

| Theme | Presentation |
| --- | --- |
| Arena · Original Meshes | Procedural characters and the original arena scenery |
| Arena · Retro Sprites | Directional sprite replacements, orthographic follow camera, nearest filtering, and a 320×200 virtual target |
| Arena · Industrial Hybrid | Sprite and mesh characters, GPU-sampled wall cladding, and local beveled barricade meshes |

Press **F2**, **F3**, or **F4** to access the platformer themes. The menu shows profiles compatible with the running demo. **Inspect profiles** lists the discovered files and displays source keys, evidence, asset warnings, mapping conflicts, and the rule controlling the inspected object or terrain element.

To create a theme, copy a JSON file into `visuals/` and give it a new `id` and `name`. You can also use the inspector to save a copy with a background color and a sprite or mesh override for a verified instance. **Save and activate copy** previews the validated copy in the running demo.

```powershell
ModernRetro3dRenderer.exe --profiles E:/mrr-profiles
ModernRetro3dRenderer.exe --validate-profile profiles/visuals/arena-hybrid.json
mrr_profile_check.exe --validate-profile E:/mrr-profiles/visuals/my-theme.json --profiles E:/mrr-profiles
```

The app defaults to `profiles/` beside the executable. A profile root contains `systems/`, `games/`, `visuals/`, and any asset subdirectories. The validator infers the root from this layout. It returns 0 for valid input, 1 for invalid input, and 2 for incorrect syntax. Missing assets handled by the selected fallback produce warnings. The standalone validator builds with `MRR_BUILD_APP=OFF`.

## Schema and references

Every profile has `type`, integer `version`, `id`, and `name`. Version 1 uses [JSON Schema Draft 2020-12](https://json-schema.org/draft/2020-12/schema). The embedded validator implements the schema vocabulary used here: `type`, `const`, `enum`, `properties`, `required`, `additionalProperties`, `items`, item and length limits, `uniqueItems`, the shipped `pattern` expressions, numeric bounds, and local `$ref`. Semantic checks cover references, compatibility and asset data. Version dispatch rejects unsupported versions and provides a defined entry point for future migrations.

| Type | Fields |
| --- | --- |
| [System](../profiles/schemas/system-profile.schema.json) | Backend ID, native dimensions and rate, coordinates, named capability evidence, optional read-only memory region descriptions and rendering defaults |
| [Game](../profiles/schemas/game-profile.schema.json) | System and compatibility version, backend and content IDs, plane or volume geometry, coordinate transform, scene label, object and animation interpretation, terrain and decoded tile aliases, and camera availability |
| [Visual](../profiles/schemas/visual-profile.schema.json) | Game and system IDs, rendering and camera settings, pixels, assets, materials, replacement rules, background layers, defaults, fallback and event effects |

A visual references a game which references a system. Typed references prevent cycles. IDs are unique throughout the root. The game's backend list must contain the system backend, and the visual's system must match the game's system. Activation checks the running backend and content against the game profile. The mock backends publish decoded snapshots directly.

The Game Boy session uses `romHashes` to select a game profile for the exact loaded bytes. The optional `decoder` object names a compiled decoder and declares its region, offset, byte count and layout version. `defaultVisual` selects the initial theme after identification. An explicit `--game-profile ID` still checks the ROM hash, hardware family, backend, and decoder contract. Unmatched content uses the original framebuffer. [Game state decoding](GameStateDecoding.md)

## Select a source

A system documents each source key as `verified`, `inferred`, or `unsupported`. A particular frame can also report `missing` or `invalid`. For example, duplicate decoded object IDs invalidate exact instance matching. Arena terrain categories and the static scene name come from authored interpretation of the mock layout. When a decoder exposes sprite data, the sprite key takes the form `atlas:cell` and the texture key is its atlas identifier. Combine that identifier with other keys when objects share it.

Use `requires` for capabilities a rule needs without specifying their values. Every selector implies its own capability requirement. Rules run in this order.

1. `instance` with a stable `instance` selector.
2. `scene` with a `scene` selector.
3. `game` inside the visual's referenced game.
4. `system` inside the associated system.
5. The visual's `defaults` appearance, followed by the configured fallback when no applicable appearance is available.

Within each scope, higher integer `priority` wins. Equal-priority matches use ascending rule ID. The validator rejects duplicate IDs and identical selectors with identical source requirements. Potential overlaps produce warnings.

```json
{
  "id": "courtyard-barrier",
  "scope": "scene",
  "match": { "scene": "courtyard", "tile": "barrier" },
  "appearance": {
    "kind": "mesh",
    "asset": "armor",
    "material": "access",
    "scale": [1.07, 1.0, 1.07],
    "offset": [0, 0, 0]
  }
}
```

A game can give decoded tile IDs names, groups, and layers. The arena maps collision bounds to terrain categories for visual lookup. Replacement transforms, visibility, and texture repeat leave collision bounds intact. `variant` labels the selected artwork in diagnostics. Use selectors and priorities to choose variants. A decoder can supply tilemaps and cell dimensions for depth-aware tile replacement. The mock platformer supplies object platforms.

The Signal Yard game profile binds `nes-ntsc`, `ares`, an exact ROM SHA-256 and decoder `mrr-signal-yard` version 1. Its map names the committed level's floor, deck, stars and beacons. Game-level `coordinates.scale` and `coordinates.offset` adjust the reconstructed presentation. The three sample themes share the same source scene and select distinct sprite, mesh, projection and material rules. The NES fallback displays original video when there is no matching game or a default visual cannot activate. [Signal Yard profile](../profiles/games/signal-yard.json) · [NES graphics and coordinates](NESGraphicsExtraction.md)

The four Signal Relay profiles use the same version 1 schemas. Each binds one system ID, the ares backend, the exact cartridge SHA-256 and `mrr-signal-relay` decoder version 1. Decoder memory is the 36-byte window at offset $100 in that system's physical `cpu-ram` region. The decoder checks model-specific graphics, required memory and the published state before the replacement can draw. The system profile's capability keys describe selectors for theme rules. The graphics inspector and machine-readable compatibility registry track hardware coverage separately. [Genesis game profile](../profiles/games/signal-relay-md.json) · [Telemetry](HomebrewTesting.md) · [Compatibility registry](../profiles/compatibility.json)

## Use local assets

- **Sprite atlas**. Select packaged `demo-robots` through `builtin` or supply a local atlas JSON file using the [sprite atlas format](SpriteAtlasFormat.md). External atlases reference an uncompressed `.rgba` image beside the atlas metadata. Each actor definition holds its pivot, size, frames, directional tracks, and clips. A rule can choose billboard, filter, blend, cutout threshold, tint, simple lighting, animation rate, and direction count. In `aliases`, map the game animation key in `from` to an atlas clip in `to`.
- **Static mesh**. Select built-in `box` or `crystal` geometry, or reference a local `.mesh.json` file. The file has `version: 1`, `vertices` in `[x,y,z,nx,ny,nz,u,v]` order, and zero-based triangle `indices`. Positions use right-handed Y-up coordinates. Meshes inherit the source pose before applying rule transforms. See the [barricade sample](../profiles/assets/barricade.mesh.json).
- **Material and texture**. A material override preserves current geometry and can supply color, pattern, emission, and a sampled albedo texture. Texture assets declare `dimensions`. Both texture and external atlas pixel data use tightly packed row-major sRGB RGBA8 bytes, top row first. Sprite alpha is straight. `repeat: [u,v]` repeats UVs on meshes.
- **Background**. Set `rendering.background` for a clear color or supply `backgroundLayers` with texture IDs, normalized origin and size, integer depth, tint and optional horizontal parallax. Lower depths draw first. The layers render before scene geometry.
- **Effects**. Map existing arena event types to the billboard flash or burst using `effects`. Set duration, size, color or enabled state. Stable event IDs prevent duplicate effects when a simulation frame is presented more than once.

Asset paths are relative to the configured root. The loader rejects root escapes, executable formats, scripts, and remote paths. JSON files are limited to 512 KiB with bounded nesting and node counts. Textures are at most 1024×1024 with an exact byte count. Mesh attributes, indices and topology are checked before upload. Skeletal animation, attachments, standard model importers, palette remapping and advanced particles remain future work.

## Rendering, fallback, and reload

Optional Milestone 8 `graphics`, `lights` and `environment` fields configure the advanced forward renderer. Materials add metallic, roughness, occlusion, normal scale, emissive color, opacity, alpha mode, double-sided behavior, UV transforms and normal/ORM/emissive maps. Data texture assets declare `colorSpace: "linear"`. Sprite defaults and appearance rules configure lighting and proxy geometry. Static single-primitive `.gltf` assets import the supported geometry and material-factor subset. [PBR scope](PBRMaterials.md) · [Precedence and example](GraphicsPresets.md)

See [Rendering modes](RenderingModes.md) for mode and source combinations. `characters` selects sprites, meshes or mixed. `world` selects original scenery, mapped terrain or hidden scenery. Per-object overrides in the arena panel take priority over theme character rules. The camera profile sets mode, projection, follow target and offset, distance, lens, orbit angles and limits, and smoothing. Decoded camera mode requires a game that publishes a camera. Camera-relative arena input uses a separate input camera when a theme is active.

Use `original` to keep the baseline representation, `genericMesh` or `genericSprite` for a placeholder, or `hide` to omit the visual. `reject` cancels activation if an authored asset cannot be prepared. Sources without a promised replacement retain their baseline under `reject`. A malformed profile, broken reference, or GPU preparation failure cancels activation under every fallback policy.

Edit a local file, then press **F6** or **Reload profiles**. The app checks the active profile's dependency contents periodically and shows a change notice. It stages assets at a frame boundary, reuses unchanged uploads shared with the running theme, and releases unused handles after Vulkan synchronization. A failed activation or reload preserves the working presentation. Copy saves use hard-link publication on filesystems that support it, such as NTFS, to avoid overwriting an existing profile.
