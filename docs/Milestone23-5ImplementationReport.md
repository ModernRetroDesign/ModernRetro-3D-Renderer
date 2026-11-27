# Milestone 23.5 implementation and measured limits

The native state feature is implemented through existing pinned public APIs.
Quick Save/Load, private numbered slots, exact compatibility, conservative recovery
and renderer presentation restoration are integrated in the desktop console.
N64 and all PS1 discs are unavailable for states after failed continuation
qualification. Original N64 and experimental PS1 remain available. The bounded
history feature restores genuine earlier checkpoints; smooth continuous rewind is
not claimed. No emulator repair, dependency upgrade or new core is included.

## Scope, baseline and dependencies

Before changes, all 937 M23 source files were checkpointed with raw SHA-256 and a
verified ZIP. Baseline Release passes 78/78 (261.11 s). No baseline path is removed.
The previous SDK and all failed/earlier local evidence are retained.

Class A changes reconcile renderer-owned generations, snapshots, extraction,
tracking, character/camera/HUD, asset jobs, audio, movie and environment contexts.
Class B changes add the optional native API, owner-boundary queue, opaque transport,
private files, frontend cache publication, capability gates and quarantine.
Suspected native continuation failures are class D, isolated by disabling state
capabilities rather than changing native execution. No class C change is made.

SameBoy remains 1.0.5 `ea667ad79aa28409f034b1fd6da7304e1844750d`.
ares remains v148 `0aafd85789215e84e1e43415c07d4c88461b7899`.
The old ares integration DLL remains
`5cb2f8669a59fdd21c4df27f634cae49a34329a0d5a9128874e132bab86a393f`.
The rebuilt integration DLL is
`425614bfebfc7f8df98d2b55c6098efe662b841111018f697e8330282eeba10c`.
Its changed identity is expected from new bridge exports; native sources and all
24 existing source observation overlays are unchanged. The scope gate verifies
40 reviewed integration files, 3,633 ares upstream files, 637 SameBoy upstream
files, the existing N64/SNES media functions and SNES board database. This gate is
source review evidence, not whole-program equivalence proof.

No dependency, emulator revision, original license, notice or protected fixture
is changed. The audited optional shared FFmpeg 8.0.3 LGPL decoder remains the same.
No commercial ROM/BIOS, state payload, private capture or local path is published.

## API, storage and transactional behavior

`IEmulatorSaveState` is optional and reports save/load independently with structured
errors. SameBoy calls `GB_get_save_state_size`, `GB_save_state_to_buffer`,
`GB_get_state_model_from_buffer` and `GB_load_state_from_buffer`, with model/owner/
running checks. ares calls public `Node::System::serialize(true)` and
`unserialize(serializer&)`; the existing native synchronized operation owns its
synchronization. No hardware state is reconstructed by the adapter. Public APIs
suffice, so no new upstream source instrumentation is needed. Host-owned input,
publication, PCM, snapshot and frame-call bookkeeping is reset or restored.
Observed RAM is read-only except legitimate upstream load-state restoration.

The native byte payload is unchanged. Version 1 `MRRSTATE` wraps metadata JSON,
its SHA-256, native payload and last actual published video cache. Exact identities
bind system/model, game hash, backend/version/revision, native format, actual DLL
hash and configuration/firmware. Initial battery contents are not a format identity.
Lengths, keys, types, versions, checksums, model and limits are validated before
native load. Checksums detect damage, not malicious authorship. Upstream native
parsers are not newly hardened: load only trusted private states.

Quick slot 0 and numbered slots 1–9 support descriptions, listing, overwrite,
delete and refresh. The default root is outside source/deployment and distinct from
battery saves; detected source-root overrides are rejected; unsafe paths/reparse points are rejected. Exclusive game leases,
flushed new staging files, atomic replacement and one previous backup protect
valid slots. Corrupt/incompatible slots need explicit deletion before replacement.
No state save writes a cartridge save path. After a successful native load, the
existing game's normal later persistence may reflect the restored game, as normal
upstream state semantics permit; there is no automatic on-disk battery rollback.
Failed ares load/recovery quarantines native stepping, reset and persistent writes
until successful native recovery or content reload.

