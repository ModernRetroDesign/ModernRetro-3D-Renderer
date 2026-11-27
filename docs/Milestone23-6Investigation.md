# Milestone 23.6 — Native state failure investigation

This is a failure-classification and integration milestone. **N64 and PS1 disc
production states remain gated. Neither console's retail state support is claimed
repaired.** Existing original execution, battery-save integration and qualified
states on other systems remain available. No Milestone 24 work is included.

The original M23.5 measurements remain historical evidence. Their N64
RAM/availability interpretation and blanket upstream labels are superseded here.
A matching immediate RAM image, a successful native API return, or a matching
black framebuffer does not establish successful visual gameplay continuation.

## Identity, initialization and comparison scope

The unchanged ares pin is v148,
`0aafd85789215e84e1e43415c07d4c88461b7899`. The unchanged SameBoy pin is 1.0.5,
`ea667ad79aa28409f034b1fd6da7304e1844750d`. Native synchronized serializer markers
are N64 **v152** and PS1 **v148**. The frontend SDK interface advances to
`mrr-ares-native-state-2`; this is our C bridge ABI, not a serializer or core upgrade.
The local rebuilt ares DLL SHA-256 is
`43c7f3b8a4d91c4be036c9b3be4175c75ad2912d68874e8dc7c6cc37c1a6f81a`.
Old SDKs, binaries and failed evidence are retained.

| Exact content | SHA-256 |
|---|---|
| Owned N64 scene | `88e9918ce849728b877b6a509b8ef60f23346d69a14304d15e42868a00e188d2` |
| Super Mario 64 USA | `17ce077343c6133f8c9f2d6d6d9a4ab62c8cd2aa57c40aea1f490b4c8bb21d91` |
| Ocarina of Time USA Rev 2 | `49acd3885f13b0730119b78fb970911cc8aba614fe383368015c21565983368d` |
| Ridge Racer USA CUE/track identity | `5329eafe1d9456b95609cc134678e16173fb85538bab89a35ca58d1f7cdfe537` |
| Final Fantasy VII USA Disc 1 CUE/track identity | `7708ae170f1cd3c55f21703d66001d33d4ba1980556f709228bf231f34e4c019` |
| Private NTSC N64 PIF | `fa7b09795ef1e54461e59f6f2d902368133e3f1cd980e34383e6a780d74beffd` |
| Private PS1 BIOS | `11052b6499e466bbf0a709b1f9cb6834a9418e66680387912451e971cf8a1fef` |

Disc identities include CUE bytes and each unique BINARY track's length and hash,
using the existing library identity convention. None of these media bytes is
included in public reports. Firmware is supplied privately, never replaced by
synthetic retail initialization.

N64 tests compare the existing public GPU option on/off, SD quality and the
existing recompiler. Owned boot uses its unchanged fixture initialization, 4 MiB
RDRAM, expansion off and VI processing disabled. Retail uses ordinary regional
PIF boot, 8 MiB expansion and upstream VI processing. No accessories or initial
battery files are attached in these raw comparisons. Accelerated rendering is
the pinned Vulkan/ParaLLEl-RDP path. The host inventory records RTX 5080, Windows
driver 32.0.16.1656; this is not a cross-driver qualification.

PS1 uses normal NTSC-U BIOS/disc boot, the existing software GPU, port 1 Digital
Gamepad, no port 2 controller and no memory cards. Homebrew mode stays off for
discs. Owned PS1 executables retain their separate existing initialization.

The private tool [investigate_save_states.py](../tools/investigate_save_states.py)
records exact native-library, media and firmware hashes; save/load results;
payload length; immediate RAM restoration; each fresh CPU snapshot; native video
bytes, dimensions and publication; PCM; first differing step/byte; and cleanup.
It copies genuine opaque state bytes without changing their contents. Payloads
and compressed reference RAM reside in private temporary directories outside
source checkouts. Reports and private images are ignored local evidence.

