# Milestone 21 — audio presentation implementation and measured qualification

November 21, 2026. The working audio presentation system extends the existing
desktop and profile architecture. Original emulator audio is the default.
[User/architecture guide](AudioRemastering.md), [original demonstration](AudioHomebrew.md)
and [all 57 criteria](Milestone21CompletionAudit.md) distinguish implemented
capabilities from unavailable native interfaces. Native selective suppression,
native save-state restoration and retail semantic audio mappings remain unavailable;
this report does not describe those stages as passed.

## Scope, checkpoints and ownership

The baseline was the completed private-save integration: Release **64/64 in
230.23 s**. All 770 source hashes matched its saved checkpoint before M21 work.
An additional 836-file checkpoint preserves the working implementation before
listener/coordinate expansion. Private source archives and inventories remain in
`out` and `test-results/milestone21`; prior milestones and failure evidence remain.

Changes are **A**, presentation/replacement/authoring, or **B**, existing read-only
interfaces and desktop integration. No C hardware-emulation change was made.
There is no new emulator hook, core patch, game patch, initialization substitute,
RNG change, execution change, relaxed comparison or dependency upgrade. The new
NES demonstration is separately identified original game content, not a patch to
an existing fixture. Existing N64/PS1/2D fixtures retain their identities.

Pinned ares v148 is `0aafd85789215e84e1e43415c07d4c88461b7899`; SameBoy 1.0.5 is
`ea667ad79aa28409f034b1fd6da7304e1844750d`. The ares SDK SHA-256 remains
`5cb2f8669a59fdd21c4df27f634cae49a34329a0d5a9128874e132bab86a393f`, and the
SameBoy DLL remains `1accc1351650ac38772974098b43e38cacd2cca6ffbae9b10bfa1cf5011f807b`.
The final scope gate checks 39 integration entries, 24 reviewed overlays, 3,633
pristine ares files, 637 SameBoy files, three N64 MIA functions, 21 SNES MIA
functions and the unchanged SNES board database. Hash agreement is a review gate,
not full emulator-state equivalence. M21 does not alter any of those integration,
overlay or upstream files relative to its baseline.

## Delivered behavior

One independent `mrr_core` mixer consumes borrowed original PCM and replacement
clips/streams, then submits through the desktop's sole SDL3 AudioStream. The mixer
has original, music, effects, ambience, interface and master buses with smoothed
gains. Original unity playback copies float input bytes exactly before SDL
conversion. Full replacement explicitly mutes **all** original sound; overlay
explicitly adds replacements and may duplicate sounds. Native selective requests
fall back to original. Controlled separated application buses exercise the gate
without claiming an emulator exposes stems.

Unmodified pinned WAV/FLAC/Vorbis decoders provide real incremental decoding and
seeking. Background producer threads fill 32,768-frame stereo rings; the mixing
path performs no file I/O, allocation or decoder destruction. Exact integer rate
phase prevents accumulated 44.1-to-48 kHz drift. Intro/loop/outro, canonical source
sample loop bounds, finite/infinite repeats, linear/equal-power fades and
interrupted crossfades are tested. Poor author-selected loop boundaries may click;
no automatic musical boundary inference is claimed.

There are at most 32 voices, two game music streams plus one independent UI
preview, one pending stream preparation, two crossfading resident ambience voices,
4 MiB per effect and a 16 MiB prepared resident registry. Codec allocation budgets
are 8 MiB per decoder. A separate intro may temporarily require two decoders per
stream. Encoded files are capped at 1 GiB/12 hours, with positive finite duration,
8–192 kHz and 1–8 channels. The converter is linear, with generic even/odd surround
downmix, not a mastering resampler or calibrated surround renderer.

Music identities and SFX counters come from exact-bound verified source fields;
qualified FrameState events additionally require exact decoder identity. Events
are deduplicated, bounded, cooldown/instance limited and reset across generations.
No animation state alone is treated as an audio event. UI previews use a separate
voice and never overwrite native source IDs, including UINT32_MAX. Stale successful
or failed asynchronous requests cannot poison a newer profile; the latest request
can prepare while emulation stays paused.