The UI and shortcuts queue content-bound requests; the emulator owner thread
processes them between frame calls. SameBoy rejects running/callback access.
Audio/render/worker callbacks do not call state APIs. Load validates first, captures
a genuine recovery image, calls native load, and attempts native recovery on
failure. Both failures or an uncertain capture exception block the timeline.
No atomic/guaranteed native rollback is promised. Content changes/shutdown cancel
pending requests. Pause policy is retained and accumulated scheduling debt cleared.

F2/F3/F4 default to Quick Save/Quick Load/panel; F2–F5 are configurable and reserved
from native key bindings. UI capture suppresses shortcuts. Optional configurable
controller modifier combinations reserve input while held. Keyboard queue/capture
behavior is automated; a physical controller shortcut session is not qualified.

## Genuine native and presentation qualification

SameBoy DMG and CGB each initialize normally, move with native inputs, save, advance,
load three times, compare all exposed WRAM and saved publication/frame, continue,
then reset/unload. Wrong-thread and truncated images are rejected. The Game Boy
GPU scenario additionally compares a 36-step same-input continuation.

Every enabled ares model is tested independently: NTSC NES, Famicom, PAL NES,
Master System, Mark III, Genesis, Mega Drive, SNES, Super Famicom, GBA and owned PS1
EXE. Normal owned native startup, twelve movement steps, synchronized save,
24 right/jump steps, three genuine loads and identical continuations compare all
exposed main RAM and decoded player state. Tests also cover reset, wrong-thread,
corrupt/truncated state and actual frontend publication. No synthetic seed,
initial state, ROM patch or comparison relaxation is used.

Primary ares runs compare 72 post-load frames each. Native-video differences are
NES 3, SMS 0, MD 0, SNES 0, GBA 0, PS1 0 in the final native checkpoint. PCM publication differences also occur
(NES 45, SMS 41, MD 53, SNES 42, GBA 57, PS1 27). These measurements do not qualify
raw PCM, full hidden-state or every native video frame as byte-identical. The
origin of output differences is not proven. Genuine PCM emitted during an upstream
synchronized save is forwarded as transient output (2 MD / 6 GBA float samples in
the recorded owned checkpoint), never stored/replayed as state or history audio.

Five Vulkan state scenarios explicitly activate replacement presentation and cover
Game Boy sprites, native NES HUD, native audio,
source-clock movies and PS1 directional/skeletal presentation. Each performs two
real file loads with earlier full RAM/frame checks and 36-step continuations,
plus a genuine backward in-memory history load. Decoded fields and their
availability are compared at every one of the 36 continuation inputs. In the PS1
case, 27/36 steps per cycle have verified player/camera/animation metadata and
actual player-linked baked/skeletal draws; nine steps retain Original fallback
because GPU/GTE vertex association is ambiguous. The unavailable steps are still
compared for matching availability and never promoted to reconstruction. This is
a reconstruction observation limit, not an emulator failure or a relaxed vertex
comparison. Earlier final-only/evidence-label attempts and a too-strong final-step
availability assertion are retained; they did not qualify actual character draws.
Render/UI operations preserve
frozen full main RAM, video, PCM and native frame number. Numbered save/delete,
queued input, UI suppression, content-unbind and shutdown cancellation also pass.

Every load starts a fresh presentation generation. Decode/extraction, geometry,
observed sprite groups, tracking, worker results, camera override and profile
runtime are rebuilt. Authored projects/drafts/assets remain. Decoded-field evidence explicitly records availability and the compared
summary; unavailable object decoders do not qualify player/camera/HUD semantics.
Native animation action is re-evaluated; unavailable phase resets safely. Historical event batches
are primed/cleared rather than re-emitted. HUD/dialogue follow fresh source data.
Transient decals and particles reset; authored climate/water/light context is
re-evaluated. No native retail water/weather semantics or exact particle history
is invented. Profiles remain selected but stored profile IDs never autoactivate.

Audio queues/voices and pending music jobs are invalidated. Reliable music context
is re-evaluated; absent exact source time, replacement music restarts from its
configured beginning/loop. Verified movie clocks seek replacement video and
subtitles to restored source time; unclocked wall-time clips fall back to Original
until a fresh authored start is observed. The movie GPU test asserts restored
identity/position/time and replacement readiness. Native original output remains
the fallback while source telemetry or presentation assets are unavailable.

