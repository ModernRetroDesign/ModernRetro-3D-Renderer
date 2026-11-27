# Pinned native save-state API audit

**Current interpretation (M23.6):** see the
[failure investigation](Milestone23-6Investigation.md) and
[capability matrix](SaveStateCapabilityMatrix.md). Owned accelerated N64 has
matching measured RAM/telemetry continuation with missing video. The old test
mistook missing video for unavailable RAM. Corrected host flags and adapter
publication handling preserve the independent observations. Retail outcomes are
qualified separately, and unknown content/firmware is `NOT_YET_VERIFIED`.
Native API success is distinct from visual/gameplay qualification. Local N64/PS1
failure causes are unconfirmed, without an independent standalone state result.
The historical `UPSTREAM_EMULATOR_LIMITATION` labels below are not established
attributions. Original failed evidence and numerical M23.5 results are retained.

This records source interfaces and executed qualification separately. All native
upstream sources remain unchanged. New bridge code invokes public interfaces;
the integration SDK is rebuilt at the same pin and the old SDK is preserved.

SameBoy 1.0.5, revision `ea667ad79aa28409f034b1fd6da7304e1844750d`, exposes
`GB_get_save_state_size`, `GB_save_state_to_buffer`, `GB_load_state_from_buffer`
and `GB_get_state_model_from_buffer` in `Core/save_state.h`. Save/load enforce
`GB_ASSERT_NOT_RUNNING`. Calls must execute on the existing backend's owner thread,
outside `GB_run_frame` and all callbacks. The public buffer format is retained,
including its upstream BESS section; no substitute serializer is allowed.

ares v148, revision `0aafd85789215e84e1e43415c07d4c88461b7899`, registers public
`Node::System::serialize(bool)` / `unserialize(serializer&)` for all currently
integrated families. Their embedded serializer markers differ:

| Family | Pinned marker | Source registration | Measured support |
|---|---|---|---|
| NES/Famicom | v153 | fc/system | NTSC NES, Famicom and PAL NES genuine owned round trips/continuations pass |
| Master System/Mark III | v131 | ms/system | Both genuine owned round trips/continuations pass |
| Genesis/Mega Drive | v145 | md/system | Both genuine owned round trips/continuations pass |
| SNES/Super Famicom | v146; PPU accuracy flag | sfc/system | Both genuine owned round trips/continuations pass |
| GBA | v148.7 | gba/system | Genuine owned and two local retail RAM round trips pass; output limits recorded separately |
| N64 | v152 | n64/system | Production gated; owned accelerated case PRESENTATION_FAILED; tested retail RAM/video outcomes are scoped in the M23.6 matrix; software RDP drawing is unimplemented |
| PS1 | v148 | ps1/system | Owned EXE round trips/continuations pass; measured discs CONTINUATION_FAILED with the tested BIOS; untested configurations NOT_YET_VERIFIED and gated |

SameBoy DMG and CGB each pass genuine save/load/continue tests. There is no shared capability assumption between their native models.

The public synchronized form is the durable-state candidate. Unsynchronized
states on coroutine systems include native execution stacks and are unsuitable
as portable persistent containers. The public synchronized API can itself run
cores to their upstream synchronization points; measure its effects rather than
altering that algorithm. N64/PS1 implementations differ from the coroutine cores.
N64's external renderer state and PS1's renderer refresh require actual tests;
callback presence is insufficient evidence of complete graphics restoration.

The ares reader can expand its buffer while reading, so an upstream success return
alone is insufficient to detect truncation. Validate the enclosing length/hash
first, constrain payload size and check native consumption. These checks do not
turn upstream parsers into safe interpreters of intentionally malicious states.
Do not parse or repair native hardware fields. Rollback is an attempted public
native load of a genuine checkpoint, never a guaranteed byte-level transaction.

Current execution, native callbacks and borrowed snapshots are synchronous on the
console update owner thread. Asset preparation and SDL audio operate independently
and must not touch state APIs. Queued UI/shortcut requests execute before further
native steps, invalidate publication generations, and cancel on content changes.
Current cartridge persistence is separate: ares SNES/N64 managed private saves and
existing battery import/export remain unchanged; PS1 memory-card persistence is
not thereby introduced. No production native rewind exists before this milestone.

Each ares owned test saves after ordinary native initialization/movement, advances
24 right/jump input steps, restores three times and compares each continuation's
entire exposed main RAM and decoded player state. Regional-only telemetry probes
use the exact unchanged owned program, without pretending a regional rendering
profile exists. SameBoy tests cover both DMG and CGB models. Renderer acceptance
adds genuine Game Boy, native HUD, audio, verified-clock cinematic and PS1
baked/skeletal restoration. These scopes do not imply whole-game retail support.

Native frontend output is measured independently from CPU/gameplay restoration.
The six primary ares owned runs show 0/72 resumed-video differences for SMS, MD,
SNES and GBA, 3/72 for NES and 0/72 for PS1 in the final native checkpoint; PCM publication differences also occur.
No raw PCM/full-hidden-state equivalence is claimed. The native hardware and
serializers are unchanged. The adapter restores its last actual published video,
clears old output queues and forwards any PCM emitted by upstream synchronized
saving (observed 2 MD / 6 GBA float samples in this checkpoint). These samples are
transient frontend output, never file/history payload or synthetic native state.

### Historical M23.5 failed measurements (interpretation superseded above)

N64 direct public-API reproduction uses owned ROM SHA-256
`88e9918ce849728b877b6a509b8ef60f23346d69a14304d15e42868a00e188d2`, a normal
30-step prefix (18 neutral then 12 right/analog), save, then 24 right/jump steps
before and after load. Immediate full 4 MiB RDRAM matches; all 24 subsequent
RAM/availability and native-video observations differ, with nine PCM differences.
Existing graphics observation disabled gives the same result. Stock upstream
frontend with all compiled observation hooks absent is not executed. The
[upstream GPU serialization issue](https://github.com/ares-emulator/ares/issues/2509)
is related evidence, not a proven diagnosis of this local difference. Classification
is `UPSTREAM_EMULATOR_LIMITATION`, with cause uncertain (D); no core repair,
pipeline command reconstruction, synthetic state, upgrade or comparison relaxation
is attempted. Original N64 and existing battery-save integration remain available.


PS1 disc qualification (`UPSTREAM_EMULATOR_LIMITATION`, uncertain cause D) uses
fresh normal BIOS/disc startup, 1,800 ordinary input steps (Start at 240/720,
primary at 480/960), a genuine synchronized save, 60 right/jump continuation steps,
and two loads with the same continuation. FFVII Disc 1 content SHA-256
`7708ae170f1cd3c55f21703d66001d33d4ba1980556f709228bf231f34e4c019`
and Ridge Racer SHA-256
`5329eafe1d9456b95609cc134678e16173fb85538bab89a35ca58d1f7cdfe537`
both restore immediate full 2 MiB RAM and frame number. Subsequent RAM/availability
differences are 49/60 then 48/60 for FFVII, and 5/60 then 3/60 for Ridge Racer.
Capture-off controls reproduce the failures. This is a failed state-continuation
qualification, not evidence that either original game is broken. Stock frontend
with every compiled hook absent is not tested, and the serializer/disc/frontend
cause is unproven. All disc states are conservatively unavailable through the
production adapter; original experimental PS1 play and qualified owned EXE states
remain available. No CD/device/serializer repair or relaxed comparison is applied.
Retail graphics/audio semantic restoration is unavailable without verified source
profiles; use Original fallback. Failed pre-gate measurements remain private.
