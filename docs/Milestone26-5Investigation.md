# Milestone 26.5 — PS1 presentation and regression investigation

November 24, 2026. The pinned ares v148 core, original programs, BIOS and all
production state restrictions are preserved. This report concerns normal cold
execution and peripheral media. It does not supersede the separate
[M23.7 state-continuation findings](Milestone23-7RootCauseAnalysis.md).

## Classification

| Finding | Established result | Cause / remaining uncertainty |
|---|---|---|
| Original two-disc counter image | `UPSTREAM_EMULATOR_LIMITATION`, bounded to the measured native configuration: an independently built frontend without project graphics hooks also publishes the bad image before any swap | Native presentation symptom independently reproduced; exact hardware-emulation defect versus fixture/BIOS interaction is unconfirmed. No core repair is proposed |
| Adapter conversion and original Vulkan presentation | `IMPLEMENTED_AND_VERIFIED` for the measured stages: exact native conversion equals adapter pixels; whole Vulkan source viewport equals adapter pixels | No adapter/renderer corruption demonstrated. This is not certification of every startup or output mode |
| M26 direct-bridge PS1 counter-image failure | Native image mismatch after successful original card/progress telemetry; historical failure retained | Old pixels/complete native state were not retained. Do not assign the separate disc symptom as its proven cause |
| M26 disc read-child nonzero exit | Historical process failure retained, still unclassified | Old harness lacks numeric exit status and adequate artifacts; a native crash, lifecycle defect or card corruption is not established |
| M26 project-performance timeout | Historical 180-second timeout retained; concurrent Debug compilation was present | Resource contention is a hypothesis, not a demonstrated causal finding. The workload and timeout are unchanged |
| New strict SNES cold-process RAM controls | Strict byte differences at call 1, also with the preserved old binary compared to itself | Pinned core initializes WRAM with time-seeded low entropy. Fixture-initialized 40 bytes and measured native video/audio/boundaries match. No gameplay failure or observer-induced mutation established |

No confirmed production integration defect has been found by the comparisons
above. Corrections during this investigation concern the **new diagnostic
frontend setup**: default native disc allocation, normal CUE path separators,
and retained setup errors. Those were not defects in the production loader.
Failed diagnostic builds/setup attempts remain evidence, not emulator failures.

## Controlled native comparison

The content is the unchanged original two-disc Mode-2/Form-1 fixture, disc
identities `d00e26293cd47f4426e253507e36569b57004671862a0021a832fecc30efd61e`
and `8dd0ca584d396e2756ad00f30db0b1cc3fc47efe60f06bdb47125e6f9b9c9d0b`.
Normal NTSC-U BIOS identity is
`11052b6499e466bbf0a709b1f9cb6834a9418e66680387912451e971cf8a1fef`.
Both frontends use one digital controller and two normal 128-KiB cards mounted
before power. Blank cards use the upstream formatter. Read/continuation phases
use immutable copies of the actual prior game-generated cards.

`presentation-pair-02.private.json` retains six integrated processes: write,
fresh read and saved-card disc-one continuation, graphics capture on/off. Each
trace records original input masks and every ordinary native run boundary.
`independent-pair-03.private.json` retains six separate cold processes replaying
those exact sequences and native tray actions. There are no state calls,
seed assignments, game changes, waits for a preferred image or GPU flushes.

The standalone frontend compiles verbatim pinned core sources and omits all
project graphics/snapshot hooks. Only the existing synchronous **frontend video
publication** header is reused to match callbacks; the upstream PS1 GPU worker
remains threaded. It is not the official desktop application. Validation-only
host filesystem work between adapter tray operations has no native counterpart.
CPU/RAM entropy and worker scheduling are not artificially aligned. The first
standalone saved-card continuation completed without competing compilation;
later replay phases overlapped the application rebuild. This host-load delta
is retained rather than described as an identical execution environment.

All six standalone processes completed their recorded sequences. **29/30**
stage observations failed the unchanged counter oracle; the remaining saved-card
read startup displayed the correct counter. Exact cold-process native pixel
differences remain in each trace. They are not masked or treated as proof of
broken gameplay. One telemetry row per process differs; full stage progress,
sector results and card behavior must be considered separately from that strict
early boundary difference. All **30 retained stage telemetry arrays** match
their integrated counterparts exactly; that bounded observation is not complete
hidden CPU/device equivalence.