Spatial sources support world, screen and camera coordinates, distance attenuation,
equal-power stereo pan, source movement and listener position/orientation. Listener
modes are camera, qualified player and authored fixed; unavailable data reports an
authored fallback. Verified scroll subtraction supports screen-relative 2D sources.
Music/UI default to non-positional, with explicit profile overrides. An ambience
bus, low-pass and bounded feedback delay provide optional presentation filters.
Eight original synthetic environmental textures cover forest/rain/wind/industrial/
water/cavern/indoor/underwater authoring. There is no physical room inference,
HRTF, Doppler, occlusion or realistic acoustics claim.

## Profiles and authoring

Audio profiles are a separate strict version-1 family bound to system, backend,
40-hex core revision and exact 64-hex content identity. The typed loader validates
unknown keys, resource paths/metadata/budgets, loops, mappings, evidence, listener
basis and spatial settings. The editor schema is checked with the existing optional
JSON Schema QA dependency. Legacy visual/game schemas and discovery remain intact.

The existing console panel adds bus/device/mode controls, structured asset,
music-ID, SFX-counter, loop/fade, listener/position and ambience authoring; complete
JSON editing exposes advanced mappings. Private Save As validates and atomically
commits a new profile, then asynchronously activates it. Invalid resources retain
the prior profile. Commit requires hard-link support and never replaces an
existing draft. Playback rechecks confined asset identity; editing a playing file
in place is unsupported.

Optional RMS, peak, zero-crossing, previous-block correlation, authorized-reference
correlation and a coarse mono power-spectrum centroid are **candidates only**.
A private metadata-only evidence action records content/core/frame/generation and
confidence without exporting PCM. Generated profiles/evidence are ignored and
excluded from release archives. The authoring acceptance invokes the same actions
as UI buttons, renders real ImGui/Vulkan frames and verifies paused native authority;
it is not a claim of mouse-driven usability testing of every control.

## Critical acceptance A–F

| Test | Observed result and scope |
|---|---|
| A: replacement music | Passed on new original AU21 NES content through pinned ares: four source-owned music states, original/full/overlay, changes, pause/resume and reset. |
| B: selective suppression | **Unsupported on every native adapter**: final mixed stereo only. Controlled separated application-bus preservation test passes; it does not qualify native source separation. |
| C: replacement effects | Passed for original source-owned attack, jump, damage, pickup and menu counters; deduplication, overlap, limits, pause/reset policy and no historical burst are tested. |
| D: spatial | Passed in the existing explorable native N64 homebrew, qualified camera/player data and authored source; distance, rotation, behind-listener positions and non-positional fallback are measured. |
| E: native save-state restore | **Unavailable**: no current adapter exposes native save/load/rewind. Controlled restore/rewind notification policy tests pass without pretending to save emulator state. |
| F: commercial content | Original mixed PCM plus explicit authored preview qualified on twelve local retail selections; no verified retail music/SFX semantic ID or spatial mapping. Event-driven retail replacement, native selective suppression and native restore stages remain unavailable. |

AU21 executes 1,200 scripted normal input frames: 1,198 contain nonzero native
PCM, all four source music states occur, and the game accepts five attacks, two
jumps, two damage events, one pickup and four menu events. Fourteen mapped effect
starts are observed, separately from ambience. Frozen comparisons cover the
published 2,048-byte CPU RAM, complete published RGBA/PCM and frame count before
and after presentation. Native N64 executes 480 steps with 463 qualified decoded
frames and eight event observations. Authored-source/listener distance spans
8.88227–27.987, pan −0.979942–0.979845, with 92 behind-listener frames. Comparisons
cover the 1,024-byte source packet at RDRAM 0x1000 plus published RGBA/PCM/frame;
they are not a full 8 MiB memory or serialized-state claim. A frozen qualified
player-listener check also preserves that packet and frame count.

## Per-console capability and local qualification

All rows use original 48 kHz float stereo from existing public adapter output.
None exposes native separated sources, track sample position, save-state restore
or rewind. All support the independent authored presentation engine; only the
controlled source contracts currently qualify semantic event replacement.

