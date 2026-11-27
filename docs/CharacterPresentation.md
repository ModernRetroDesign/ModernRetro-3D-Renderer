# Character presentation and skeletal sprite baking

Milestone 18 extends the existing mesh, sprite, profile, replacement and F10
reconstruction systems. An emulator object keeps its identity, world transform,
collision, AI and combat. A profile chooses its presentation. Character code
receives copied `FrameState` snapshots and has no emulator interface.

## Import and coordinate conventions

`character::readSkeletalGltf(bytes, loadBuffer)` reads glTF 2.0 or GLB. The caller
confines external buffers, records dependencies and owns asset lifetime.
`ProfileManager` provides that confinement, including canonical link checks and
buffer-change detection. Immutable assets are reused after checking source and
buffer fingerprints. The earlier static `readGltfMesh` API remains available.

Supported features are node trees, positive TRS and decomposable node matrices,
one scene/skin, a skeleton root, joint indices, normalized weights, inverse binds,
multiple triangle primitives, PBR factor materials, and translation/rotation/scale
channels with LINEAR or STEP interpolation. FLOAT weights and normalized U8/U16
weights are accepted; joint indices are U8/U16. Near-unit weight sums (within .02)
are normalized; negative, zero-sum, nonfinite or otherwise malformed influences
are rejected. All joint indices, including unused influences, must be in range.

The model uses glTF's right-handed, Y-up coordinates, column-major matrices and
column vectors. There is no implicit axis reflection. Joint globals multiply
inverse binds to produce asset-space skin matrices. The decoded object's existing
Y-X-Z world rotation, position and authored scale are applied afterwards.

Limits: four influences, 128 joints, 256 nodes, 32 primitives, 8,192 total vertices,
24,576 indices per primitive, 64 clips, 4,096 keys per channel and 131,072 keys per
asset. JSON has a 2 MiB bounded parser; a GLB/file is at most 8 MiB, each external
buffer at most 4 MiB and combined buffers at most 8 MiB. Decoded profile resources
also have the existing aggregate budget. Duplicate names/parents, cycles,
invalid roots, singular inverse binds and overflowing transforms fail explicitly.

Morphs, sparse accessors, CUBICSPLINE, negative scales/reflections/shear, additional
influence sets, multiple skins, instanced skinned mesh nodes, rigid primitives
inside a skeletal asset, embedded textures and glTF extensions are unsupported.
Import reports these limits. Texture maps can use the existing visual material
profile interface. Separate static mesh assets remain supported.

## Playback, synchronization and roots

`Character.hpp` defines the model, pose, quaternion sampler, controller, retarget
rules, attachments and event ledger. `sample`, `blend`, `globals`, `skinPalette`
and `skinCpu` are usable without Vulkan. Rotations use shortest-path quaternion
interpolation. Translation and scale interpolate linearly. The CPU and GPU use
the same four-influence linear blend and guarded inverse-transpose normals.

`Controller::update` consumes a source frame and simulation clock. A stable state
does not restart its clip. Requests support rate, offset, looping, one-shot
completion edges, immediate transitions, crossfade duration, interruption from the
currently blended pose and priority. A lower-priority request can wait for a
one-shot; profiles should choose priorities appropriate to their source states.
Diagnostics expose current/previous clip, local seconds, phase, blend weight,
completion, transition reason and removed root translation. Repeated rendering
does not advance playback. Rewind/reset clears presentation history.

Verified decoded animation/profile state wins. Reviewed inferred graphics or
velocity rules are used only when `reviewedInference` is enabled; otherwise the
declared fallback clip is used. Track confidence is separate from the selected
clip. `observedClock` is used only with verified animation evidence. When a game
supplies a state without phase, playback uses the snapshot clock and says so.
The original N64/PS1 fixtures provide verified state, not observed clip phase.

Root translation at the skin's skeleton root is removed by default. A profile may
retain a bounded local offset (maximum two asset units) and choose whether to
retain root rotation. This never updates decoded transforms or emulator memory.
Assets whose locomotion root is elsewhere need a suitably authored skeleton root;
this is not automatic motion decomposition of arbitrary rigs. Native feet anchoring
uses the decoded bounds minimum. The visible root and feet are checked against
those source anchors in native acceptance.

Character timelines and a bounded warm resource cache survive compatible profile
switches, including original/skeletal/sprite views. Sprite representations use the
same controller's normalized phase and loop state. Source changes, rewind and
explicit reset clear tracks; deactivation releases cached resources. The existing
renderer waits before releasing resources; palette writes occur after its frame
fence. Models and clips are not reuploaded each frame.

## Profiles

The strict v1 visual schema adds asset kind `skeletal` and optional `character`
settings to a mesh or sprite appearance. Old profiles retain their behavior.

