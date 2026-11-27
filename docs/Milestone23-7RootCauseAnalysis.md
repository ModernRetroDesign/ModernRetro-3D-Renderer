# Milestone 23.7 — N64 and PS1 state divergence analysis

## Decision

**Retain pinned ares v148 and all existing production restrictions. Do not enable
retail N64/PS1 states or replace the dependency.** The investigation narrows PS1's
initial continuation failure to a native CPU resume-phase inconsistency and
independently reproduces N64 presentation failure without project hooks. It does
not establish broken retail gameplay, identify every missing GPU field, or qualify
a newer revision for production. No upstream source, serializer, game, firmware,
profile, capability gate or dependency pin is changed.

The [measured boundary table](Milestone23-7MeasuredResults.md) and
[scalar evidence](../compatibility/save-state-root-cause-m237.json) retain exact
counts, exclusions, identities and controls. The [diagnostic scope audit](Milestone23-7DiagnosticAudit.md)
accounts for reads, writes and unavailable interfaces. Original M23.6 results,
its official desktop retry and all prior states remain historical evidence.

## Controlled comparisons and limits

Production stays on `0aafd85789215e84e1e43415c07d4c88461b7899`, native DLL SHA-256
`43c7f3b8a4d91c4be036c9b3be4175c75ad2912d68874e8dc7c6cc37c1a6f81a`.
The separate candidate is official upstream development revision
[`3246d77419ff926d144ff1b501181f62f1c4183f`](https://github.com/ares-emulator/ares/commit/3246d77419ff926d144ff1b501181f62f1c4183f),
dated November 22, 2026. Its source archive SHA-256 is
`59ffc1afe9a6f81d9ae644eec720cd9cdfbe029b8b09c3ba7f0f237fd01221cf`.
This is a local diagnostic build of official source, not an official release
binary or a project upgrade. N64 serializer versions are v152/v153 and PS1
versions v148/v161. No state is exchanged across those revisions or converted.

| Frontend | Control and observation | Remaining difference |
|---|---|---|
| Existing production SDK, preserved M23.6 evidence | Original 300-call failure matrix | Does not expose source CPU/device fields |
| Disposable integration diagnostic DLL | Same unchanged adapter/overlays plus owner-boundary read-only observer | New binary identity; cannot inherit production state qualification |
| Standalone command frontend, verbatim v148 sources | Same media, firmware, empty cartridge devices, one controller, no cards/paks, input tuples and public run/save/load interfaces | Upstream threaded video rather than integration's existing synchronous video overlay; separate frontend bookkeeping |
| Same command frontend, newer official source | Same content, firmware, peripherals, options and input/run-count recipes; native states of that version | Upstream behavior/timing changes; identical input counts do not establish the same retail game phase |

This command frontend is **not the official desktop application**. It supplies
normal VFS media through public core interfaces and adds no core hook. M23.6's
desktop observations remain useful independent evidence but are not relabeled as
fully matched tests: they used different checkpoints and a default PS1 card.

The six authorized scenarios only are tested: Mario USA, Ocarina USA Rev 2,
Ridge USA, FFVII USA Disc 1 and the original N64/PS1 fixtures. Full content hashes
are retained in the scalar record and M23.6 report. Retail N64 uses the same
`fa7b0979…74beffd` NTSC PIF and PS1 the same `11052b64…1fef` NTSC-U BIOS.
Inputs are the unchanged preserved recipes: Mario 3,482 prefix run calls,
Ocarina 3,094, PS1 discs 1,800 with Start at 240/720 and primary at 480/960.
Owned prefixes are 30 calls, with their original boot stubs unchanged. Prefix
input hashes are public scalar evidence; original input files remain private.
N64 uses SD GPU rendering, expansion on for retail/off for the owned fixture,
and the original interpreter setting for owned/recompiler setting for retail.
No entropy override, RNG seed, fabricated RAM or commercial initialization is used.

Save requests occur at idle frontend boundaries after the prefix and after
another **0, 1 or 60 neutral run calls**. Each reference is recorded after the
native save and before the first measured load. There are three 32-call restored
continuations at each boundary. Continuation uses the original right/analog
input and primary press at offset 10. Run-call offsets are zero-based; they are
not asserted to equal game ticks. A permissible frontend request boundary is not
a claim that the core's coroutine or GPU state is internally quiescent.

The corrected cross-frontend v2 cases load the **same genuine v148 payload** in a
new frontend process, preserve its bytes and compare against the integration's
uninterrupted reference. All six restore the complete saved RAM immediately;
selected PS1 CPU/device fields also match immediately. For N64, the temporarily
absent backend instance/output-valid flag reflects upstream's deferred reload.
Serialized state is controlled; unexposed GPU queues, coroutine context, resampler
history and separate-process initialization are not claimed identical.

The matrix contains **54 successful diagnostic processes / 162 measured cycles /
5,184 resumed calls**. Refinements add **26 processes / 78 cycles / 1,380 calls**:
corrected shared-state comparisons, matched owned N64 runs, PS1 traces and controls,
and desktop-style load-undo serialization. These are execution counts, not passing
qualifications. Six preliminary owned N64 standalone rows used a mismatched
recompiler setting and are excluded from matched conclusions; their records and
binaries are preserved. Some early shared cases included an extra immediate
preload and are labeled preliminary. Corrected v2 comparisons are primary.
Newer owned cases that lack committed telemetry are unavailable baselines.

## Earliest confirmed differences by scenario

CPU here means the sampled GPR/PC/HI/LO/pipeline/clocks and available accrued-cycle
fields, not all FPU, cache, interrupt, coroutine or hidden hardware state. Video
publication, video bytes and resampled native PCM are separate comparisons.

| Scenario | Earliest observed divergence | Affected category and impact |
|---|---|---|
| Original owned N64 fixture | First resumed run: unusable video; zero sampled CPU/RAM/committed-telemetry differences in all nine integration continuations | Graphics-only failure **within measured scope**. Independently reproduced by matched standalone v148 with a visibly valid pre-save scene; post-load output becomes unusable. Gameplay telemetry continues, not a complete hardware-equivalence claim. |
| Mario 64 USA | Video at run 0 for every boundary. At boundary +1, full RAM first differs at run 0, byte 50,016, in 5/32 observations per cycle; at +0/+60, RAM matches all 32. Sampled CPU fields match throughout. | Presentation failure plus boundary-dependent strict RAM differences. Shared standalone v148 also differs in RAM/video. Retail gameplay impact and the meaning of differing addresses are unverified. M23.6's original first difference at byte 49,384 remains preserved, not replaced by this different diagnostic binary's result. |
| Ocarina USA Rev 2 | Video at run 0; sampled CPU and complete RAM match all 32 calls at all three boundaries/cycles | Graphics-only in the observed scope. Standalone v148 also differs in video while RAM/CPU match. M23.6's matching 300-call RAM evidence remains valid; neither result qualifies restored visual gameplay. |
| Ridge Racer USA | Untraced source CPU timing/register differences by resumed run 0, before some RAM differences. At +0, RAM first differs at run 0 or 3; selected disc fields later, at steps 2–14 over the three boundaries | Native continuation-phase inconsistency, not merely RAM noise. Traced instruction 0 shows a pending-cycle difference, but Ridge trace noninterference is inconclusive; the independent untraced result is primary. Retail gameplay impact and the exact later disc cause remain unconfirmed. |
| FFVII USA Disc 1 | First traced instruction: pending-cycle/PC phase differs, with passed CPU/RAM trace controls. Untraced run 0 already differs in CPU/RAM, RAM byte 58,112 at every boundary; selected disc fields first differ at step 3 or 4, or not within 32 at +60 | Confirmed native CPU resume-phase limitation at the tested v148 boundary. Not evidence that the disc was lost, or that all gameplay is broken. |
| Original owned PS1 fixture | First traced instruction: restored execution starts at saved PC while reference starts at saved PC +4; pending-cycle phase also differs. Untraced CPU differences by run 0 | Source execution/timing discrepancy without observed full-RAM, committed-telemetry or video-byte difference in the nine 32-call integration continuations. Existing limited owned-fixture support is not expanded into complete hardware equivalence. |

All available immediate full-RAM comparisons pass. This does not establish correct
restoration. No retail RAM difference is called harmless merely because it is
small, nor is any called broken gameplay merely because bytes differ. No new
retail player/physics/collision/camera/animation semantic decoder is invented.

## PS1: native resume-phase mechanism

Pinned [system serialization](https://github.com/ares-emulator/ares/blob/0aafd85789215e84e1e43415c07d4c88461b7899/ares/ps1/system/serialization.cpp)
sets the scheduler's serialization mode but does not first enter its synchronize
operation. With synchronized serialization, the shared
[thread serializer](https://github.com/ares-emulator/ares/blob/0aafd85789215e84e1e43415c07d4c88461b7899/ares/ares/scheduler/thread.cpp)
omits coroutine stacks. Loading powers/recreates threads, then restores fields.
The original CPU may have been suspended inside
[`CPU::synchronize`](https://github.com/ares-emulator/ares/blob/0aafd85789215e84e1e43415c07d4c88461b7899/ares/ps1/cpu/cpu.cpp),
before its accrued cycles are cleared. Matching immediate registers therefore
does not imply resumption at the same point in that function/instruction.

Existing upstream instruction tracing, with the first 64 prologue CPU observations
and at most 4,096 instruction texts retained privately, directly observes this
phase difference. Three repeated loads give the same early values:

| Pinned case | Accrued cycles in saved state | First reference instruction | First restored instruction | PC relationship at first traced instruction |
|---|---:|---:|---:|---|
| Owned PS1 | 133 | 1 | 134 | Reference saved PC +4; restored saved PC |
| Ridge | 521 | 1 | 522 | Same PC; cycle phase differs |
| FFVII | 273 | 1 | 274 | Reference saved PC +4; restored saved PC |

The carried discrepancy equals the cycles pending at save. This identifies a
concrete v148 serialization/resume-phase limitation, beyond a RAM-only diagnosis.
The evidence supports that mechanism at these points; it does not identify every
cause of later memory/video/audio changes or claim a hardware instruction defect.

Trace-on/off CPU and RAM controls match in all owned-v148 and FFVII-v148 cycles
and all newer retail cycles. One pinned Ridge fresh-process control differs;
only one of three additional same-process trace pairs matches. Trace-off repeated
loads also vary. **Ridge tracing is not claimed behavior-neutral by measurement.**
Its untraced CPU failure is independently reproduced in both frontends. Raw
instructions/register values remain private; this report publishes counts and
relative offsets only. No new instruction hook or upstream patch is added.

Adding the desktop's existing serialize-for-load-undo step still reproduces
Ridge/FFVII CPU/RAM failure from the same payload. This rules out omission of that
bookkeeping step as a sufficient explanation for these v148 cases. Pinned GPU
serialization also invokes renderer initialization; its worker/queue effects are
not established harmless or repaired here.

Selected disc fields restore immediately; they diverge after the CPU phase in
the pinned cases. The mounted media/VFS remains owned by the normal core
lifecycle. No confirmed adapter remount, BIOS or dangling-stream defect is found.
Disc timing and buffering beyond the exposed observations remain uncertain;
CD-ROM behavior and serialization are untouched.

## N64: downstream graphics failure and pending state

The unchanged system payload serializes the software-facing RDP/VI fields but not
`Vulkan::Implementation`'s command processor, partial command buffer, scanout
buffers/counters, driver work or ParaLLEl persistent state. Native load destroys
that backend and defers recreation to the next run. This source limitation agrees
with the upstream [external RDP state report #2509](https://github.com/ares-emulator/ares/issues/2509),
which remained open when checked. That published reproduction is separate from
our exact fixtures and retail checkpoints.

Matched v148 standalone without project overlays reproduces the owned fixture's
loss of usable output while CPU/RAM/committed telemetry continue to match. The
pre-save native scene was inspected privately and is visibly usable. It is not
a match between two black baselines or the paused-desktop repaint artifact.
The standalone can still publish a tiny placeholder after load; its owned-scene
crop has zero usable width. The adapter's existing size checks reject that
surface, explaining how its usable-video flag can remain false. That flag must
not be restated as proof the upstream video callback never occurred. This is
presentation/publication behavior, not a repair of the missing usable image.

The existing read-only command capture provides a further bound: over four owned
continued calls, the first completed packet is empty after the host capture reset;
the next three packets match the reference byte-for-byte, each 2,362 words, with
no reported capture drops. Actual drawing and image-setting commands are present.
The empty first completed packet is an observation/publication limit, not proof
that no hardware command executed. Matching submitted commands do not establish
that the recreated backend has correct hidden state or completed its work.

Thus the owned failure is downstream of the measured CPU/telemetry and subsequent
matching RDP submissions. **Exact missing/pending GPU state is unconfirmed.** The
public interfaces do not expose a non-mutating complete queue/fence/state snapshot.
No private-layout access, new GPU hook, fence wait, flush, command replay,
serialization supplement or execution change is introduced to manufacture success.
For Mario, GPU-visible RAM and unmeasured CPU/RSP state remain possible causes;
no address range is guessed to be harmless framebuffer data.

Integration snapshot RAM matches live end-of-run RAM in all measured reference
calls. Consequently the earlier snapshot/publication boundary is not a confirmed
new adapter defect in these comparisons. Async video callback alignment still
differs between standalone and integration, so retail pixel differences alone
do not identify a precise GPU synchronization fault.

## Newer official revision: limited improvement, no qualification

Upstream [change 022805b](https://github.com/ares-emulator/ares/commit/022805be81646999ab02154a2a995f2164fd47e4)
introduced scheduler entry before synchronized PS1 saving, among many other core
changes. The candidate's saved accrued-cycle value is zero. For **both retail
PS1 cases**, the first 64 sampled CPU states and first 4,096 instruction texts
match their own uninterrupted reference in all three traced cycles; the first
instruction symptom seen in v148 improves. The corresponding newer trace-off
CPU/RAM controls match. This is a verified **early-prefix improvement**, not proof
that that one commit alone fixes the complete original failure.

By the end of the first continued run, CPU/device/RAM/audio and sometimes video
still differ; the three 32-call boundary tests do not qualify either retail PS1
case. The candidate also retains N64 retail presentation differences; Mario and
some Ocarina boundaries have strict RAM differences without established gameplay
impact. No newer revision is demonstrated to provide repeatable usable restoration.

Both original owned fixtures lack committed telemetry before saving in the newer
frontend. Owned N64 publishes no native video; owned PS1 also lacks the required
fixture contract despite output callbacks. Those baselines are
`NOT_YET_VERIFIED` / diagnostic integration-or-fixture limitations, not successful
restoration or established upstream bugs. Zero differences on those rows do not
count as an improvement. No fixture, boot code or initial state is modified to
make the candidate pass. Different core timing also prevents assuming the retail
game phase matches v148 just from equal run counts and inputs.

## Classification and recommendation

Suspected native state failures are recorded as `UPSTREAM_EMULATOR_LIMITATION`
with revision/content identity, reproduction, expected/observed behavior,
project-hooks-off result, uncertainty and reconstruction impact in the scalar
record. This label is bounded to the evidence; it is not a blanket game-compatibility
judgment or permission to repair the core.

| Requested class | Finding |
|---|---|
| Confirmed upstream limitation | N64 external RDP/backend state lies outside the native payload; independent owned v148 presentation failure. PS1 v148 native resume-phase inconsistency is directly observed, strongest for fixture/FFVII with matched trace controls. |
| Confirmed adapter problem | M23.6's corrected missing-video/snapshot and recovery-guard issues remain preserved. No new production adapter defect is established. Probe setup/configuration mistakes are excluded and documented, not blamed on games/cores. |
| Graphics-only restoration failure | Owned N64 and Ocarina in the stated CPU/RAM/telemetry scope; exact hidden-state correctness is unavailable. |
| Meaningful gameplay divergence | **None newly verified.** Owned telemetry can match despite source CPU timing differences; retail gameplay semantics are not established. |
| Strict bytes without established gameplay impact | Boundary-dependent Mario RAM differences, Ridge/FFVII RAM changes and candidate retail RAM differences; comparisons stay strict and failures stay visible. |
| Unconfirmed causes | Specific N64 pending/cache/driver fields, Ridge trace noninterference, remaining newer PS1 continuation, complete disc/audio state and any broader retail gameplay impact. |

Retain original N64/experimental PS1 execution and already qualified limited owned
support. Keep retail N64/PS1 production states gated and strict build/content
binding intact. Do not ship this diagnostic SDK, migrate old states, cherry-pick
core changes or upgrade the dependency. A future candidate needs working baselines,
repeatable same/fresh-process continuation, actual usable native presentation,
appropriate semantic evidence, licensing review and the full integration regressions.

## Validation and preservation

- All three diagnostic targets build: verbatim pinned core, verbatim candidate
  core and integration observer. Separate filenames/directories preserve prior DLLs.
- Full pinned project Release regression: **99/99, 306.44 s**, including 41 GPU
  tests and 21 state tests; native/2D/N64/PS1/SameBoy/extraction/reconstruction/
  replacement/audio/cinematic/environment and release privacy/notice coverage.
- Khronos and synchronization validation were requested using the installed
  existing layer. The retained project test log has no VUID/validation-error
  entries. This is not a complete audit of the upstream backend's private GPU
  work or suppressed logging. No new full Debug run is claimed.
- Scope gate: 40 unchanged reviewed integration files, 24 unchanged observation
  overlays, 3,633 unchanged pinned ares files, 637 unchanged SameBoy files,
  unchanged MIA derivations/board database and four rejected negative cases.
  All 3,875 files in the separate candidate tree also match its official source
  archive. Its build uses no upstream source overlay. The integration diagnostic
  retains all 24 existing overlay hashes, adding no new core instrumentation.

The 967-file source baseline and old CTest logs were checkpointed before recovery
or regression reruns. Existing states, original failure matrices and profiles are
preserved. Native payloads, full RAM, instructions, source registers, BIOS and
commercial captures remain private and are excluded from public source artifacts.
All six previous battery files retain their recorded digests and sizes; all four
previous official standalone state payloads retain their SHA-256 hashes. The
original production native DLL remains unchanged.
Only diagnostic code, reports and scalar evidence are added. No upstream submission,
content upload, new emulator integration in the product or dependency change occurs.