The raw helper's `nativePixelDifferences` field includes a strict representation
mismatch for **229 rows with no native image on either side** (empty-image hash
versus absent image). Those booleans/counts are preserved, not silently changed
to passes. `independent-classification-01.private.json` separates them from
actual available-image comparisons: no availability differences; the first
available pixel difference is **run 647**, during BIOS execution, in every
pair. The sole telemetry difference is **run 1**, before owned-program telemetry
is valid. These early cold-start differences do not establish broken gameplay.
The later failed counter contract remains independent, meaningful visual
evidence; RAM/telemetry equality alone never overrides it.

The final rebuilt diagnostic frontend was also replayed in a separate quiet
saved-card continuation (`quiet-independent-01/result.private.json`). It records
binary/BIOS/configuration/input/card identities, **1,001 rows**, matching
telemetry at all seven tray/read stages and failed counters at **7/7** stages.
GPU mode remains `CopyToVRAM` and draw bounds zero. This repetition used no
competing build or native/GPU test and confirms the bounded native symptom
without relying on the partially contended six-case campaign.

## Earliest observed failure and device categories

In the integrated capture-off saved-card continuation, original program
telemetry first appears at **run/snapshot 925**, native publication **696**.
The source callback is accepted at that run. The original game reports loaded
progress 3 and its first loop; native draw-area bounds remain all zero and GPU
mode is **1 (`CopyToVRAM`)**. This is an early device observation, not by itself
a completed-scene oracle. The first settled strict stage is
**before-any-tray-change**, after the original marker read and normal input
sequence; its counter pixels are wrong. Later eject/insert operations cannot
be the origin of a failure already present at that stage.

| Integrated phase, each capture on/off | First settled pre-tray run / snapshot | Accepted native publication | Result |
|---|---|---|---|
| Blank-card write, three original saves | 1020 | 791, publication run 1020 | Counter 3 in original telemetry; source/adapter counter image fails |
| Fresh read booting disc two | 948 | 719, publication run 948 | Original card progress and disc-two marker succeed; counter image fails |
| Saved-card continuation booting disc one | 948 | 719, publication run 948 | Card progress and disc-one marker succeed; counter image fails before eject |

At failing stages, the upstream callback is 320×240 and equals the adapter's
RGBA conversion exactly. Published VRAM sample centers (when graphics capture
is enabled) also fail the counter pattern. Capture-off VRAM is unavailable,
not synthesized or described as zero. The original CPU still records progress
3, successful card operations and reads of both disc markers; loop progress
continues without a reset after reinserting the previous member.

The unchanged pinned GPU source gives a plausible mechanism to investigate
upstream: GP1 soft reset clears the GP0 queue/draw state without explicitly
assigning `io.mode=Normal`, while GP0 words in transfer mode are consumed as
image-transfer data. The original fixture submits draw-area initialization.
The observed zero draw area and transfer mode are consistent with lost command
interpretation. **This is a source-based hypothesis, not a confirmed causal
instruction trace or a hardware-correctness verdict.** No GPU reset, command,
queue, serializer, timing or fixture workaround is implemented.

An observer-off strict run, `strict-disc-release-01.log`, independently retains
the failing counter check at adapter frame **1066**, with progress 3, successful
disc markers and `usableBeforeAnySwap=false`. The optional host observer is not
required for the symptom. Its failure exit is retained; no assertion is relaxed.

## Actual framebuffer, production scene and Vulkan

`app-presentation-01/result.private.json` records six stages through the real
application session's original texture and renderer: boot; pre-swap; tray open;
disc two read; tray open; disc one read. It does not upload a replacement test
image. Native input is 320×240; Vulkan readback is 1152×720 with a 960×720 source
viewport at x=96. **691,200 viewport pixels per stage**, all four channels, are
compared using the actual nearest source coordinates: **zero differences** in
all six stages. Native callback conversion also equals adapter pixels each time.

Recorded host runs are **937, 1032, 1032, 1055, 1055, 1078**; native publication
counts are **708, 803, 803, 826, 826, 849**. Open-tray captures intentionally
retain the same run/publication/frame identity: they are not invented fresh
native frames. Callback/snapshot host timestamps and scene texture/dimensions
are retained. Timestamps are host observations, not emulated console clocks.
The native counter fails after the input sequence and remains wrong across
both swaps, despite exact Vulkan parity. Faithful display does not repair or
qualify the native image.

`app-presentation-debug-01/result.private.json` repeats all six stages in the
Debug application: native/adapter parity and **zero viewport differences** at
every stage, again preserving the bad post-input native counter. The actual
Vulkan device log confirms validation enabled; no validation error is reported.

Across all six original integrated traces there are no source-to-adapter pixel
differences and no recorded regular boundary with no native video publication
but an adapter `rendered` label. A possible video-only frame-ID collision in
other configurations remains unconfirmed; no speculative cache fix is made.