History is opt-in, bounded to 64 MiB native/cache bytes and 60 checkpoints, targeted
every 60 native calls, disabled above 40 ms measured capture cost. Branches prune
future states. Manual save points also enter history. This is a checkpoint
foundation, not a complete universal smooth-rewind product or a process-memory
budget guarantee. N64/disc capability gates also apply to history.


Executed Windows x64 configurations use MSVC 14.44.35207 application builds,
unchanged SameBoy DLL and the clang-cl 20.1.8 rebuilt ares integration SDK. GPU
checks use the NVIDIA GeForce RTX 5080 and available Khronos/synchronization
validation. These results do not qualify other OSes, architectures or GPUs.
The native ares fixture records below identify each genuine saved main-RAM scope.
All use normal cold native initialization, twelve right/analog steps, then three
loads with 24 identical right/jump input steps each; no battery initial state is
injected. Frame is the adapter native-step call counter, not an independent
proof of identical hidden device clocks.

| Model | Owned content SHA-256 | Saved call | Main RAM bytes | Video / PCM differences of 72 |
|---|---|---:|---:|---:|
| nes-ntsc | `9f0eae1d16e1ddb6f08f2c4925e7989d7a6ba7d93987bdb6e04af6b5a67d2421` | 16 | 2048 | 3 / 45 |
| famicom | `9f0eae1d16e1ddb6f08f2c4925e7989d7a6ba7d93987bdb6e04af6b5a67d2421` | 16 | 2048 | 3 / 45 |
| nes-pal | `9f0eae1d16e1ddb6f08f2c4925e7989d7a6ba7d93987bdb6e04af6b5a67d2421` | 16 | 2048 | 3 / 30 |
| master-system | `72b1e85b6844a7eae310ea1c8ae176e991692b9ef4ce019bfb072238f0785ecc` | 16 | 8192 | 0 / 41 |
| mark-iii | `72b1e85b6844a7eae310ea1c8ae176e991692b9ef4ce019bfb072238f0785ecc` | 16 | 8192 | 0 / 41 |
| genesis | `78aab756f71b4e0b6c3dfb4985a193bf5e236d5b7342ca065ee0ffc25212d67a` | 15 | 65536 | 0 / 53 |
| mega-drive | `78aab756f71b4e0b6c3dfb4985a193bf5e236d5b7342ca065ee0ffc25212d67a` | 16 | 65536 | 0 / 50 |
| snes | `7a82ec929fcb698cd4f6ac9fdc3c6ec9c5ecbab6351a95e9d30c729e25c65f95` | 14 | 131072 | 0 / 42 |
| super-famicom | `7a82ec929fcb698cd4f6ac9fdc3c6ec9c5ecbab6351a95e9d30c729e25c65f95` | 14 | 131072 | 0 / 42 |
| gba | `8f192294bfd6243ee09bcda00bc9ee26b4b33af5c0a966a332d4904f4cd4cd18` | 14 | 262144 | 0 / 57 |
| ps1 | `60f61148ffd9a13fb40611509e50035348af0d4e06a02617a97a03ca7cc459dd` | 14 | 2097152 | 0 / 27 |

## Retail observations and upstream limitations

Local private cases use fresh normal native loads, no battery save root, existing
ordinary input recipes and two 60-step continuations. All state payloads are
created outside the repository and removed by the test. Captures remain private.
Advance Wars and Aria of Sorrow each restore immediate full GBA main RAM/frame
and both strict RAM continuations. Super Metroid does the same for SNES. Their
menu/intro checkpoints do not themselves establish player or level restoration.
Per-cycle retail output limits are one native-video difference for each GBA game,
zero for SNES, and 60/60 PCM publication differences for all three.

Additional Aria ordinary inputs reach its actual first castle scene, visually
confirmed with the player and Winged Skeleton soul-acquisition tutorial overlay.
At native call 6,335, two genuine loads restore full main RAM/frame and both
60-step continuations exactly. Video differs once per cycle; PCM differs 40/60
then 32/60. This bounded gameplay checkpoint qualifies original native restoration,
not decoded retail player coordinates or replacement graphics semantics.

