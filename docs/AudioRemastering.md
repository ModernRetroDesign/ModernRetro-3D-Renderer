# Audio remastering

Milestone 21 adds a presentation audio engine. Emulator execution, sound hardware,
memory, original samples, save files and dependency revisions remain authoritative.
Original audio is the default. The implementation uses existing read-only PCM,
memory and verified decoder outputs; there are no new emulator hooks.

## Use and authoring

Load a cartridge and expand **Audio remastering** in the existing console panel.
Run `ModernRetro3dRenderer --audio-demo` for Signal Audio, or the existing
`--console-demo n64` for the explorable spatial scene. The exact-bound original
Signal Audio and N64 spatial profiles are discovered
automatically. Other games retain original sound until an appropriate profile is
prepared. Select an output device, adjust buses or return to original audio at
any time. A failed device choice retains the prior output.

The authoring section assigns owned/licensed assets, source region/offset/width,
verification evidence, music IDs, effect counters, canonical loop points, fades,
authored positions and bus/environment settings. The complete JSON editor exposes
intro/outro assets, variants, native decoder event mappings and spatial source
observations. **Validate, save private copy and activate** writes a new copy under
`profiles/generated/audio`, prepares its resources asynchronously and replaces
the active presentation only after validation succeeds. Existing public profiles
are not overwritten. Generated profiles are ignored by Git and excluded from
release packages. Use a new copy ID instead of replacing an existing draft.
The atomic no-replace commit requires filesystem hard-link support; unsupported
filesystems fail safely instead of replacing an existing file.

Preview is an explicitly requested overlay. Its interface bus may play while
emulation remains paused. It does not establish a verified game event. Preview
playback is bounded to 30 seconds; returning to original audio stops it. Ordinary
game-associated music and effects follow emulator pause. One independent UI preview
stream never replaces the game music slot or borrows a source music ID; all
32-bit source IDs remain valid. Stale asynchronous preparations are discarded,
and the latest verified request is dispatched without advancing emulation. The panel shows device,
queue, stream, voice, track, fade, loop, source/evidence and timeline diagnostics.

The read-only candidate option computes RMS/peak energy, a bounded correlation
fingerprint, zero-crossing features and a coarse mono power-spectrum centroid
locally. Licensed resident assets may be used as an explicit correlation reference.
The 256-point feature is a candidate descriptor, not a calibrated spectrum analyzer.
**Save private candidate evidence** stores binding/frame/generation, scalar
features and candidate-only confidence under `profiles/generated/audio-evidence`;
it exports no PCM or fingerprint samples. It does not assign music/SFX IDs,
infer channel separation, trigger replacements or export commercial audio. Use
the existing Game analysis workspace (F9) to investigate source state across
controlled observations, verify a specific field against evidence and author a
binding. A changing RAM byte or waveform feature alone is not verified identity.
Numeric observations are unsigned 1-, 2- or 4-byte fields with explicit little
or big byte order. Verified decoder events can supply already interpreted 3D
coordinates; raw signed/floating position formats need an appropriate decoder.

## Architecture and ownership

`audio::Decoder`, `Clip`, `Stream`, `Engine`, `Profile` and `Remaster` belong to
`mrr_core` and have no renderer, Vulkan or native-emulator dependency. The
existing desktop output is replaced by one `audio::Output` SDL3 AudioStream;
there is no second sound-device manager or competing SDL mixer.

```
existing emulator mixed PCM ───────────────────────────────┐
read-only source observations → verified profile events ─┐ │
owned/licensed files → background decode/rate conversion ├─┴→ buses → SDL output
decoded camera / verified positions → listener / panning ┘
```

Native PCM is borrowed only during the existing frame's observation lifetime.
Replacement music is decoded on producer threads into bounded stereo rings.
Resident effects use immutable shared clips. Mixing runs on the presentation
thread before queueing audio. `Engine::render` opens no files, allocates no memory
and releases no decoder resources. Stream startup/profile preparation is outside
mixing and asynchronous in the desktop. Control transitions and shutdown may
wait for a retiring producer to finish its bounded read; slow storage remains a
presentation responsiveness limitation, not a reason to change emulation timing.

Stream startup rechecks the prepared asset's confined path, size, timestamp and
decoded metadata. Changed assets fall back to original audio until the profile
is reloaded. Keep a file stable while it is playing; concurrent in-place editing
of an open stream is not a supported authoring workflow.