```json
{
  "kind": "mesh",
  "asset": "rig",
  "anchor": "native-feet",
  "scale": [0.7, 0.7, 0.7],
  "character": {
    "rig": "rig",
    "fallback": "idle",
    "root": {"maximumTranslation": 0, "rotation": true},
    "states": {
      "idle": {"clip": "idle", "loop": true},
      "walk": {"clip": "walk", "fade": 0.15},
      "attack": {"clip": "attack", "loop": false, "priority": 4, "fade": 0.04}
    },
    "attachments": [
      {"asset": "weapon", "joint": "hand", "scale": [0.12, 0.35, 0.12],
       "states": ["walk", "attack"]},
      {"asset": "flash", "joint": "hand", "event": "melee", "duration": 0.2}
    ]
  }
}
```

Declare `rig` as `{"id":"rig","kind":"skeletal","file":"assets/characters/robot.glb"}`.
The mesh appearance asset must equal its rig. A sprite appearance instead names
an atlas/actor and retains the same `character` settings. Existing aliases map
source animation names to available sprite clips. The packaged `arena-skeletal`,
`arena-baked`, `arena-retarget`, `n64-skeletal`, `n64-baked`, `n64-retarget`,
`ps1-skeletal`, `ps1-baked` and `ps1-retarget` profiles are complete original examples.

Character rules must select/require `instance` and cannot target terrain or global
defaults. Character replacement requires a unique, nonzero instance and **verified**
instance capability. Missing pose/assets or ambiguous/unverified identity retain
source graphics. Suppression acts on source instance IDs, preserving unrelated
objects even when they share textures or materials. Attachment meshes/sprites
carry the character's source ID; they are presentation components, not new
gameplay entities. Existing static/material/original replacement paths are reused.

## Rule-based retargeting

Set `retargetSource` to a second skeletal asset and supply `retarget.joints`:

```json
{
  "retargetSource": "source-rig",
  "retarget": {
    "scaleByBoneLength": true,
    "aliases": {"LeftHand": "hand"},
    "joints": [
      {"source":"root","target":"root"},
      {"source":"hips","target":"hips"},
      {"source":"arm","target":"arm","orientation":[0,0,0,1]},
      {"source":"hand","target":"hand","translationScale":1},
      {"source":"legL","target":"legL"},
      {"source":"legR","target":"legR"}
    ]
  }
}
```

The evaluator transfers local rotation deltas relative to source rest rotations,
applies orientation corrections, aligns target rest rotations and scales relative
translation by the explicit factor and optional bone-length ratio. Unmapped joints
retain target rest pose. Missing required joints, duplicate/conflicting maps,
incompatible mapped parents, unreasonable scaling and invalid transforms report
errors. Optional missing joints can remain unmapped. This supports compatible
humanoids/simple creatures; it supplies neither IK nor automatic topology repair.
`arena-retarget` demonstrates the original robot driving a second, proportionally
different rig.

## Attachments and visual events

Attachments name a joint and local translation/quaternion/positive scale. Their
matrix follows the evaluated pose and the same character world transform.
Optional state sets control visibility; optional existing gameplay event names
control a bounded display duration. Static mesh and atlas-frame components are
supported. Atlas attachments currently use frame zero; the character body has
full directional animation. Missing runtime references emit no component; profile
validation reports missing assets/joints before activation.

Verified melee IDs also distinguish repeated accepted attacks while a visual
one-shot is still playing. Higher-priority attack clips may finish after the
source's brief hit flag; the sprite body follows the same current clip and phase.
Raw source/current-clip differences from these explicit holds are reported
separately from source-state confidence. The ledger deduplicates nonzero source event IDs across representation changes
and repeated observations, with a 4,096-frame history. Rewind, scene change or
reset clears it. Events do not initiate attacks or alter inventory. Equipment
semantics beyond available source states/events remain unavailable. The original
weapon and melee flash are cosmetic mappings, not an invented equipped-item state.

## Vulkan skinning and bounds

Weighted meshes upload once through the existing mesh API. `MeshInstance::skin`
shares an immutable palette across primitives of one instance. The advanced
pipeline reads four joint indices/weights and a palette storage buffer; visible
and shadow vertices use the same evaluator. Static weights select the unchanged
static transform. Singular blended normals have a finite fallback on both paths.

The existing per-frame fence protects descriptor/palette reuse. Capacity is 65,536
matrices (4 MiB), 8,192 draws, 128 joints per instance and the existing 64 uploaded
mesh resources. A 16-resource character warm cache avoids repeated upload during
compatible switches; eviction/deactivation follows existing safe release rules.
Bounds conservatively combine transformed per-joint influence bounds, avoiding
bind-pose-only culling. The existing render timings expose preparation, opaque,
transparent, shadow and post costs; a vertex-only GPU skin timer is unavailable.

## Directional baking and export