| Family/backend | Actual local original-audio selection | Qualified audio identity/position |
|---|---|---|
| NES / ares | Super Mario Bros. World; SMB3 USA Rev 1; original AU21 | AU21 four music states and five SFX counters, verified source coordinates; retail unknown |
| Master System / ares | Original Signal Relay | Native PCM; retail not attempted in this campaign |
| Genesis / ares | Sonic Japan/Europe/Korea; Sonic 2 World Rev B | PCM/manual preview only |
| SNES / ares | Super Metroid Japan/USA; DKC USA Rev 2 | PCM/manual preview only |
| GBA / ares | Advance Wars USA Rev 1; Aria of Sorrow USA | PCM/manual preview only |
| N64 / ares | Mario 64 USA; Ocarina of Time USA Rev 2; original explorable scene | Original scene verified events/camera/player; retail unknown |
| PS1 / experimental ares | FFVII USA disc 1; Ridge Racer USA | PCM/manual preview only; prior replay failures preserved |
| GB/GBC / SameBoy | Original Sky Dock on DMG and CGB hardware | Native PCM/manual preview; retail not attempted |

Fifteen cold-load local scenarios cover twelve exact retail revisions and three
owned cartridge/hardware scenarios. Ordinary recorded controller recipes exercise
selected prefixes; Super Metroid, Mario 64 and Ocarina run the existing longer
private gameplay recipes. No save root is configured and no save files are read
or written by this probe. Original/manual-overlay/full-preview modes are cycled,
with frozen same-frame native frame/RGBA/PCM FNV-1a digests, available published memory,
and raw-byte Original bus comparisons. Unpublished early memory stays unavailable.
This is not an independent cold-boot replay equivalence or full-state comparison.
Private reports retain exact content/firmware/configuration identities and step
counts; no ROM, BIOS, PCM, memory dumps, images or local paths are published.

Final-source qualification passes **15/15**, totaling **27,698 normal input
steps and same-frame authority digest comparisons**, **27,078 available-memory
comparisons**, and **9,894 Original-bus raw-byte comparisons**. Exact published
memory scopes vary by backend and initialization, as listed below. All native
outputs are 48 kHz float stereo. No native serialized state is compared.

| Selection | Steps | Nonzero PCM frames | Memory bytes / comparisons | Original raw-byte checks |
|---|---:|---:|---:|---:|
| Super Mario Bros. (World) | 1,800 | 1,398 | 2,048 / 1,800 | 600 |
| Super Mario Bros. 3 (USA) (Rev 1) | 1,800 | 1,066 | 2,048 / 1,800 | 600 |
| Advance Wars (USA) (Rev 1) | 1,800 | 1,520 | 262,144 / 1,799 | 600 |
| Castlevania - Aria of Sorrow (USA) | 1,800 | 1,496 | 262,144 / 1,799 | 600 |
| Final Fantasy VII (USA) (Disc 1) | 1,800 | 852 | 2,097,152 / 1,571 | 600 |
| Ridge Racer (USA) | 1,800 | 1,451 | 2,097,152 / 1,571 | 600 |
| Super Mario 64 (USA) | 3,482 | 2,909 | 8,388,608 / 3,433 | 1,199 |
| Super Metroid (Japan, USA) (En,Ja) | 3,122 | 2,752 | 131,072 / 3,122 | 1,199 |
| Sonic The Hedgehog (Japan, Europe, Korea) (En) | 1,800 | 1,800 | 65,536 / 1,799 | 600 |
| Sonic The Hedgehog 2 (World) (Rev B) | 1,800 | 1,800 | 65,536 / 1,799 | 600 |
| Legend of Zelda, The - Ocarina of Time (USA) (Rev 2) | 3,094 | 2,077 | 8,388,608 / 2,985 | 1,199 |
| Donkey Kong Country (USA) (Rev 2) | 1,800 | 1,429 | 131,072 / 1,800 | 600 |
| Original Sky Dock (DMG) | 600 | 593 | 8,192 / 600 | 299 |
| Original Sky Dock (CGB hardware) | 600 | 593 | 32,768 / 600 | 299 |
| Original Signal Relay (SMS) | 600 | 10 | 8,192 / 600 | 299 |

Memory checks use CPU RAM/WRAM/RDRAM as exposed by each selected adapter, not
unpublished hardware registers or full machine state. Early unavailable regions
are omitted explicitly. DMG/CGB rows are owned content on different hardware
configurations; SMS is also owned content. The twelve retail rows are local-only
qualification, not public audio captures or verified retail semantic profiles.

## Performance and limits

Production verification results:

| Configuration/checkpoint | Result | Scope |
|---|---|---|
| Final full Release | **69/69, 237.65 s** | 32 GPU, 14 native-labelled tests; existing 2D/N64/PS1/SameBoy/extraction/reconstruction/replacement/profile/privacy/packaging regressions |
| Final affected Debug | **5/5, 42.48 s** | Audio core, native NES/N64, SDL output, schemas/identities and real Vulkan authoring; Khronos/synchronization validation enabled |
| Final app-free/mock-only Debug | **19/19, 99.13 s** | No desktop/Vulkan/native SDK dependency for the independent engine |
| Earlier complete M21 Debug checkpoint | **69/69, 706.77 s** | Before listener/coordinate/preview expansion; 32 GPU tests with validation, retained as historical evidence |
| Final local content qualification | **15/15** | Twelve retail selections plus three owned hardware/cartridge scenarios, exact scope above |
| Actual audio outputs | **1 case / 35 assertions** | Five 48 kHz outputs, 480-frame periods, mono/stereo/6-channel; switch/failure/injected removal |
| Final profile-check tool | **2/2** | Both exact-bound audio profiles, also checked using packaged tools |
| Packaged Release audio smoke | **Passed** | 34 rendered UI frames and 34 frozen CPU-RAM/RGBA/PCM/frame comparisons, authoring copy, rollback, paused preview and reset |

Final Debug and earlier complete Debug logs have zero observed VUID/validation
errors. Release logs also contain no reported errors; the Release application's
own validation status is disabled/unavailable, so the packaged smoke does not
claim enabled in-application validation. All checked binaries use the unchanged
pinned emulator DLLs. The final native NES mixer measures mean **0.02541 ms**,
p95 **0.0338 ms**, max **0.2522 ms** per approximately 800-frame stereo block.
Its maximum observed asynchronous source-change-to-ready time is **51.2331 ms**;
this excludes subsequent device/acoustic latency.

Final-source sustained streaming measurements use original assets and the M19
statistics implementation, with no concurrent GPU tests/retail processes:

| Measurement | Ten-minute WAV stream | Vorbis stream + paced output |
|---|---:|---:|
| Encoded asset | 105,840,044-byte, 44.1 kHz stereo PCM16 owned WAV | Owned 48 kHz `boss.ogg`, looped |
| Source duration processed offline | 600 s | 600 s |
| Offline wall time | 2.06325 s | 2.15192 s |
| Additional actual-device paced output | None | 30.00154 s |
| Maximum playback working storage | 308,896 bytes | 8,697,504 bytes |
| Process working set before → after | 8,548,352 → 8,560,640 bytes | 17,010,688 → 21,598,208 bytes |
| Measured active voices at end | 2 | 32 |
| Stream starvation / decode failures / queue drops | 0 / 0 / 0 | 0 / 0 / 0 |
| Empty SDL demand notifications | 0 (no device) | 4, not measured hardware underruns |
| Offline last-512-block mixer mean / p95 | 0.05091 / 0.0540 ms | 0.04585 / 0.0531 ms |
| Paced last-512-block mean / p95 / p99 / max | Not applicable | 0.12369 / 0.2126 / 0.3740 / 0.6162 ms |

The Vorbis run's active producer decode/conversion total is **1,015.412 ms**
across its processed source/output; it is not a single callback duration. Its
resident attack WAV decodes in **0.018 ms** and converts in **0.067 ms**. SDL
demand notification callback mean/max is **0.06924 / 4.0 microseconds**, excluding
SDL conversion/device work. Queue plus one period estimates **23.333 ms** at the
sampled endpoint; actual device-switch checks estimate **26.667 ms**. Hardware/
acoustic latency and hardware underruns are unmeasured. The final queue/ring/
cache/voice diagnostics and resource budgets are tested, without claiming
multi-hour stability or process-wide leak freedom.

Logs are retained locally as `out/m21-production-{release,debug,headless}-*.log`,
`out/m21-production-real-device-tests.log`, `out/m21-production-local-qualifications.log`,
`out/m21-production-{long-wav-stream,vorbis-soak}.log` and the packaged-smoke log.
Private JSON reports bind probe/SDK identities and exact local cases. No private
capture, PCM or save is exported by these qualifications.

The source/emulation clock, original PCM count, replacement sample timeline,
async observation-to-ready delay, SDL queue and hardware clock are distinct.
SDL queue plus one reported device period is an estimate, not acoustic latency.
Input queue is capped at 4,800 frames/100 ms; presentation blocks may drop if the
host falls behind, without skipping emulator frames or changing inputs. Empty
SDL demand notifications are not measured hardware underruns. Explicit removal
is event-injected; physical unplugging was not tested.

