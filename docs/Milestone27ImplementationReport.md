# Milestone 27 — offline presentation authoring and analysis

November 24, 2026. Offline functionality and controlled qualifications are
implemented. Overall qualification is **PARTIAL**: complete Release attempt 1
passed 139/140 and retained a native disc/card read-child access violation with
unconfirmed cause. Complete Debug and bounded sequential repeats are recorded
in the [verification ledger](Milestone27Verification.md). Later passes do not
establish that this intermittent failure is corrected.

## Delivered behavior

F10 can capture the current assembled renderer input and its immutable typed
resource closure, queue private screenshots, display a saved-image preview,
attach a capture to the existing unified project and launch a separate inspector.
Capture work does not request a native frame or native save/load. Existing source
video boundaries, decoded/geometry/UI stages, timeline and interpolation are
retained. Native publication timestamps are unavailable and explicitly not
replaced by host capture time. Loaded profile fingerprints and current on-disk
file observations are distinct; an uploaded resource does not require its old
source file to remain present.

The standalone viewer uses the existing renderer, project/Vault/Session,
compatibility metrics, static glTF/PNG readers, and sprite-baker PNG encoder.
Its executable dependency table contains Windows/C++ runtime libraries, with no
ares/SameBoy dependency. Normal native fixture processes exit before isolated
viewer startup; no ROM, BIOS, native DLL or state is copied to that folder.

Captured meshes, indices, skin palette, material maps, static sprite pose,
camera, lights/atmosphere, UI/font/atlas/glyph data and current cinematic surface
have typed ownership and validated identities. Existing renderer primitives are
embedded using the exact definitions shared with normal GPU upload. Source
coordinate provenance and uncertain associations remain visible; no unseen
geometry, semantic entity, complete game world or native continuation is invented.

The inspector offers bounded hierarchy/geometry/material/source inspection,
world-camera focus/orbit/pan/zoom/perspective/ortho/reset/bookmarks, wireframe,
bounds, IDs, axes and captured presentation-camera frustum. Screen-space sprites
use pixel/atlas inspection rather than pretending that a world camera moves them.
Compatible authored PNG and bounded static glTF imports validate before active
resource publication. Material/grade/light/atmosphere edits and original capture
data are separate. Failed imports retain the previous presentation; scripted
qualification reports the rejection rather than success with an old image.

Existing M25 history, autosave/recovery, writer leases and saved authoring
revisions are reused. The same unified project can initialize an offline draft
from its attached capture while preserving other editor data. Unsaved project
switching is refused; close supports save/discard/cancel, and clean closes clear
the existing crash marker. Authoring revision restoration does not restore a
native state or advance gameplay.

Comparisons render captured and edited presentation at the same camera and
capture identity. A/B, side-by-side, adjustable split, overlay, difference and
zoom retain objective metrics and exact pixel/resource/profile/source identities.
Earlier results stay historical after edits. A fixed native-surface comparison
is distinguished from an offline world-camera comparison and cannot verify an
offline replacement. Metrics do not score art or certify gameplay.

Coverage counts explicit captured instances in selected inventories. Review,
replacement assignment, offline visual verification, intentional original,
unknown and missing are separate. Verification needs a current measured
comparison plus an explicit review; resource/draft changes make it historical.
Repeated observations are not silently deduplicated into semantic entities, and
no whole-game percentage is inferred. Usage inspection protects shared/current/
older/autosave/unknown/external dependencies, identifies missing/modified files
and unreferenced candidates, and never deletes an orphan. Its bounded report can
be saved as private project evidence.

Screenshots use original native pixels or actual Vulkan readback, unique atomic
PNG publication, explicit UI/guide policy, confirmation and preview. The PNG is
top-down RGBA8 with no added gamma/alpha conversion. Optional offline dimensions
through 4096 square are actually rendered; unsupported/clamped output is refused.
No emulator is resized or stepped and no image is presented as upscaled geometry.

## Format, integrity and private project closure

[Format and operator guide](SceneCaptures.md) documents schema 1, little-endian
typed resources, hash/offset/topology/source/complexity validation and budgets.
Native states, raw RAM, games/firmware, executable shaders/scripts and dynamic
media playback are not standard packet inputs. A static native surface alone
is explicitly partial presentation evidence, not a complete scene.

Private capture/replacement/screenshot/usage blobs use reserved project file
references so the existing revision/autosave/Save As graph protects them.
Package projection removes them and rejects public components depending on
private data. Both runtime staging and release packaging reject private paths,
capture extensions, capture magic under renamed files and private usage formats.
The separate explicit rights-reviewed capture export records a claim rather
than proving ownership; it is never automatic remaster-package inclusion.

## Executed evidence and retained failures

