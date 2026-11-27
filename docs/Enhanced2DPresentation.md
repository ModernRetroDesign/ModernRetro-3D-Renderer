# Enhanced 2D sprites and source-driven interfaces

Milestone 20 extends the existing scene, atlas, profile and Vulkan paths. It adds
no emulator core, source hook, game patch, font dependency or hardware behavior.
See the [measured report](Milestone20ImplementationReport.md) and
[55-criterion audit](Milestone20CompletionAudit.md) for tested configurations.

## Try the original demonstration

Build with the existing pinned ares SDK, then run
`ModernRetro3dRenderer --ui-demo`. **Left/right** move, **A** jumps,
**B** attacks and consumes source ammunition, and **Start** opens the native
menu. **Up/down** select; **A** chooses; **A/B** advance dialogue. Use the
existing controller bindings shown by the console controls. The new cartridge
is `assets/homebrew/interface.nes`; its complete original source is
`homebrew/ui-demo`. Existing demonstration cartridges are unchanged.

Choose a Signal Interface theme to compare 2×, 3×, 4×, 8×, arbitrary resolution,
16-logical-to-32-texture pixels, oversized actors and a hybrid 3D environment.
Original, replacement and side-by-side display remain available. The theme
changes presentation only; the original program owns movement, contact damage,
health, ammunition, enemy patrol, menu navigation and dialogue progression.

The exact original content digest and 64-byte source-owned publication at
CPU RAM 1024 select `mrr-ui20`. The decoder also checks the publication commit,
field ranges, native source frame and rendered OAM membership. Ordinary boot or
an inconsistent observation retains original presentation. The 32×32 visible
actors have **32×23 native collision bounds**; the renderer never substitutes
48×72 artwork bounds for those hitboxes.

## Independent sprite dimensions

Version 2 atlases and visual profiles accept `sizing`:

```json
{
  "sourceSize": [32, 32],
  "logicalSize": [32, 32],
  "visualSize": [48, 72],
  "unitsPerLogical": 0.0625,
  "pixelPivot": [64, 184],
  "overflow": true
}
```

Texture frame rectangles remain independent: the example uses 128×192 texture
pixels. `unitsPerLogical` converts authored dimensions into the existing scene
coordinates. Named anchors, normalized pivots, texture-pixel pivots, attachment
offsets, clip offsets and per-frame sizing support variable artwork. Mirroring
also mirrors the pivot and attachment offset. A pixel pivot can deliberately
leave transparent padding below the visible feet.

`overflow` defaults true. False explicitly crops the visual quad and UVs to the
logical box. Optional `clip` is a console-screen rectangle; it is never inherited
from hardware sprite dimensions. Frustum culling tests the complete visual quad.
Explicit layers are stable; ordinary zero-layer defaults retain existing order.
Depth testing, alpha modes and shadow options remain the existing sprite options.

Version 1 profiles and atlases keep their old behavior. New UI/sizing settings
require version 2. Unknown versions and invalid dimensions fail validation before
activation. Images remain bounded by existing texture and decoded-memory budgets.

## Composite replacement and source retention

`ObservedSpriteFrame` owns a copied public graphics observation plus explicit
object/member/provenance groups. The presentation adapter decodes source indices
through the existing graphics extraction interface and caches one GPU atlas.
Movement and visibility changes reuse that atlas; content changes rebuild it.
Missing, duplicate or overlapping membership cannot authorize source suppression.
An object without unambiguous source membership emits no extra replacement.

The original demonstration verifies each player's and boss's sixteen hardware
components, then substitutes one actor per group. An unrelated four-component
spark remains visible. This is **not automatic retail semantic grouping**.
The existing NES extractor lacks RGB palette publication; observed components
therefore use explicitly authored index colors. This is not native RGB recovery.
The complete native framebuffer always remains available unchanged.

The boss's contact pose is an authored visual reaction to the original damage
counter. Its native attack-animation phase is unavailable. No enemy AI or
collision decision is moved into the renderer.

## UI state, layout and fallback

