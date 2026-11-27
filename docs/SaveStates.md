# Native save states and presentation restoration

Milestone 23.5 integrates existing native serialization. It changes no CPU/device,
serializer algorithm, game, firmware or emulator revision. This feature is distinct
from [battery/save-file persistence](SaveFilePersistence.md). A quick state never
uses a ROM, disc, battery-save or memory-card pathname as its destination.

## Current qualification

Milestone 23.6 corrects the old N64 RAM/availability interpretation and separates
failure phases. See the [investigation](Milestone23-6Investigation.md) and
[current matrix](SaveStateCapabilityMatrix.md). The owned accelerated N64 fixture
restores and continues measured full RAM/telemetry but loses video
(`PRESENTATION_FAILED`). Tested retail configurations are listed separately;
untested content/firmware is `NOT_YET_VERIFIED`. Failure causes remain unconfirmed
because independent standalone state testing was unavailable. No blanket local
failure is presented as a confirmed upstream defect.

SameBoy Game Boy and Game Boy Color buffer round trips pass using the unchanged
owned Skydock program. Pinned ares NES, Master System, Genesis, SNES, GBA and PS1
owned-game tests pass genuine load and continued gameplay checks. Additional
regional aliases, retail configurations and presentation results are recorded
in the [implementation report](Milestone23-5ImplementationReport.md); source
callbacks alone do not qualify them. PS1 disc states are disabled following
failed FFVII and Ridge Racer continuation qualification in both observation modes.

**N64 production native save/load remains gated.** Existing software-mode
comparisons reproduce black/garbled pre-save output: pinned software RDP drawing
handlers are stubs, so matching output does not make this a playable fallback.
The diagnostic tool can select it for investigation; the normal app keeps its
existing accelerated renderer. No serialization repair, GPU command replay,
forced state, timing change or comparison relaxation is made. Original N64
execution/rendering and battery-save persistence remain available.

## Controls and execution ownership

The console's Save States panel offers Quick and numbered slots 1–9, descriptions,
save/load/delete/refresh and compatibility/integrity diagnostics. F2 quick-saves,
F3 quick-loads and F4 opens the panel. F2–F5 are reserved from gameplay bindings;
the panel can reassign the three state keys within that set. Existing UI text/key
capture suppresses shortcuts. Controller shortcuts are opt-in and configurable;
holding their modifier reserves controller input until release. Conflicting
bindings do not execute ambiguous operations.

UI callbacks only queue requests. The console update executes them on the native
backend owner thread between frame calls. SameBoy's bridge rejects running-context
calls, including callbacks. Native ares state calls likewise check owner/running
state. Content changes and shutdown cancel queued requests. Asset/audio/render
workers never invoke native state APIs. Loading discards elapsed scheduling debt
and preserves the user's current paused/running policy.

## Private files and compatibility

Default states live in the existing SDL private user preference directory under
`states`, outside the source/deployment tree, organized by backend/system/game
SHA-256. There is one per-game writer lease. Slot writes flush a newly created
staging file, retain a bounded previous-slot backup, and atomically replace the
slot. Failure retains the current valid slot; a damaged/incompatible existing slot
must be explicitly deleted rather than silently overwritten. Refresh validates
slot integrity; Load validates again before calling the core. No cloud storage,
upload or public state fixture is used.

Compatibility is deliberately strict: exact backend/version/upstream revision,
native serialization marker, system/model, game SHA-256, native-library SHA-256
and configuration must match. Firmware/configuration identity is retained; the
initial battery-file digest is excluded because loading a full native state is
independent of the previous battery file's contents. Other persistence policy
differences remain explicit configuration differences. Unknown game revision is
stored as an empty optional description, never guessed from a filename.

Stored presentation references are IDs for inspection, not automatic profile
activation or native-resource pointers. Version/build mismatches are rejected;
cross-core or cross-revision conversion is not implemented.

## Container version 1

The `.mrrstate` container leaves the native payload byte for byte intact. All
integers in its fixed prefix use little endian:

| Byte offset | Size | Meaning |
|---:|---:|---|
| 0 | 8 | ASCII `MRRSTATE` |
| 8 | 4 | Container version, 1 |
| 12 | 4 | UTF-8 JSON metadata byte count, at most 16 KiB |
| 16 | 8 | Native payload byte count, at most 128 MiB |
| 24 | 8 | Adapter publication byte count, at most 16 MiB |
| 32 | 64 | Lowercase ASCII SHA-256 of metadata bytes |
| 96 | variable | JSON metadata, native payload, adapter publication, in order |

Metadata contains the exact compatibility identity, UTC Unix-millisecond save
timestamp, frontend native-step frame number, optional revision/slot/description/
profile ID, and independent SHA-256 hashes of native and adapter bytes. Unknown
or duplicate fields, invalid types/lengths/identities, truncation, trailing bytes
and checksum mismatches fail validation. Native formats are not translated.

The adapter publication is versioned and contains dimensions/boundary plus the
last actual published native RGBA image. The core's serializer may omit its
frontend framebuffer. Restoring this cache is explicitly a frontend publication,
not synthetic CPU/device state. Native PCM queues are cleared after load rather
than replaying already-heard samples. No Vulkan handle, animation pointer or
reconstructed geometry is serialized in this container.

Hashes detect accidental corruption, not malicious authorship. Private states
must be trusted local files; validating this wrapper does not harden upstream
native deserializers against deliberately forged native hardware fields.

Native saving can synchronize the upstream core by its own public API. PCM emitted
during that synchronization is delivered through the existing output/mixer; it is
not silently dropped or stored for replay. While paused it is held in a bounded
frontend queue until resume. No hardware or serializer timing is changed.

## Load transaction and presentation

The frontend checks the container before native mutation, saves a genuine native
recovery checkpoint, invokes the native loader and checks its result. Failed loads
attempt restoration of that checkpoint. Upstream loading is not assumed atomic;
if recovery fails, further scheduled execution is blocked. Reset/reload is then
required. No hand-written register/RAM restoration is used as a fallback.
For ares, uncertain failed-load state also disables persistent-save writes until
genuine recovery succeeds or content is reloaded. Reset cannot silently lift that
quarantine; close/reload discards the uncertain in-memory state without committing
it to the battery file. Successful normal state loading may restore emulated SRAM;
later ordinary game persistence follows that restored gameplay state.

A restored timeline gets a new frontend generation. Existing decoders, geometry
and sprite tracking, animation, camera smoothing/overrides, interpolation, HUD/
dialogue, suppression decisions and transient effects are invalidated. Current
authored profiles/assets/drafts are retained and re-evaluated. Native original
video remains available while telemetry/geometry is incomplete. A synchronized
native state can land during a game's telemetry update; the existing decoder's
guard remains authoritative and replacement waits for a fresh committed packet.

Audio clears queued output, obsolete asynchronous requests and one-shot history,
then re-evaluates restored verified IDs. Exact native music playback position is
not inferred; mapped replacement music restarts at its configured beginning/loop
policy when no reliable position exists. Native original audio remains owned by
the core. Cinematic video/subtitles seek only from a verified source timeline;
unanchored or authored clocks use Original until a fresh qualified start. Weather
and lighting are re-evaluated; particles/decals reset rather than pretending to
restore an unavailable exact simulation history.

## Bounded history foundation

Opaque genuine snapshots can be retained in memory with byte/count bounds.
The experimental UI checkpoint history is opt-in, targets one capture per 60
native frame calls, has a 64 MiB/60-snapshot ceiling and disables expensive captures
above 40 ms. It uses the same safe native load transaction, not a new serializer.
This is checkpoint restoration infrastructure, not a claim of smooth universal
continuous rewind. Only actually executed backward-restoration tests can qualify
its individual native configurations. N64 and PS1 disc states remain excluded. The five owned Vulkan scenarios also
execute a genuine backward in-memory checkpoint load and compare earlier full
RAM and native frame number; this still does not qualify smooth continuous rewind.


## Rebuilding the integration SDK

The old ares integration DLL lacks the newly used state entry points. Rebuild
`cmake/AresNative` from the exact existing v148 source and observation overlays,
then set `MRR_ARES_SDK` to that build directory. Its `mrr-state-interface.txt`
marker is required by configuration. This changes our integration binary, not
upstream core sources, dependency versions or serializer algorithms. SameBoy's
existing DLL is reused. States also bind the actual native DLL SHA-256, so another
native build is conservatively incompatible even at the same revision.
