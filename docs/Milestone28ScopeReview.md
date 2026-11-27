# Milestone 28 scope review

November 24, 2026. This reviews M28 changes against the preserved M27 source
checkpoint, not against the much older Git HEAD. M27.5 remains incomplete and its
native PS1 crash investigation is not resumed. No new commercial games are used
for renderer qualification. All original fixture files and historical failures
remain private and retained.

## Classification

| Scope | Class | Reads | Writes |
|---|---|---|---|
| Vulkan cache, startup diagnostics, CRT, display format observations | A | Project shader words, actual public Vulkan/SDL capabilities, steady clock | Renderer resources, validated private cache/diagnostic files |
| Offline photo camera, bookmarks, object visibility | A | Immutable captured scene/geometry/source identities | Derived project presentation/history, private viewpoint metadata and photos |
| Bounded AVI recording and renderer readback | A | Completed presentation images and copied PCM | Two renderer readback slots, bounded CPU queues, raw RGB/PCM AVI and private metadata |
| Main startup and project preferences | B | Host startup phases and renderer preferences | Bounded host timing notes, private renderer draft through existing project history |
| ConsoleSession project binding and monitor notifications | B | Existing project/UI callbacks and SDL window events | Renderer preferences/resize request only |
| ConsoleAudio observer binding | B | Existing final mixed-output delivery | Registers the read-only host output observer only |
| AudioOutput observer and epoch | B | Const final stereo PCM after successful SDL delivery, queued byte estimate, steady host clock | Private observation callback/epoch and copies owned by recording |
| Original NES/GB recording diagnostic | B | Existing public frame/RAM/video/PCM views, ordinary input/step sequence | Copied textures and private traces/AVI; no states or extra steps |
| Optional FFmpeg encoder tooling attempt | D, isolated | Same pinned source archive | Private failed build tree; unverified helper variant archived; production helper files restored exactly |

No class C emulator behavior change is introduced. Upstream source, the 24 ares
overlays, media derivations, pins, native serializers, games/firmware and existing
production state/disc gates are not edited. Persistent N64 and retail/disc PS1
machine states remain unavailable. Normal game-progress saves/cards are unrelated
to renderer recording and are not imported into a recording or cache.

## Host integration review

The private `integration-review-01` diff records show only timing scopes,
presentation-preference bindings, the new host observer and display-change
notifications in the existing native-session host files. Main/ConsoleSession's
scope hashes are refreshed only after this review; the newly observed host audio
files are added to the same review gate. These are project-owned interfaces;
there is no new upstream source instrumentation or private hardware-state access.

Audio observation occurs after the existing `SDL_PutAudioStreamData` succeeds.
The callback cannot mutate its const input. Its exceptions are contained and
cannot change the result of device submission. Existing mute, pause, device,
overflow, mixing and emulator execution calls retain their order and arguments.
Output clear/device replacement increments a separate observation epoch. The
recording sample clock preserves continuous accepted samples within an epoch;
host/queue timestamp jitter is measured, not converted into repeated PCM holes.
Epoch changes and measured clock errors over 100 ms re-anchor the private capture
timeline. That tolerance is not a physical audio/scanout latency guarantee.

The video path reuses the existing frame fence. Completed readback is copied on
the renderer owner; HDR conversion uses bounded CPU-owned memory and an exact
lookup. BGR24 encoding/container writes run on a worker. It never owns a core,
calls a native state API, requests extra
steps, modifies native images, or invents fresh source publications. CFR held
images are explicitly recorded as output duplicates, distinct from native video.
Editor exclusion uses a compatible renderer load pass and explicit transfer/
attachment barriers; both failed validation attempts and successful corrections
remain in the evidence history.

## Evidence and remaining limits

Unit tests verify original PCM remains unchanged, rejected/paused output is not
observed, ordinary AVI pause/failure behavior, and actual independently decoded
frames/audio. Short GPU recordings pass Vulkan synchronization validation and
independent pixel/clock checks. This does not substitute for long recordings,
real devices or a complete green Release/Debug campaign. Final regression
outcomes are reported separately.

The source gate checks **87 reviewed interfaces, 24 unchanged
overlays, 3,633 unchanged ares and 637 unchanged SameBoy files**, plus verbatim
pinned N64/SNES/MD/GBA media metadata. Four negative cases reject prohibited or
unreviewed changes. Hash agreement is a review gate, not behavior-equivalence proof.

Six fresh processes run 180 ordinary input/step calls on the existing owned
NES/Game Boy fixtures: two recording-off controls and one on/pause/resume per
system. All within-step frame/RAM/video/PCM before/after render checks pass.
NES complete 2-KiB CPU RAM and publication/audio traces match across all three.
Game Boy complete 8-KiB WRAM differs from step 0 in off/off and on/off, before
recording activation; native video, PCM, inputs and frame boundaries match.
Classification: **UNCONFIRMED_COLD_INITIALIZATION_VARIATION**, strict byte
difference without established gameplay impact or recording cause. No RAM
normalization, forced RNG/init, emulator repair or new crash investigation.
The public repeat test retains strict observations and reports differences
rather than manufacturing equality.

The Debug compiler C1902 failure and MSYS object access denial are preserved.
No debug-information/compiler repair, permission change, security bypass, native
memory manipulation, emulator workaround or comparison relaxation is attempted.

## Continuation review

The buffered-pause correction is **class A**: `Session::pause` reads the private
recording clock and queued copied PCM positions, trims only unencoded private
samples at/after the cut under the same mutex, and counts them as trimmed. It
never reads/writes a core, source memory, original PCM, SDL audio queue, hardware
clock, game/firmware data or native state. Already encoded audio is not rewritten;
the edge has at most one-video-frame quantization. Exact decoded 30/60-FPS frame
and mid-frame cuts retain immutable input arrays. Actual paused SDR/scRGB movies
also pass the unchanged 50-ms marker comparison.

New HDR resize/restart and cache paired benchmarks are **class A test/observation**.
They use actual Vulkan output/SDL window interfaces and the existing emulator-free
viewer. They do not fake surface support, toggle OS HDR settings, override driver
timing or introduce native execution. Physical panel calibration and an actual
SDR-only fallback configuration remain unverified. The balanced benchmark seed
controls process order only; it is unrelated to emulator initialization or RNG.

No class B interface, upstream source/overlay, dependency pin, serializer or
production state/disc gate changes in this continuation. The previous full
pinned-source evidence and all failed test/build artifacts are retained.