N64 is `UPSTREAM_EMULATOR_LIMITATION`, cause uncertain: owned immediate full 4 MiB
RDRAM matches, but all 24 resumed RAM/availability and video observations diverge
(9 PCM differences), in both graphics-observation modes. Mario 64 and Ocarina of
Time execute their original recipes and accurately report unsupported native states.
The related upstream GPU-state report is evidence only, not a proven local cause.

PS1 discs are `UPSTREAM_EMULATOR_LIMITATION`, cause uncertain: FFVII Disc 1 and
Ridge Racer restore immediate full 2 MiB RAM/frame but fail subsequent strict
RAM/availability comparisons. FFVII differs 49/60 then 48/60 frames; Ridge differs
5/60 then 3/60. Observation-off results match those failures. Final capability-gate
checks retain original execution and reject disc load without advancing a frame.
Owned EXE state support does not qualify retail discs. Stock upstream frontend
with every compiled observation hook absent is not run. No original-game defect
or precise native serialization cause is asserted. Exact identities/reproductions,
uncertainty and reconstruction impact are in the [capability audit](SaveStateCapabilityAudit.md).
Retail replacement character/HUD/audio/environment/movie semantics remain unverified;
Original fallback is retained. No whole-game or untested level-transition claim. A longer Super Metroid
checkpoint at native call 18,734 also passes both full-RAM continuations but is
visually still in the opening story; this does not qualify free player control.

## Validation and delivery

Full frozen-feature Release passes **97/97 (397.69 s)**, with 41 GPU tests and
19 state tests. Full Debug passes **96/97 (1,485.84 s)**. Its one failure is the
existing windowed arena smoke's projectile observation (`projectile=0`); all new
native/state tests pass. The exact unchanged arena binary/test/assertions then
pass three consecutive rechecks (5.91 s total). The ArenaSmoke class matches the
preserved M23 source byte for byte after newline normalization. This is an
intermittent observation failure with unresolved cause, not a clean full Debug
pass or an upstream emulator diagnosis. Its failed evidence remains retained.
No assertion, comparison, emulator or arena gameplay behavior is changed to pass.

Final refinements make decoded-field availability explicit in evidence, release
the controller shortcut reservation on disconnect, restart history scheduling
from the restored frame, explicitly exercise replacement presentation with
per-step decoded-availability checks and real PS1 baked/skeletal draws, and
prevent source-checkout storage even when the caller
uses external profiles or omits an explicit forbidden root. A worktree-style `.git`
file test proves rejection before any private state directory is created. After
rebuilding, affected Release passes **9/9 (16.80 s)** and Debug **9/9 (30.05 s)**,
including storage, five actual state GPU scenarios, notices/privacy packaging and
the unchanged arena assertion. The full unchanged native/API suite need not be
repeated for those frontend/storage/evidence refinements. Final app-free suites
pass **26/26 without the decoder (19.68 s)** and **27/27 with it (21.59 s)**.
No VUID or Vulkan validation error is observed in the complete or final affected
logs. Debug explicitly requests validation; the extracted Release application
reports its own validation flag as false, so its passing smoke tests do not
independently qualify application-requested validation. Physical controller
shortcut operation remains unqualified.

The fresh local release has **358 entries / 23,765,567 bytes**, SHA-256
`e6a48e9538246aba94c31abd566cc6c30e5b0a3c0a8b0b33c213b960739c1041`.
Notices, native DLL identities, matching decoder source and explicit privacy
exclusions verify. Both CMake runtime staging and Python packaging reject private
state directories, `.mrrstate` files/backups and state lock/staging names. Only
the two named public state guides extend the existing public category allowlist.
Eight fresh extracted-runtime checks pass: profile presentation, original N64,
original PS1, and all five actual save/load/backward-history scenarios. These use
the packaged profiles/assets/binaries, with native payloads outside the repository.
All six prior private saves and 153 protected source/fixture/asset/license files
retain their baseline SHA-256. SameBoy's existing DLL is unchanged. A final raw
source inventory and verified ZIP preserve all 937 baseline files and record the
new/modified paths without private payloads. No commit or publication occurs.