The owned prefix is 30 native run calls: 18 neutral then 12 right/analog 22936.
Retail N64 uses the preserved normal-boot input recipes (Mario 3,482 calls;
Ocarina 3,094). PS1 uses 1,800 calls, Start at 240/720, primary at 480/960.
Continuation is 300 calls per load: right and analog 16383 on offsets 0–79 of
each 120-call block, primary at offset 10, otherwise neutral. Each configuration
has three delayed loads, another three loads in a separate fresh process, and a
separate immediate-load check. Both existing graphics-observation modes are
tested. An additional owned software run measures three 600-call continuations.
These are run-call intervals, not an assertion that every call is a game tick.
Owned committed telemetry is compared; retail player/camera/HUD meanings are not
invented from full-RAM hashes. Full main RAM includes graphics buffers and does
not isolate a CPU instruction or gameplay defect.

The completed matrix contains **16 configurations, 48 successful diagnostic
processes, 96 continuation cycles and 28,800 resumed run-call comparisons**.
Every native save/load API returns success and every immediate full-RAM check
matches. Payload sizes are owned N64 4,318,616 bytes, Mario 8,513,432, Ocarina
8,545,688 and either PS1 disc 4,019,632. Per-cycle counts, first differing steps
and byte offsets, publication differences and PCM counts are retained in the
[measured table](Milestone23-6MeasuredResults.md) and
[public scalar record](../compatibility/save-state-qualification-m236.json).
These artifacts contain no native payload or commercial capture.

## Confirmed integration defect and correction (class B)

The old diagnostic read RAM only when the legacy step result was `1`, which meant
both snapshot **and video**. The native host can publish a fresh CPU snapshot
without publishing a video frame, returning legacy `0`. The adapter repeated this
assumption and hid that valid snapshot. Consequently M23.5's owned N64 result
described 24 RAM/availability differences where the RAM bytes actually match.

The bridge now exposes its existing host-owned snapshot/video booleans separately
through a read-only boundary-flags query, valid after a run call. Legacy result
codes are preserved. The adapter accepts fresh snapshots independently of video.
It also retains the restored last actual framebuffer until another native video
publication, marking retained output as repeated. It never labels this cache as
a newly executed native frame or generates missing game pixels.

The owned accelerated test now shows immediate full 4 MiB RAM equality and
matching RAM and committed telemetry throughout the measured continuation, while
native video is absent after load. This is **PRESENTATION_FAILED**, cause
**UNCONFIRMED**, rather than an established CPU/gameplay failure. The longer retail
tests must be considered separately: Mario's accelerated test produces genuine
full-RAM differences from resumed step zero, with video differences too. A fix to
snapshot availability does not erase those byte differences.

Mario's same-process RAM differences are 88/89/89 of 300 with observation on and
90/90/89 with it off, beginning at step zero, RAM byte 49,384. Fresh-process cycles
also differ (87/88/87 on; 90/90/90 off). Native video differs in all 300 calls of
every cycle. Ocarina, by contrast, has zero RAM/availability differences in every
same/fresh-process cycle in both observation modes, while all 300 native video
images differ from the reference starting at step zero. Video is still published
for both retail cases; owned N64 instead loses video publication itself. These
are distinct failures, not a blanket CPU/gameplay diagnosis.

### Recovery guard retained and tested

During M23.6 review, a new generic capability guard was found to block the
transaction's genuine backup reload after native failure had quarantined the
adapter. This was an introduced integration regression, not a newly discovered
M23.5 emulator defect. The existing internal recovery path is retained: UI save/
load and execution remain quarantined, while the transaction can attempt its
unaltered genuine backup through `loadState`. N64/disc production gates still
apply. No native deserializer or hardware fields are changed.

