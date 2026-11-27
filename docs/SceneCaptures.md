# Scene captures and private screenshots

Milestone 27, November 24, 2026. Captured presentation workflows are implemented;
overall regression qualification remains PARTIAL. See the
[acceptance matrix](../compatibility/scene-capture-m27-acceptance.json) and
[verification ledger](Milestone27Verification.md) for measured scopes and retained
failures. Interface availability alone does not establish a complete
reconstruction or restored gameplay.

## Capture and reopen

Load a supported game normally. Open F10, then **Presentation capture** and
**Scene Capture / screenshots**. Choose a private output folder and capture
the current assembled renderer presentation. A single cancellable worker writes
its immutable closure. Native execution, RAM, save states, game scripts, media
and firmware are not inputs to the writer. The recorded native/video/UI frame
boundaries can differ; the manifest retains those stages instead of inventing
one atomic console frame. The viewport is the renderer extent at snapshot time,
not a forced native frame or an assurance about a preceding swapchain image.

**Open saved scene in Captured Scene Viewer** starts `mrr_scene_viewer.exe`, a separate
renderer/project program with no ares or SameBoy target. It requires the capture
and ordinary application runtime dependencies, not the original ROM, BIOS, card,
save or native state. Alternatively:

```text
mrr_scene_viewer --capture private-scene.mrrscene --project new-project-folder
mrr_scene_viewer --project existing-project-folder
```

Create into a new project folder; existing projects are opened explicitly. An
incomplete, modified, unsupported or oversized dependency closure is rejected
before GPU activation. A failed replacement retains the previous active
presentation. Old captures and failed/cancelled staging evidence are retained.

## Inspect and author

Inspect capture-local meshes, sprites/backgrounds, material/texture references,
UVs/normals/skin weights, static pose, source IDs, replacement associations and
provenance. Unknown source semantics remain unknown. Captured source camera
evidence is immutable; the captured presentation camera has perspective/ortho,
eye/target controls, orbit, pan, zoom, reset and bookmarks. Navigation cannot
reveal geometry absent from the capture. Wireframe/bounds/axes/instance labels
and the captured presentation-camera frustum are inspection overlays, not native
world observations. Early experimental v1 captures with symbolic primitives and
global instance counters still open; their sealed kind/row order identifies the
instances. Newly written captures embed the exact shared renderer primitive
geometry as well as custom meshes.

Apply a compatible local PNG to a shared captured texture, or the existing
bounded static glTF reader to a selected mesh. External buffer paths are confined
and captured by identity. Shared texture changes affect all presentation uses;
the original native framebuffer/comparison panel stays original even when a
material originally shared its texture handle. Static glTF replacement does
not infer a skeleton or transplant game animation. Material, grade, lighting,
sky/cloud/wind/fog previews remain presentation only. Shader/script/native-state
payloads are not imported. Invalid values or unsupported resources do not become
active. Original capture files are never edited in place.

The project uses Milestone 25's `project::Session`, Vault, undo/redo, manual save,
autosave policy, crash markers and recovery candidates. Capture, replacement and
screenshot blobs are named under reserved `private/offline/` project keys, so
manual history, autosaves and Save As protect their dependencies. **Attach capture
to current unified project** checks the exact content/backend identity before
adding it to the existing project. Closing/reopening a captured-scene project preserves
its scene draft, resource revisions, reviews, bookmarks and comparisons.

## Comparison, coverage and asset usage

Render captured and edited presentation using the same captured-scene camera and source
capture. Inspect A/B, side-by-side, adjustable split, overlay and difference;
zoom the comparison canvas or frame a selected instance. Results retain capture
file/resource/profile identities, source frame/timeline, camera, exact pixel
digests, dimensions and the existing objective image metrics. They are not an
artistic-quality or gameplay score. Old resource/draft revisions remain historical.
A native-framebuffer comparison is labeled fixed source camera and cannot verify
a captured-scene replacement.