Game-associated audio freezes while paused. An explicit UI preview may play while
native execution remains paused. Single-step consumes that frame silently;
reset/unload/profile/restore/rewind notifications clear stale voices/event history
and reacquire verified current identity. Fast-forward defaults to mute/freeze and
discarded transients; a normal-output policy is also available. Unsupported native
restore/rewind remain unavailable. Slow storage can delay control-side producer
retirement/shutdown; multi-hour playback and process-wide leak freedom are unmeasured.

## Files and licensing

The final checkpoint contains **838 source files**, with **68 created**, **15
modified** relative to the 770-file M21 baseline, and no deletions. Modified files
are `AGENTS.md`, `README.md`, `DEVELOPMENT_STATUS.md`, `CMakeLists.txt`,
`THIRD_PARTY_LICENSES.md`, `THIRD_PARTY_NOTICES.txt`, `cmake/Dependencies.cmake`,
`cmake/Release.cmake`, `cmake/ReleaseFiles.txt`, `tools/release_package.py`,
`docs/EmulatorIntegration.md`, `src/application/ConsoleSession.cpp`,
`src/application/ConsoleSession.hpp`, `src/application/Main.cpp` and
`src/profiles/ProfileManager.cpp`. These are renderer/interface/build/documentation
changes; emulator integration source is unchanged from the checkpoint.

New engine/public interfaces: `Audio.hpp`, `AudioProfile.hpp`, six `src/audio`
implementation files including the decoder bridge. Desktop additions: `AudioOutput`,
`ConsoleAudio`, `AudioAcceptance` source/header pairs. Existing ConsoleSession/Main
and ProfileManager route audio through those interfaces. New tests cover core,
native observation, output, schemas/identities, explicit private qualification
and benchmarks. New isolated `homebrew/audio-demo`, CMake build/hash verification,
two profiles, schema, 19 original recordings, test fixtures and asset generator
supply controlled content. CMake dependency/build/release files register these;
README, development status, AGENTS, guide/plan/audit/report and notice generator
record the behavior and scope. The private final source inventory lists exact
new/modified files relative to the 770-file baseline.

Only decoder-only dependencies are added: dr_libs
`e381981afa52800b9a3864df548353ff67252fbc` (dr_wav/dr_flac, MIT-0 option) and stb
`6b5799bae8a1fe3792691ef4b72ae26434c3e799` (stb_vorbis, MIT option). Their upstream
files and full license texts are unmodified and hash checked. Required release
notices are generated and reproduced. Existing dependency versions/licenses remain
unchanged. FFmpeg is used locally to encode original fixtures and is not linked
or packaged. No proprietary service or commercial audio is required or distributed.

## Final package and preservation checks

The local release has **309 entries / 308 payload files**, with all manifest
hashes independently verified. Its 19 owned audio assets, original `audio.nes`,
two audio profiles, schema, existing native SDK hashes and reproduced codec notices
match their source identities. Generated profiles/evidence, private saves,
qualification/benchmark/test tools and developer trees are absent. Packaged profile
tools validate both audio profiles; the packaged app executes its owned audio smoke.
No archive is uploaded or published. All six earlier private save payloads match
their baseline SHA-256 hashes after the final qualifications. Every one of the 770
baseline source files still exists; intentional M21 edits are inventoried in the
final private source checkpoint. No emulator/instrumentation source changed for M21.

## Recommended Milestone 22 priorities

1. Qualify a small exact retail audio-state contract using independent gameplay
   evidence; retain candidate confidence until music/SFX identity is established.
2. Improve presentation-only resampling and spatial quality with measured listening
   and latency tests; measure physical output latency and physical hot-unplug.
3. Add longer stress/error-injection runs and nonblocking producer retirement on
   slow storage. Extend accessibility and hands-on authoring validation.
4. Assess upstream public source-separation/state interfaces before any native
   selective or restoration claim. Any new core/interface work requires its own
   authorization and scope review; emulator hardware repairs remain prohibited.

This milestone does not begin FMV/cutscene replacement or promote unavailable
retail geometry, character, UI, animation or audio semantics to verified status.