Pre-change complete baselines: Release 134/134 and Debug 134/134. Complete
application-free configuration: 27/27, with no emulator or movie-decoder library.
Sequential controlled capture campaign: 6/6, including real native fixtures and
owned 2D/2.5D/skinned-3D scenes, actual PNG/glTF import, malformed URI rejection,
same-camera Vulkan restoration, camera/replacement undo/redo, saved revisions,
recovery, two inventories with an additional observed instance, screenshots,
high-resolution output and balanced mesh/texture retirement. Detailed final
counts/times and source inventory are in the verification ledger and matrix.

Complete final C++ regressions: first Release **139/140** (601.04 seconds),
Debug **140/140** (1,392.36 seconds), and complete Release repeat **140/140**
(579.56 seconds), zero skips. Fixed-size disc repeats pass **4/5 Release** and
**3/3 Debug**. The separate, later release-boundary correction passes all
packaging/notices/scope tests in both configurations (**3/3** each), followed by
an actual local verified archive. The source inventory is **24 modified** and
**27 added** files relative to the preserved M26.5 checkpoint. The
[acceptance matrix](../compatibility/scene-capture-m27-acceptance.json) retains
79 verified and 3 partial mandatory requirements; critical A–E are verified and
F remains partial for persistent-progress availability. Available Debug Vulkan
validation runs; no recorded VUID/validation/synchronization diagnostics occur
in the complete suite output.

Existing lawful Mario 64 and Ridge Racer prefixes run 600 no-input native frames,
capture privately, exit, then reopen without original media. Both verified
prefixes are native-surface-only: no world geometry reconstruction is established.
One overlapping diagnostic campaign is retained and repeated sequentially.
Actual failures remain in the history, including initial C++/namespace issues,
invalid test UI provenance, in-process pointer identity mistaken for content
identity, instance indexing and a scripted rejection-status propagation defect.
These are integration/test findings; they are not relabeled emulator repairs.
Image comparisons remain byte-for-byte; no RAM masks or threshold relaxation is
introduced. The first unavailable compiler-tool lookup is also retained.
Later review also catches capture magic being rejected only after release
archive creation. Every input suffix is now screened before any output exists;
the old behavior's synthetic failure and fixed checks remain in evidence. A
disposable owned-project check verifies missing active replacement reporting,
previous-draft retention and restored blob integrity without touching user data.

The full source gate checks 82 reviewed integration/diagnostic files, 24 unchanged
SDK overlays, 3,633 unchanged ares files and 637 unchanged SameBoy files, plus
verbatim pinned cartridge metadata. No new upstream limitation is established
by M27. Existing M23.7 state restrictions and M26.5 partial PS1 visuals remain.

The complete Release failure occurred in the existing `disc_native_observation`
test, in an observation-off read child. Windows identifies the unchanged native
DLL and an access violation, without a source-level stack or confirmed cause.
It is not classified as an upstream hardware defect or attributed to the new
capture path without evidence. Previous-regression, general ares and disc/card
availability requirements remain PARTIAL in the acceptance matrix. Controlled
card/save passes and capture critical cases retain their narrower evidence.

Capture timing, process memory and balanced mesh/texture retirement are measured
in the ledger. Dedicated offline peak VRAM, including allocator/driver overhead,
is **unverified**; resource counts returning to baseline do not measure that peak.
Typed file/resource limits and transactional activation are tested, but no
unmeasured universal GPU-memory or performance guarantee is claimed. No licenses,
dependency versions or original fixture source were changed. The exact milestone
delta is listed in [the source inventory](Milestone27SourceInventory.md).

## Limits and Milestone 28 priorities

The [per-system matrix](SceneCaptureCapabilities.md) distinguishes controlled
fixtures, partial retail prefixes and systems without a new capture campaign.
Cross-driver pixel identity, physical input/OS hotkey interception, general retail
scene semantics and gameplay continuation are not inferred from these tests.
Only the current evaluated skin/sprite/media presentation is captured; full
skeletal editing, animation playback and dynamic audio/movie closure are outside
this static workflow. The GPU's existing cache can impose a lower transactional
limit than the file format while old and candidate resources coexist.

Prioritize M28 work within the established renderer/authoring roadmap:

1. Isolate the retained native disc/card child fault with controlled read-only
   observations and lifecycle evidence before calling complete regressions stable.
   Keep core behavior, pins, comparisons and existing state restrictions intact.
2. Larger-project editor usability, scene selection, source/asset filtering and
   more physical-input/accessibility coverage over the shared project model.
3. Broader lawful capture qualifications and stronger profile-specific source
   semantics, with explicit unknowns and no emulator repairs or invented worlds.
4. Asset/review workflows for rights-cleared reusable output, multi-scene review,
   additional validated formats and budget-aware comparison/capture operation.
5. Portable cross-device presentation/performance evidence, measured offline
   peak GPU allocation and clearer resource
   pressure diagnostics. Keep measured thresholds and private evidence intact.

Video recording, CRT effects and HDR monitor output require their own approved
scope. N64 and retail/disc PS1 production emulator states remain disabled; none
of these priorities authorizes changing a core, game, timing or dependency pin.