## Disc and card qualification

Native eject, insertion, exact member identity, both sector markers, previous
disc reinsertion, stable group-card namespace and no-reset CPU progress are
verified within the original fixture. Those successes are independent of the
failed pixel oracle. Complete visual multi-disc gameplay remains **PARTIAL**;
retail multi-disc gameplay is **unverified**.

Ridge Racer USA, existing identity
`5329eafe1d9456b95609cc134678e16173fb85538bab89a35ca58d1f7cdfe537`, was exercised
through normal BIOS boot and original controls only. Eight private attempts
retain every menu checkpoint, input recipe and card copy. In attempt 06 the
original Fastest Laps → Save → New File operation displays **SAVE OK!** and
changes card one from its normal blank payload. Attempt 07 is a fresh process,
lists that real file and displays **LOAD OK!** through the game's Load command.
Attempt 08 repeats the fresh Load with graphics observation enabled and also
displays **LOAD OK!**. Card two remains the blank original payload.

This establishes original-game-generated **record-file Save/Load acceptance**,
not merely a host serialization result. The saved records are the game's
initial lap records. No earned race result, unlocked content or distinct quest
progress was restored; broader meaningful progress qualification stays
**unverified**. Normal card payload changes during game execution are retained,
not silently replaced with prior bytes. FFVII save-point progress is not
claimed tested by this campaign. All retail captures, cards and recipes remain
private. No machine state or commercial media mutation was used.

The first fresh Load changes only 110 bytes in card sector 63; the actual saved
record data in subsequent sectors is unchanged. The second fresh Load retains
the complete resulting payload. These observed normal-execution writes are
preserved. They are not assumed to be corruption or evidence of an adapter
mutation, and a whole-card equality assertion is not invented.

## Existing cartridge persistence regression

`retail-progress-01.private.json` reruns only the three existing authorized
cartridge cases: Super Metroid, Mario 64 and Ocarina. **Six configurations,
twelve fresh processes, zero file-path/checkpoint failures**, observation
enabled/disabled. Each second process loads the first process's exact native
payload before CPU execution and continues normal original inputs. Files and
game acceptance are separate qualifications; no machine state is used.

The current private native-image assessment shows Super Metroid's title screen
at the selected fresh-boot checkpoint (no current real-save/menu claim), Mario's
file menu with NEW slots, and Ocarina's File 1 named AAA in both capture modes.
This repeats bounded name/file acceptance for Ocarina. It does not establish
earned Mario progress, a Super Metroid save-point result or broader quest
continuation. Previous M26 menu follow-ups remain historical evidence, not
relabeled as newly executed tests. All payloads and images remain private.

## Strict observation controls

`native-default-control-01.private.json` compares preserved M26 and current
default-off binaries. `native-observer-control-01.private.json` compares the
current binary with its optional observer off/on. Each uses 28 cold processes,
14 owned configurations, 80 identical input calls: right 1–16, primary 21–32,
left 43–56, neutral otherwise, default one controller/cardless boot. Full
published main RAM, RGBA, PCM and boundary checks remain strict.

Both campaigns pass **12/14** exact configurations; both SNES capture modes
retain whole-WRAM differences from call 1. NES/SMS/MD/GBA/N64/PS1 measured
configurations match in all tested categories. These results do not permit a
new universal byte-identical authority claim.

`snes-controls-01/classification.private.json` additionally compares old/old,
old/new-off and new-off/new-on. Old/old itself differs in **131,024/131,072**
WRAM bytes at calls 1 and 80. At those two retained calls, all three pairs
preserve the fixture-initialized 40 bytes at offsets 0x100–0x127; differences
are outside those initialized bytes. All 80 measured video/PCM/boundary results
match. Upstream `Random`
uses `clock()` and SFC cold power fills WRAM with low entropy. This supports
classifying the strict mismatch as cold-initialization RAM variation without
established gameplay impact, not a repaired replay or a relaxed pass.

The complete regression ledger and final milestone decision are recorded in
[Milestone26-5Verification.md](Milestone26-5Verification.md) and the additive
[M26.5 acceptance ledger](../compatibility/game-progress-m265-acceptance.json).
The historical M26 acceptance and all failed evidence remain intact.

Reconstruction impact: the measured native disc output is not a reliable visual
reference for complete PS1 disc-scene qualification. Original output remains
available and is displayed faithfully; source-bound analysis/remasters retain
the existing suspension on disc changes. No unavailable scene is promoted to
verified, and no synthetic native frame is substituted. Verified authoring and
rendering workflows on other supported configurations remain separate.