`FrameState.ui` contains passive source elements with category, confidence,
provenance, visibility, selection, numeric value/maximum, exact text/message ID,
source frame, optional native region and transition phase. Stable screen regions
alone produce candidates, not verified HUD semantics. There is no frontend menu
or dialogue state machine and no fabricated game value.

The nested version 1 `ui` block in a version 2 visual profile declares virtual
resolution, scale/text scale, safe margins, window/world aspect, ordered fonts,
messages and bindings. Bindings support panels, images/portraits, value bars,
text, source-selected highlights, retained native regions and source transitions.
Coordinates are explicit source pixels, virtual UI units, physical pixels or
normalized safe-area units, with anchors, pivots, bounds, clipping and layers.
Text sizes follow their declared coordinate units; normalized layouts use virtual
font units. Nine-slice panels preserve frame UV boundaries. UI is composed at
physical resolution after the world, independently of low-resolution world
targets. Split view confines it to the replacement panel.

Only trusted same-frame source data can generate required replacement UI. A
verified separable native region can be retained or covered by an explicit opaque
cover. Covers do not imply arbitrary framebuffer layer separation. Missing
required values/text/fonts, stale state, ambiguous IDs, invalid ranges, unavailable
regions or unsupported shaping clear the replacement batch and preserve the
**complete native frame**. Optional bindings may be skipped only when original
presentation is already behind them. F12 and the layout preview report reasons.

## Fonts, filtering and accessibility

Original MIT bitmap fonts provide Latin letters, digits and punctuation, plus a
small second symbol font for exact fallback. UTF-8 validation, explicit glyph
metrics, authored kerning, wrapping, alignment, outlines, shadows, line spacing
and a bounded layout cache are supported. Missing glyphs stay observable. Complex
shaping/bidirectional scripts are unavailable and retain native presentation;
basic UTF-8 support is not a claim of comprehensive localization or shaping.

Nearest and linear filtering are selectable. Version 2 external image assets may
opt into `mipmaps: true` for one complete image. CPU mip generation uses linear
light, alpha-aware coverage and full odd-size footprints. Packed atlas frames
retain level zero to avoid neighbor bleeding; mipmaps on packed atlases are
rejected. Streaming updates reject mipmapped images instead of leaving stale
lower levels. Native frames and fonts retain their previous upload policy.

UI/text scales, safe margins, high contrast, color-vision-friendly bars, reduced
renderer-owned flashes and reduced bloom are presentation settings. They never
change source transitions or actor action. The renderer adds no camera shake;
`reducedShake` records that policy rather than claiming to remove source motion.

## Authoring and synchronization

Open **Enhanced 2D / UI** beside the existing theme selector. The profile
inspector shows source dimensions/identity, composite membership and evidence,
independent logical/visual sizes, pivots, attachment offsets, layers and clipping.
Artwork previews show logical bounds and the attachment pivot. The UI editor
selects source elements, panels, portraits, fonts, numeric/text modes, anchors,
bounds, nine-slice borders, clipping and accessibility settings. Its layout
preview uses the production UI compiler and actual source values, with four
aspect choices. Exercise game animation and camera scrolling through original
inputs. Membership evidence itself cannot be invented by a visual rule.

Use **Save a theme copy** and **Save and activate copy**. Staged validation and
atomic no-overwrite publication preserve the active profile on failure. Existing
required source keys survive instance edits. Per-frame sizing/clip sequences and
localized message tables are authored in atlas/profile JSON; no semantic text
inference or arbitrary artwork-import workflow is promised by the inspector.

UI source-frame/scene changes invalidate presentation caches. Reset recreates
source state, and visual profile switches retain native memory/frame state.
Existing event-ledger and effect reset tests remain in force. Current backend
interfaces expose **no save-state import/export**, so native state restore/rewind
equivalence and acceptance G remain unavailable. A renderer timeline reset is
tested separately and is not a substitute for emulator save-state equivalence.

Only original assets and source are allowlisted for release. Private game files,
firmware, captures, paths and generated profiles remain local. Nothing is uploaded.
