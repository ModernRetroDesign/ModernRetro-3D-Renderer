# Milestone 27 implementation plan

November 24, 2026. Recorded implementation plan; measured qualification remains
PARTIAL, with results in [the verification ledger](Milestone27Verification.md).
Planned interfaces are not acceptance evidence.
The verified 1,164-file M26.5 source checkpoint and private evidence are preserved
before implementation. Fresh sequential Release/Debug baselines are recorded
under private `test-results/milestone27`. No competing native/GPU test or build
is used as a quiet regression result.

## Scope and reuse

Changes are A (renderer/reconstruction/authoring/storage) or B (read existing
published presentation at the application boundary). No emulator-core edit,
dependency upgrade, serializer use, native timing/initialization change or game
patch is authorized. Existing N64 and retail/disc PS1 state restrictions and
partial PS1 disc visuals remain intact. A captured image is not a complete scene,
and a renderer packet cannot restore or resume native execution.

Reuse F10 reconstruction observations and provenance, existing `RenderScene`,
`Graphics3DFrame`, sprite/UI/character/environment/material presentation,
Vulkan resource ownership/readback, compatibility image metrics, registry asset
identities, and M25 `project::Session`/Vault/history/recovery. Preserve all existing
working paths and default original output. UI labels and manifests alone do not
constitute acceptance.

## Verified increments

1. Audit the required source seams and freeze baseline source/binaries. Execute
   complete existing suites and retain failures and prior generated reports.
2. Add a bounded, versioned, immutable `.mrrscene` presentation packet. It owns
   static scene data and content-addressed texture/mesh dependencies, including
   source/projection confidence and explicit incomplete categories. No native
   memory, original media, firmware, saves/cards or opaque native state enters
   the standard format. Validate every length/hash/reference before allocation
   or GPU activation; publication is atomic and never overwrites a capture.
3. Add renderer-owned resource snapshots and an emulator-independent loader.
   Serialize immutable CPU data on a cancellable worker; workers never invoke
   renderer/native APIs. Reopen in a fresh standalone viewer without game/BIOS
   arguments or emulator initialization. Retire GPU resources through existing
   renderer methods and preserve the previous valid scene on failure.
4. Extend the F10 workflow with offline hierarchy/provenance/material inspection,
   presentation-only camera navigation/bookmarks and non-destructive edits.
   Reuse M25 project editing/history/autosave/recovery; captured evidence remains
   immutable. Distinguish captured source camera from authored offline viewpoints.
5. Unify same-capture A/B, split/divider, side-by-side, overlay and difference
   comparisons. Retain exact camera/source/profile/resource identities and
   append historical results/notes. Pixel difference is not artistic quality.
6. Add scoped coverage/review and read-only usage graphs over existing IDs and
   project resources. Separate assignment, reviewed/offline verification,
   gameplay evidence, unknown and intentionally original. Never extrapolate a
   whole-game denominator or delete an orphan candidate automatically.
7. Add ordinary private PNG screenshot controls/hotkey/output/preview, reusing
   GPU readback and the existing PNG encoder. Source/native and rendered output
   are distinct modes. Screenshot requests do not advance native frames.
8. Execute original 2D/2.5D/3D/partial/conflicting fixtures, fresh-process capture
   reopen and project-edit/recovery/comparison/coverage/screenshot workflows.
   Use only existing lawful retail scenarios privately and preserve actual
   reconstruction limitations. Run complete final Release/Debug, Vulkan,
   emulator scope, progress/input/project/package/privacy and bounded resource
   tests. Record actual results and all 82 mandatory criteria plus tests A–F.

## Privacy and compatibility

Captures/screenshots are private local artifacts by default. Captures referenced
by projects must remain protected by the same immutable resource/history graph,
and default portable package projection must omit private capture payloads.
A distinct explicit rights review is required for distributable export; neither
a hash nor a user declaration proves ownership. Imported packets contain data,
never executable shaders/scripts or native-state capability changes.

Dynamic audio/video playback and unseen geometry are outside static scene
closure; record what is omitted. No video recorder, CRT simulation, HDR monitor
output, new console/core or universal retail-world qualification is implemented
as part of this milestone.