The new `savestate_ares_native_recovery` test captures real owned SNES and NES
states, rejects the genuine other-system state at the native compatibility
check, verifies quarantine, then reloads the correct genuine NES backup and
compares 24 complete 2 KiB RAM continuations. It edits no payload bytes or
program. An isolated comparison fails at backup reload with the new guard and
passes with the corrected adapter using the identical native DLL. This preserves
the original recovery contract rather than allowing unsafe UI execution.

Runtime failure labels for retail N64 require the tested PIF and cold volatile
cartridge-save policy. Initial private battery-file configurations remain
`NOT_YET_VERIFIED`; neither a different BIOS nor an untested save initialization
inherits another configuration's failure attribution.

## Existing N64 software option

The diagnostic C bridge can select upstream's existing `Enable GPU acceleration`
option at ordinary load. Production remains on the existing accelerated path.
The diagnostic tool binds reference states to the selected mode and exact native
DLL; no cross-mode state conversion or live configuration change exists.

Software-mode RAM and video-reference comparisons can match. Visual inspection
of saved and continued captures nevertheless shows a black owned scene and
Ocarina image, and garbled Mario output **before saving as well as after restoration**. These
comparisons reproduce an unusable baseline image. They do not repair or qualify
visual gameplay, and production states remain disabled. Existing RDP command
observation is in the accelerated enqueue path; software mode does not establish
usable reconstructed geometry, characters, camera, HUD or replacement assets.
No new RDP hook, VI repair, framebuffer substitution or command replay is added.
Read-only inspection of pinned
[RDP software handlers](https://github.com/ares-emulator/ares/blob/0aafd85789215e84e1e43415c07d4c88461b7899/ares/n64/rdp/render.cpp#L561)
establishes that software
triangle, rectangle and many drawing handlers have empty bodies. This existing
option is not a functioning alternative RDP renderer. Consequently no supported
playable software compatibility option or production save-state enablement is
offered. The diagnostic switch remains available for reproducible investigation.

Early raw reports called matching RAM/video observations
`SUPPORTED_WITH_RESTRICTIONS`; that label described the measured comparison
scope only. The reviewed capability matrix supersedes it for usable presentation.
The tool now explicitly requires presentation review and reports such raw matches
as `NOT_YET_VERIFIED` at the overall qualification level. No byte comparison is
relaxed and the original evidence is preserved.

## PS1 shared lifecycle audit

Both discs are tested through the same normal mount/BIOS/controller lifecycle,
not treated as unrelated game bugs. The adapter validates the complete disc
identity and passes a generic UTF-8 CUE path. The native VFS owns the CD file in
the cartridge pak; the core retains its shared file reference. Native state load
does not unload/reconnect the tray or replace the pak. Pinned disc power resets
device fields while retaining the mounted file/session; normal sector reads seek
to explicit positions. No adapter-held temporary stream becomes a dangling disc
reference after load. Memory cards are absent in both reference and resumed
cases; card attachment/persistence is still a separate integration limitation.

Immediate full 2 MiB RAM restoration succeeds. Subsequent RAM differences are real
even when snapshot/video availability matches, including FFVII's original 60-call
probe (49 RAM differences, first at step zero, byte 58,112 / `0xe300`). They are
classified **CONTINUATION_FAILED** in exposed main-RAM scope. This does not prove
either game is broken or identify which core device, serializer field, lifecycle
or synchronization mechanism causes the difference. No confirmed PS1 media-handle
or BIOS restoration defect was found in the owned integration.

The extended 300-call PS1 matrix still fails. FFVII same-process RAM differences
are 276/276/273 and video differences 273/273/273, identically in the two
observation modes. The first RAM difference is step zero, byte 58,112; fresh
processes also fail. Ridge's same-process RAM differences are 32/17/140 in both
observation modes; first differences are step 3 at byte 505,568, step 0 at byte
57,860, and step 3 at byte 2,096,744 respectively. Video comparisons match over
the measured Ridge interval. Fresh-process Ridge cycles also fail. The detailed
table records all counts, including PCM. All snapshot availability comparisons
match, so these are not the old missing-video/RAM-availability confusion.

Private images show Ridge progressing from loading to its title screen after
restoration, which is evidence against a universally lost disc mount, not a
verified full-media lifecycle or gameplay restoration. FFVII is black at the
initial checkpoint and is not visually qualified. The retail N64 checkpoints
are introductory camera/dialogue sequences. No retail player, level, physics,
camera, HUD, cinematic semantics or hidden-device state is promoted to verified.

## Boundary, ownership and presentation audit

Requests execute on the emulator owner thread between run calls. Bridge state
APIs reject running/wrong-thread requests; UI, asset and audio callbacks do not
call them. Synchronous host callbacks complete before returning to the caller.
`serialize(true)` and `unserialize` remain the upstream public algorithms.
Version/signature checks and exact native-library/configuration/container hashes
are retained. Borrowed native state bytes are copied before another native call.

Restoration clears host PCM/video publication and read-only capture accumulators,
refreshes actual memory observations and restores only the last genuine frontend
image. Renderer timeline invalidation resets tracking, animation, HUD, camera,
audio, cinematics and environment transients through the existing transaction.
Raw PCM/resampler continuation is measured separately and is not byte-equivalent.
Hardware state is never reconstructed from frontend caches.

The GPU may own pending work not represented by a public synchronized system
payload. This audit does not establish that work's quiescence. The pinned PS1
serializer's synchronization structure also differs from other ares systems.
These are investigation candidates (class D), not confirmed causes or permission
to add waits inside hardware execution, change coroutines, repair serialization,
remount media, force initial values or alter native timing.

## Independent standalone comparison — November 22 retry

Official same-tag v148 Windows standalone was downloaded and its release archive
SHA-256 verified:
`fa97958e1d359e3fe254353f87b6508f2762a959d7eb264c69965ad002037298`.
The executable SHA-256 is
`e07ea6efda27c5dd60939b78c2e9c1aa25845ecb465f4d2114f615fe6b75507c`;
`--version` reports v148. Isolated settings, normal boot and an identity-checked
private Mario copy were prepared. The executable launched and exposed a game
window. This is version/launch evidence only.

The initial attempt failed during window capture. The separately requested retry
completed native desktop save/load interactions using the same unchanged official
executable, SHA-256
`e07ea6efda27c5dd60939b78c2e9c1aa25845ecb465f4d2114f615fe6b75507c`.
It does not load our C bridge or observation overlays. Media identities match the
table above; BIOS bytes are unchanged. Settings, media copies, initial blank
battery/card files, native payloads and full RAM exports stay private outside the
source checkout. No new binary, core, dependency revision or patch is introduced.

Reproduction: boot normally, pause at the stated checkpoint, use native Tools /
Save State, export the complete region with Tools / Memory / Export, execute the
stated number of native Frame Advance commands and export an uninterrupted
reference **before the first measured load**. Load that genuine slot, export
immediate RAM, repeat the same frame-advance commands and export resumed RAM.
Compare every byte, without masking. All gameplay bindings are unassigned, so
inputs are neutral. Exports use public debugger reads; no memory editor writes,
payload edits, forced RNG or execution changes are used. Native save/load guards
and load-undo serialization remain those of the official desktop.

| Standalone checkpoint | Immediate full RAM | Native frame advances on each path | Resumed RAM versus uninterrupted endpoint | Presentation observation |
|---|---|---:|---|---|
| Mario 64 USA, title head after ordinary boot and native Reset; SD Vulkan/ParaLLEl-RDP, expansion on, one gamepad, ports 2–4 disconnected, no pak | All 8 MiB equal | 1 | **37,049 differing bytes**, first offset **24,342** | Valid before save; redraws after loaded frame advance |
| Ridge Racer USA, attract race; NTSC-U BIOS, software GPU, port 1 Digital Gamepad, port 2 disconnected, default initially blank private card 1 | All 2 MiB equal | 3 | **All bytes equal** at this endpoint | Valid before save; redraws after load |
| FFVII USA Disc 1, introductory credits; same PS1 settings/devices | All 2 MiB equal | 1 | **5 differing bytes**, first offset **58,028** | Valid before save; redraws after loaded frame advance |

Offsets are zero-based. The uninterrupted endpoints differ from their saved RAM
by 115,752 / 27,709 / 62 bytes respectively, so these are active continuations,
not comparisons of unchanged paused memory. Native files are 8,513,432 bytes for
Mario and 4,019,632 for either PS1 case. Exact scalar and RAM/payload hashes are
in [the standalone record](../compatibility/save-state-standalone-m236.json).
Each row measures **one same-process load cycle and one endpoint**; intermediate
steps are not all RAM-sampled. Frame Advance commands are not asserted to equal
game ticks or the integration tool's run-call count. Mario's Reset follows an
earlier exploratory session with normal private auto-save; no synthetic reset
state or battery bytes are supplied. PS1's attached card differs from the
integration matrix's no-card configuration.

The Mario and FFVII observations are recorded as
`UPSTREAM_EMULATOR_LIMITATION`: expected immediate restoration succeeds, but
strict RAM continuation equivalence fails **in the unmodified official standalone
configuration without project instrumentation**. This independently demonstrates
a limitation outside our integration at these checkpoints. A RAM difference does
not establish broken gameplay, isolate a hardware/CPU defect, or identify the
exact earlier integration failure's cause. No upstream bug is newly claimed or
submitted. The longer integration matrix uses different checkpoints, inputs and
frontend lifecycle; its exact causes remain **UNCONFIRMED**. Ridge's short match
cannot qualify its 300-call continuation or prove an adapter defect.

Paused OpenGL viewport repaint sometimes turns black even before a load; native
Frame Advance redraws the real image. That UI artifact is excluded from failure
evidence. Standalone video-byte/PCM/hidden-state comparisons, repeated measured
cycles, fresh-process loading, Ocarina and owned-fixture standalone tests remain
**NOT_YET_VERIFIED**. The standalone Mario redraw does not independently reproduce
the integration's distinct missing/different video cases. Existing production
gates and strict comparisons remain unchanged.

The retry changes documentation/scalar evidence only. All 966 pre-retry source
files matched the preserved M23.6 checkpoint before reporting edits. Afterwards,
only five existing report/status files differ and one standalone scalar file is
added; application, adapter, emulator and build/dependency code are unchanged.
The scope gate passes: 40 integration files, 24 unchanged overlays, 3,633 unchanged
ares files, 637 unchanged SameBoy files, unchanged media derivations/board database
and four rejected negative cases. The original 16-configuration scalar results
are byte-for-byte equivalent as parsed data. Prior Release/Debug test counts below
are historical M23.6 results, not reruns for this evidence-only retry. No rebuild
or additional Vulkan validation run is claimed.

## Primary upstream history and optional upgrade assessment

The v145 N64 reboot-on-load report
[#2100](https://github.com/ares-emulator/ares/issues/2100) was addressed by
[#2113](https://github.com/ares-emulator/ares/pull/2113), merged July 23, 2025 as
`7d7b8ea4b25decc2eedc55e1e818c417c266951b`. Its fix moves
renderer unloading/reinitialization to avoid powering after restored state. The
corresponding deferred Vulkan load/power ordering is already in pinned v148;
recommending that historical correction as a new upgrade would be misleading.

The open April 2026 report
[#2509](https://github.com/ares-emulator/ares/issues/2509) concerns external
ParaLLEl-RDP state and pending work. It includes a specific test-ROM reproduction.
It is relevant **published upstream limitation evidence**, not independent proof
of our exact fixture/title failures. Its suggested internal pipeline/command
changes are outside this project's scope and are not implemented.

[v148 release notes](https://ares-emu.net/news/ares-v148-released) describe PS1
threading and device/timing improvements; they do not promise generic disc-state
continuation equivalence. The PS1
[serialization update](https://github.com/ares-emulator/ares/commit/bbc0c1db3b800ac9dc5301d27cbad13f467e5d04)
is already included in the pin. Later development history contains substantial
PS1 changes, but no newer build was tested here and no newer version is
demonstrated to resolve these cases.

**Optional recommendation: retain the current pin.** Before proposing a future
upgrade, independently reproduce these cases, identify the exact fixing revision
and repeat the matrix on that candidate. A separately authorized upgrade would
need license/notice and transitive-dependency review, supported-toolchain builds,
adapter/API/overlay review, all existing native/2D/N64/PS1/SameBoy/extraction/
reconstruction/replacement/audio/cinematic/environment regressions and Vulkan
validation. Native serializer/build identities would change; existing private
states must stay preserved and incompatible loads rejected. No automatic state
migration, emulator upgrade or license change is made here.

## Evidence and preservation

| Executed verification | Result | Scope |
|---|---|---|
| Preserved M23.5 baseline, Release | 97/97, 285.27 s | Before implementation |
| Initial complete M23.6 Release | 98/98, 299.59 s | Snapshot flags, status and software investigation |
| Affected Debug | 72/72, 637.01 s | 34 GPU tests; native/2D/N64/PS1/SameBoy/extraction/reconstruction/replacement/audio/cinematic/environment/state coverage |
| Final complete Release | **99/99, 298.71 s** | Includes integrated genuine native recovery regression; 41 GPU and 21 state tests |
| Final Debug state/scope | **22/22, 51.88 s** | After recovery correction; 21 state tests, five actual Vulkan state scenarios and current scope check |
| Four retail application gates | 4/4 | Correct title/firmware/policy-specific labels, queued unsupported load does not advance execution, frozen Original render leaves native output unchanged |
| Private raw native matrix | 48/48 processes finish | 16 configurations; 96 three-hundred-call continuations; API/memory/presentation results are not conflated with process success |

The final preserved Release and Debug logs, the earlier affected Debug log and
four application gate logs contain no `VUID-`, `Validation Error:` or `Vulkan
validation error` entries with Khronos/synchronization validation configured.
Existing core shader-compilation performance warnings and a dependency CMake
deprecation warning are not validation errors. This does not prove full GPU
serialization/quiescence or native hidden-state equivalence. Full 99-test Debug
was not executed. The initial relative test-list invocation failed before running
any tests; the corrected absolute-path invocation produced the 72-test result.

All native matrix contexts close normally and the new rejection/recovery test
shuts down cleanly. Existing native reload/resource and Vulkan restoration checks
pass. A complete external-driver allocation/fence audit is not claimed. The
diagnostic tool rejects state/reference directories within a source checkout.

Before editing, all 959 M23.5 source hashes matched and their source ZIP was
verified/copied as the M23.6 baseline (SHA-256
`8aed0037a8412019a9de4301ca76c9439bddb15c3b1769592f709177aa0ce675`).
Baseline Release passed 97/97. The scope gate verifies 40 reviewed integration
files, all 24 unchanged observation overlays, 3,633 unchanged upstream ares files,
637 unchanged SameBoy files and the unchanged media derivations/board database.
Its four negative cases pass. This is a source/inventory check, not proof of
whole-emulator equivalence. All six prior private save files retain their hashes.

Detailed private run records are under the ignored M23.6 results directory.
Public scalar tables contain identities and observations, never native payloads,
RAM, commercial captures, BIOS, local user paths or experimental native binaries.
The preserved M23.5 SDK/baseline and old failures are not overwritten. No content
or messages were uploaded, no core was added and existing license files are
unchanged. Final per-configuration results and regression counts are recorded
alongside this analysis in the capability matrix and development status.