Reviews distinguish observed, unknown, reviewed, replaced, intentionally original,
missing and reviewed **captured-scene** verification. Assignment does not grant verified
status. Captured-scene verification needs a current measured comparison and an explicit
visual-review note; changing the draft/resources makes that verification
historical. It never grants gameplay verification. Add further captures to the
explicit inventory. Its denominator counts captured instances in those selected
inventories, including repeated instances in separate captures; it is not a
semantic entity count or a percentage of a game world.

Usage inspection includes current/older immutable revisions, autosave/history
dependencies, shared texture uses, missing/modified files and local unreferenced
candidates. Unknown/external/package references stay conservatively protected.
No orphan deletion operation exists. The bounded scan reports incomplete results
rather than declaring a resource safe to delete.

## Screenshots and privacy

Print Screen and ordinary buttons use the same queued between-render action.
Native output uses the captured original RGBA surface at its original dimensions;
it is not a resampled reconstruction. Rendered screenshots use actual Vulkan
readback. Choose presented UI and optional inspection guides explicitly; the
authoring windows are excluded from ordinary scene images. Native game HUD is
part of the original framebuffer and is not selectively removed. Output is a
unique, lossless, top-down RGBA8 PNG with no extra gamma/alpha conversion, with
confirmation and a bounded last-image preview.

Captured output can request dimensions through 4096 by 4096. The standalone viewer
temporarily renders at that actual window target, restores the previous size,
and refuses unsupported/clamped dimensions; it does not upscale an image or
resize/step an emulator. A different aspect ratio is a different presentation
viewport, not proof of native-camera equivalence. Video recording, dynamic movie
playback/audio closure, CRT shaders and HDR monitor output are not M27 features.

Captures may contain copyrighted or private game-derived pixels, geometry and
text. They remain local/private by default and are omitted from remaster package
projection and release archives. A public component that depends on private scene
data is rejected. Ordinary package export never upgrades an unreviewed capture
to distributable content. The separate `exportReviewed` interface requires
explicit creator/source/license/attribution and redistribution review; that claim
is recorded, not treated as independent copyright proof. Nothing is uploaded.

N64 and retail/disc PS1 production emulator save/load remain disabled. These
presentation files cannot resume gameplay and do not change cartridge saves,
memory cards, disc changing, native timing or the M23.7/M26.5 compatibility gates.

## Format and limits

Single-file `.mrrscene`, schema 1 / renderer feature `mrr-static-presentation-1`:
8-byte `MRRSCN1\n` magic, little-endian uint64 manifest size, canonical UTF-8 JSON,
then contiguous resource bytes. Manifest and each resource have SHA-256 identity;
identity proves integrity, not trust or rights. `rgba8` records width/height,
mipmap intent and sRGB/data interpretation. `mesh-le-v1` explicitly stores
float32 position/normal/UV/color/weights, uint32 joints and uint16 indices; no
native C++ structure layout or opaque pointers are serialized. Resources have
checked lengths/offsets, no overlaps or trailing payloads, and typed references.
Static UI/font/atlas/glyph data and current cinematic textures may be included;
external atlas filesystem paths, playback streams, RAM and native states are not.

Default budgets: 256 MiB file/resource closure, 64 MiB/resource, 16 MiB manifest,
256 resources, 8,192 instances, 4,096-pixel texture dimension, 8,192 vertices /
24,576 indices per mesh and 128 pose joints. Hard configurable bounds are finite;
the GPU's existing 128-texture/64-mesh cache may impose a lower transactional
limit while old and candidate resources coexist. Metadata depth/node/string,
geometry, dimensions, topology, finite ranges, versions, source associations and
closure are validated before upload. Compression is not accepted, so compressed
expansion is unavailable. Output is atomic and never overwrites a capture/PNG.
Cancellation and rejected input retain originals and private staging evidence.

CPU texture retention is bounded at 128 MiB; streaming pixels are copied from the
existing owned pending buffer only when captured. Mesh observation copies the
existing immutable host upload buffer. One immutable worker job is permitted at
a time. No GPU or emulator method is called by the file worker. Captured-scene drafts
cache one validated resource set/presentation; comparison history and scans have
explicit bounds. Native authority and GPU validation results are reported by
tested configuration, not inferred from a file's ability to load.