The SDL callback records only demand-notification timing/counters. It performs
no decoding, file access, memory allocation, profile work or emulator calls.
Device conversion/resampling remains SDL's responsibility. Enumeration and
selection were tested on actual mono, stereo and six-channel outputs. Explicit
logical-device removal reopens system default; SDL manages migration of default
devices. Automated removal testing injects the event; physical unplugging was
not performed.

## Modes and suppression

| Mode | Original output | Replacement output |
|---|---|---|
| Original | Retained; unity-gain input samples are copied exactly | Inaudible |
| Full replacement | Entire original bus muted, including unmapped effects | Mapped/explicitly authored playback |
| Selective music | Requires verified separated music and unrelated-effect buses | Music replacement only with that capability |
| Overlay | Retained | Explicit additive playback; duplicates can occur |

All current native adapters expose final mixed stereo only. Native selective
suppression is **unsupported**, even for the original homebrew with known music
IDs. Profiles cannot override this gate. The controlled application-bus test
checks preservation of separated effects; it is not a native separation claim.
Missing/invalid resources reject activation or fall back to original sound.
Unmapped or candidate-only music observations retain original audio. No channel
registers, APU/SPU state, synthesis code, RNG or observed memory are changed.

## Formats, conversion and resource limits

WAV, FLAC and Ogg Vorbis use unmodified vendored decoders. Opus-in-Ogg, MP3 and
other formats are rejected. Decoder metadata must describe a finite positive
duration, 8–192 kHz and 1–8 channels, with at most 12 hours and a 1 GiB encoded
file. WAV/FLAC allocations have an 8 MiB decoder budget; Vorbis uses an 8 MiB
arena. Files requiring more fail safely. Metadata-free/unknown-length streams
and live network streams are not supported.

Mono is duplicated to stereo. Multi-channel assets use a documented generic
even/odd channel average, not an ITU surround downmix. Asset conversion uses
linear interpolation at 48 kHz. Integer rational phase prevents accumulated
44.1-to-48 kHz drift. The linear converter is not a band-limited mastering
resampler; higher quality conversion is a future presentation improvement.

Limits include 32 voices, two game music streams plus one independent UI preview,
one pending stream request,
32,768 stereo output frames per stream, 4 MiB per resident clip, a 16 MiB resident
asset registry, 64 assets, 128 music mappings, 64 effect-counter mappings, 32
decoder-event mappings and eight explicitly listed effect variants. Separate
intro/loop decoding can hold two decoder budgets within one stream. Temporary
validated-profile preparation can coexist with the previous active profile.
Playback diagnostics deduplicate shared clip storage; process-memory measurements
also include SDL, codecs, allocator and operating-system overhead.

SDL input queue depth is capped at 4,800 stereo frames (100 ms). If presentation
falls behind, audio blocks may be dropped; emulator frames and inputs continue
unchanged. Decoder starvation counts missing output frames. Empty SDL demand
notifications are separately reported and are **not** measured hardware underruns.

## Music, effects and environment

Music supports start, stop, changes, pause, resume, source-frame seek at stream
creation, whole-track loops, an intro before a loop, separate intro/loop files,
optional outro assets on a verified stop, finite/infinite repeats, linear and
equal-power fades, and bounded interrupted crossfades. Separate intro/loop files
must have the same decoded rate and channel count. Loop ends are exclusive;
profile seconds/milliseconds are canonicalized to decoded source frames and
checked against actual metadata. Codec granule/padding handling is delegated to
the pinned decoder and tested with actual encoded assets and seeks. An arbitrary
poorly chosen loop point can still click; the system does not invent a repair.

Repeated source music state does not restart a track. Effect counters accept
normal unsigned wrap, baseline after discontinuities, discard excessive historical
deltas and support cooldowns. Verified decoder events use explicit event IDs and
decoder identity; animation state alone never triggers audio. Effects support
concurrency, pitch, priority, collective instance limits, looping and authored
variant cycling. These presentation choices never change a game's RNG or actions.

Original, music, effects, ambience, interface and master buses have smoothed gains.
The final replacement/overlay mix is clamped for bounded output. Original unity
mode preserves original samples before SDL's existing output conversion.