`skeletalModel` adapts an immutable rig to the existing `BakingModel`. Baking
evaluates the CPU skeleton at every requested source time before framing and
rasterization. Explicit counts, FPS, keyframe-aligned samples, start/end ranges,
loop and one-shot clips are supported. Every selected sample participates in the
shared bounds. No walk/attack/jump animation is invented for an asset lacking it.
Skeletal framing and pivots preserve the asset origin across all camera bins,
including asymmetric rigs; they do not recenter the body on each silhouette.
glTF does not supply looping intent; choose each clip's loop checkbox in the
baker. The original demonstration explicitly supplies its known loop/one-shot
settings instead of inferring them for user assets.

`BakeSettings` selects 4/8/16 directions, initial angle, elevation, resolution,
padding, margin, lighting, shading bands and pixel options. The orthographic camera
uses one scale and feet pivot across all selected clips/views. A bounded grid packs
up to 1,024 frames into a maximum 1,024-square atlas. Metadata records rectangles,
clip/direction, source sample time, duration, padding and visible alpha bounds.
The native atlas records `directionOffsetDegrees`, so nonzero starting angles
retain correct runtime camera selection. Character sprites inherit the same
source X/Y scale and profile scale as their skeletal body.

8-bit-inspired, 16-bit-inspired, 32-bit-inspired and HD presets configure the
existing pixel processor. Options include quantization, custom palette, ordered
dither, alpha threshold, isolated-edge cleanup, outline, shading bands and nearest
upscale. Outline runs before final quantization, and later cleanup/upscale adds no
colors. Custom palettes constrain every visible output pixel. Transparency is
separate. Technical presets do not promise hand-drawn stylistic equivalence.

`exportSprites` writes PNG, TGA, RGBA, native atlas JSON and detailed metadata as a
rollback-protected local operation. PNG uses an original deterministic uncompressed
encoder with CRC/Adler checksums; no image/animation library was added. Runtime
reimport uses the established JSON plus RGBA path. PNG is an interchange artifact.
Reproducibility tests decode PNG and compare it exactly to RGBA, then regenerate
all outputs byte for byte. A worker-owned four-entry cache keys source geometry,
rig/clip identity, root settings, sampling, camera, palette and processing options.

The skeletal baker currently accepts opaque vertex/factor colors. Textured or
transparent skeletal baking reports unsupported input; it does not drop those
materials silently. The existing static/mesh-pose textured baker remains available.

## Authoring and original demonstrations

F10's **Character** tab selects loaded rigs/clips, shows the skeleton hierarchy and
joint markers, previews playback/rate/offset/root limits, reports live source
confidence and transitions, and edits validated character JSON. The editor covers
state/clip/rate/fade/priority rules, retarget maps/aliases/rest corrections and
attachment offsets/state/event visibility. Save validates references and activates
a new private draft; existing IDs/files are preserved.

The character preview uses the main scene viewport. At high display scaling in a
short window, scroll the F10 controls and move or hide the window to inspect the
scene. A separate offscreen preview and improved compact layout remain future work.

Send a loaded rig to **Sprite Baker**, or load a user-selected glTF/GLB there.
Choose clips/count/FPS/range/keyframes, 4/8/16 views, pixel style, palette, framing
and padding. Preview/export uses the existing worker and atlas viewer. Imported
user assets start with unverified authorship/license rather than inheriting the
original robot's MIT declaration. Existing atlas/manual replacement workflows can
replace or correct generated artwork.

```text
mkdir out/character-bakes
mrr_character_bake --original-demo profiles/assets/characters out/character-bakes
ModernRetro3dRenderer --character-smoke n64
ModernRetro3dRenderer --character-smoke ps1
ModernRetro3dRenderer --console-demo n64
```

Select the skeletal/baked profiles in the running original N64/PS1 demo to retain
its environment, camera, X/Y/Z motion and gameplay. Headless, GPU and native results
are recorded in [the implementation report](Milestone18ImplementationReport.md).

## Privacy, licensing and evidence limits

All distributed models, rigs, clips, flash geometry and baked sprites here are
original MIT fixtures. `tools/generate_character_fixture.py` regenerates the two
rigs without commercial data or proprietary tools. Existing licenses, runtime
notices, dependency versions and emulator binaries remain unchanged. The release
manifest lists the original fixtures explicitly; generated/private user assets,
profiles, ROMs, firmware and captures are excluded. Community exchange adds only
validated glTF/GLB/buffer dependency closure, with per-asset rights declarations,
existing quarantine, size/path/link limits and explicit publication decisions.

Original fixture acceptance is not commercial-character qualification. The
existing selected SMB coordinates/scene selector and Ridge Racer title-model
profiles do not provide verified retail character/clip semantics. Their exact
regression results remain separate from unavailable commercial skeletal mapping.
Frozen presentation RAM/video equality is not save-state equivalence or proof for
arbitrary games, inputs, emulator configurations or initialization.