Error tests cover invalid/truncated/checksum/trailing files, all eight identity
mismatches, missing slot, unsupported version, read-only destination, exclusive
writer, preserved previous state, damaged-slot overwrite refusal and deletion,
unsafe profile reference, wrong thread, repeated load, genuine recovery, failure
quarantine and native exceptions. Battery fixture contents remain unchanged.

Earlier invalid harness attempts (stale executable CLI, a zero-based recipe
index, an oversized single input segment, and new guide staging category) are
retained as failed integration checkpoints. They are corrected in the final runs
and do not establish emulator/game defects.

New public files are listed below. Modified files are compared to the preserved
M23 source checkpoint, not the repository's much older commit. Earlier user work
is preserved. No commit, upload or remote publication is performed.

Created:

- `adapters/ares/NativeState.cpp`
- `cmake/SaveStates.cmake`
- `docs/Milestone23-5CompletionAudit.md`
- `docs/Milestone23-5ImplementationReport.md`
- `docs/Milestone23-5Plan.md`
- `docs/SaveStateCapabilityAudit.md`
- `docs/SaveStates.md`
- `include/ModernRetro3dRenderer/SaveState.hpp`
- `include/ModernRetro3dRenderer/StatePublication.hpp`
- `include/ModernRetro3dRenderer/StateStore.hpp`
- `src/application/ConsoleStates.cpp`
- `src/application/ConsoleStates.hpp`
- `src/application/StateAcceptance.cpp`
- `src/application/StateAcceptance.hpp`
- `src/application/StateRetailAcceptance.cpp`
- `src/application/StateRetailAcceptance.hpp`
- `src/emulation/SaveStates.cpp`
- `src/emulation/StateFiles.cpp`
- `tests/SaveStateAres.cpp`
- `tests/SaveStateN64Diagnostic.cpp`
- `tests/SaveStateSameBoy.cpp`
- `tests/SaveStateStore.cpp`

Modified relative to the preserved M23 checkpoint:

- `.gitignore`
- `CMakeLists.txt`
- `DEVELOPMENT_STATUS.md`
- `README.md`
- `adapters/ares/AresAdapter.cpp`
- `adapters/ares/AresAdapter.hpp`
- `adapters/ares/AresBridge.cpp`
- `adapters/ares/AresBridge.h`
- `adapters/ares/NativeHost.hpp`
- `adapters/sameboy/SameBoyAdapter.cpp`
- `adapters/sameboy/SameBoyAdapter.hpp`
- `adapters/sameboy/SameBoyBridge.c`
- `adapters/sameboy/SameBoyBridge.h`
- `cmake/Ares.cmake`
- `cmake/AresNative/CMakeLists.txt`
- `cmake/ReleaseFiles.txt`
- `compatibility/emulator-observation-policy.json`
- `docs/Building.md`
- `include/ModernRetro3dRenderer/Cinematic.hpp`
- `include/ModernRetro3dRenderer/FrameState.hpp`
- `src/application/AudioAcceptance.cpp`
- `src/application/CinematicAcceptance.cpp`
- `src/application/CinematicPanel.cpp`
- `src/application/ConsoleAudio.cpp`
- `src/application/ConsoleAudio.hpp`
- `src/application/ConsoleCinematic.cpp`
- `src/application/ConsoleCinematic.hpp`
- `src/application/ConsoleEnvironment.cpp`
- `src/application/ConsoleSession.cpp`
- `src/application/ConsoleSession.hpp`
- `src/application/EnvironmentRetailAcceptance.cpp`
- `src/application/GameAnalysisUi.cpp`
- `src/application/GameAnalysisUi.hpp`
- `src/application/Main.cpp`
- `src/application/ReconstructionWorkspace.cpp`
- `src/application/ReconstructionWorkspace.hpp`
- `src/cinematic/Cinematic.cpp`
- `tests/Cinematic.cpp`
- `tests/CinematicRetail.cpp`
- `tests/Enhanced2DNative.cpp`
- `tests/ReleasePackaging.py`
- `tools/release_package.py`
- `cmake/CopyPublicRuntime.cmake`