Spatial presentation uses existing `Vec3` and camera conventions: listener
position/forward/up, equal-power stereo pan and bounded distance attenuation.
Profiles choose the presentation camera, a player object from an exact qualified
FrameState decoder (with evidence), or an authored fixed listener. Missing player
or camera data uses the authored fixed fallback and reports it. World coordinates
follow the listener basis; camera coordinates use right/up/forward offsets;
screen coordinates use normalized horizontal position independently of the listener.
Read-only position fields may subtract verified scroll fields before scale/origin
conversion. Music and UI are non-positional by default; profiles may explicitly
spatialize music and mapped UI effects.
Source positions must be verified observations or explicitly authored locations.
Unknown positions retain non-positional sound. Native decoder event positions
are used only by exact-bound verified mappings. Camera/listener presentation never
writes the game's camera. The spatial toggle provides a non-positional fallback.
There is no HRTF, physical occlusion, Doppler or realistic acoustic simulation.

Ambience is explicitly authored per profile. A looped ambience bus, replacement
low-pass and bounded feedback delay provide basic environmental presentation.
Whole-track and interrupted ambience crossfades retain at most two ambient
voices. Music mappings may select a resident ambience asset when their verified
source state changes. The Signal Audio profile assigns authored indoor, forest,
industrial and wind textures to its known menu/level/boss/victory states; this
is a presentation choice, not an inferred physical room. Rain, water, cavern
and underwater textures are also available for explicit authoring.
Interface audio bypasses environmental filtering. Available assets are original
mathematical textures, not claims about a retail game's environment. Retail room,
scene, water, cavern or other semantics remain unavailable unless verified.

## Clocks and discontinuities

Emulation retains its original rational frame schedule. Normally original PCM
frame counts advance the presentation mixer. If a backend provides an empty PCM
block, a rational frame-rate accumulator advances replacement presentation only;
it does not manufacture native sound or alter execution. Render interpolation
and Vulkan presentation do not drive the audio sample clock.

The SDL device consumes queued 48 kHz presentation samples at its own converted
rate. Queue depth plus one reported device period is an estimate, not acoustic
latency. Source observation, asynchronous track readiness, queue delay and device
period are distinct costs. Diagnostics report the replacement timeline; current
native track sample position is unavailable.

Pause freezes game-associated voices and clears queued device audio. Single-frame
stepping observes events and consumes that frame's replacement samples silently.
Reset, unload, profile change, rewind/restore notifications increment a generation,
clear stale voices/event history and reacquire current verified music identity.
The default fast-forward policy mutes/freezes game-associated presentation and
discards transient effects; analysis replay/trials use it. The engine also exposes
a normal-output policy; no policy changes emulator scheduling.

No current native adapter exposes save-state restoration or rewind. The audio
discontinuity API is tested with controlled notifications, not fabricated native
save states. Critical native acceptance E is unavailable. Existing replay failures
and strict comparisons are preserved.

## Original demonstrations and licensing

[Signal Audio](AudioHomebrew.md) is a new original NES program with native APU
output, four source-defined music IDs and accepted attack/jump/damage/pickup/menu
counters. Its exact hash is independent of all prior fixtures. The spatial profile
also works with the **unchanged** existing N64 homebrew, using its verified camera,
decoder events and an explicitly placed ambient source. Neither demonstration
establishes universal retail audio identity or native selective suppression.

Replacement recordings and test tones use the project MIT license. dr_wav/dr_flac
are pinned to [dr_libs e381981](https://github.com/mackron/dr_libs/tree/e381981afa52800b9a3864df548353ff67252fbc)
(MIT-0 option); Vorbis is pinned to [stb 6b5799b](https://github.com/nothings/stb/tree/6b5799bae8a1fe3792691ef4b72ae26434c3e799)
(MIT option). Exact unmodified file hashes and upstream alternative license texts
are vendored; the existing release-notice generator reproduces their notices.
Existing dependency licenses, SDKs, revisions and core instrumentation remain
unchanged. FFmpeg is only a local fixture-encoding tool, never linked or packaged.

See the [Milestone 21 implementation report](Milestone21ImplementationReport.md) for executed acceptance, per-console
capabilities, timing measurements and regression results. Private retail PCM,
ROMs, firmware, captures, paths and save files are not included in public assets
or release packages.
