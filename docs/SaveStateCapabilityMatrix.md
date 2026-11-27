# Save-state capability matrix — M23.7

M26.5 investigates **normal cold execution**, original-frame presentation and
normal card/disc media. It makes no machine-state qualification change: N64
and retail/disc PS1 production states remain disabled. The new observation
interfaces expose no serializer or restoration bypass. Ridge Racer's bounded
game record-file Save/Load and faithful Vulkan display do not demonstrate
correct native state continuation. See [M26.5](Milestone26-5Investigation.md).

M26 adds normal private game-progress devices, which do not change the M23.7
N64/retail PS1 restrictions. Its new owned card programs and new card/controller
configurations are also explicitly unqualified for production machine states.
The previous one-controller/cardless owned-EXE configuration remains separate.
Card restoration through normal peripheral media is not machine-state loading.
See the [measured progress/peripheral matrix](GameProgressCapabilities.md).

These are bounded qualifications at the exact pinned versions, not whole-game or
hidden-device-state equivalence claims. [Investigation and identities](Milestone23-6Investigation.md)
explain initialization, input recipes, memory/video scope and unresolved causes.
The [measured table](Milestone23-6MeasuredResults.md) and
[scalar record](../compatibility/save-state-qualification-m236.json) retain all
same-process and fresh-process cycle counts and first differences.
The existing private file manager, integrity/build/configuration checks and
presentation transaction remain active for working configurations.
The original M23.6 table is retained; the
[M23.7 refinement](#milestone-237-root-cause-refinement) below adds controlled
source-state observations and a separate newer-revision assessment without
changing production capabilities.

| Integrated system / tested configuration | Current status | Production save/load | Measured scope and limits |
|---|---|---|---|
| SameBoy DMG and CGB, unchanged owned Skydock | `SUPPORTED_WITH_RESTRICTIONS` | Yes | Genuine native buffer restoration, main RAM, decoded player and continued execution; exact model/build binding; raw PCM/full hidden-state equivalence not promised |
| ares NES NTSC, Famicom and NES PAL, owned Signal Yard | `SUPPORTED_WITH_RESTRICTIONS` | Yes | Native synchronized state, complete exposed main RAM and committed player continuation; initial video/PCM publication differences remain measured output limits |
| ares Master System / Mark III, owned Signal Relay | `SUPPORTED_WITH_RESTRICTIONS` | Yes | Native RAM/player continuations, original video and renderer restoration; per-title retail semantics not inferred |
| ares Genesis / Mega Drive, owned Signal Relay | `SUPPORTED_WITH_RESTRICTIONS` | Yes | Native RAM/player continuations; upstream save synchronization can emit transient PCM, forwarded only as actual output |
| ares SNES / Super Famicom, owned Signal Relay | `SUPPORTED_WITH_RESTRICTIONS` | Yes | Native RAM/player continuations; ordinary local Super Metroid state/RAM evidence retained; board/firmware/save-file loading limits remain separate |
| ares GBA, owned Signal Relay and the two previously tested private retail cases | `SUPPORTED_WITH_RESTRICTIONS` | Yes | Genuine native main-RAM restoration; owned gameplay decoder; retail world/animation semantics and raw PCM identity unverified |
| ares PS1 owned executable | `SUPPORTED_WITH_RESTRICTIONS` | Yes | Native RAM/player continuation and actual baked/skeletal Vulkan restoration; does not qualify retail discs, BIOS or cards |
| ares N64 owned scene, accelerated | `PRESENTATION_FAILED` | Gated | Immediate full 4 MiB RAM and subsequent measured RAM/telemetry match; native video disappears after load; cause unconfirmed |
| ares N64 Mario 64 USA, tested PIF, accelerated, cold volatile cartridge save | `CONTINUATION_FAILED` | Gated | Save/load APIs succeed and immediate full 8 MiB RAM matches; resumed full-RAM and video differ; this does not isolate a CPU/gameplay defect |
| ares N64 Ocarina USA Rev 2, tested PIF, accelerated, cold volatile cartridge save | `PRESENTATION_FAILED` | Gated | Save/load APIs succeed; immediate and continued full 8 MiB RAM match in the tested interval; native video differs |
| N64 software option, the same three contents | `PRESENTATION_FAILED`; documented `UPSTREAM_EMULATOR_LIMITATION` of the drawing path | Not offered as a playable fallback | Matching reference memory/video reproduces black/garbled pre-save output; pinned software RDP drawing handlers are stubs; no usable visual/reconstruction qualification |
| ares PS1 FFVII USA Disc 1 / Ridge Racer USA, tested BIOS, no cards | `CONTINUATION_FAILED` | Gated | APIs succeed; immediate full 2 MiB RAM matches; real subsequent RAM differences with matching snapshot/video availability; cause unconfirmed |
| Other N64 / PS1 disc content, revisions, firmware, initial private battery files or untested accessories/settings | `NOT_YET_VERIFIED` | Gated | Untested is not definitively unsupported. Qualification does not transfer by title name alone |

Other supported families retain their existing native API availability. The
owned/regional cases above establish the stated per-family interfaces, not a
promise that every cartridge has received a gameplay continuation test. Current
working support has not been withdrawn to manufacture a clean matrix.

## Milestone 23.7 root-cause refinement

The [controlled investigation](Milestone23-7RootCauseAnalysis.md) retains every
production gate and the original matrix above. Pinned standalone diagnostics use
the same genuine state/content/peripherals/input where possible; they compile
verbatim upstream sources, while the existing integration uses its unchanged
overlays. Threading, process history and unavailable hidden state remain explicit
comparison limits. The corrected v2 rows are primary; preliminary setting/load
bookkeeping mismatches are labeled, not promoted.

| Existing capability scope | New measured evidence | Recommendation |
|---|---|---|
| Owned accelerated N64 | Valid pre-save native scene; sampled CPU/RAM/telemetry match while usable image fails in both matched v148 frontends; subsequent submitted RDP packets can match | Retain `PRESENTATION_FAILED` and gate. External backend state is not serialized; exact pending field remains unconfirmed. |
| Mario USA accelerated | Video differs at resumed run 0 at all three save boundaries. RAM differs at +1 from byte 50,016 but matches the other two 32-call intervals; sampled CPU matches. Earlier SDK's byte-49,384 failure is preserved | Retain restriction; strict RAM/presentation failure, no verified retail gameplay diagnosis. |
| Ocarina USA Rev 2 accelerated | Sampled CPU and full RAM match all three 32-call boundary tests; video differs from run 0; standalone also reproduces video differences | Retain `PRESENTATION_FAILED` and gate; no RAM-only promotion. |
| Ridge / FFVII USA discs | Untraced CPU phase differences by resumed run 0, before some RAM/disc differences. FFVII traced instruction 0 identifies the pending-cycle/PC resume mismatch; Ridge trace controls remain inconclusive | Retain `CONTINUATION_FAILED` and gate. Native phase limitation is stronger evidence than RAM alone, not proof broken gameplay. |
| Original owned PS1 | CPU timing/first-instruction differences coexist with matching measured RAM/committed telemetry/video | Preserve existing limited owned scope and restrictions; do not claim full hardware-state equivalence or transfer support to discs. |
| Newer official development revision, diagnostic only | Initial retail PS1 instruction prefix improves; complete continuation still differs. N64 retail video remains unqualified. Both newer owned telemetry baselines are unavailable | No product upgrade, migration or new state enablement. Matching invalid baselines never qualify support. |

No new meaningful retail gameplay divergence is established, and no differing
retail bytes are certified harmless. Complete GPU queues, hidden CPU state, raw
hardware audio and retail semantics remain unavailable. The native backend's
tiny placeholder versus the adapter's usable-frame filter is kept separate from
complete loss of upstream video callbacks. See the
[per-boundary counts](Milestone23-7MeasuredResults.md) and
[full scalar evidence](../compatibility/save-state-root-cause-m237.json).

## Failure and cause are separate

The UI and reports use typed statuses. `SAVE_FAILED` means the save phase failed;
`LOAD_FAILED` is the capability/report label for load failure, with
`LOAD_REJECTED` retained as the exact phase detail when the native API returns
rejection. `CONTINUATION_FAILED` distinguishes a restored immediate state from
later differing memory/availability. `PRESENTATION_FAILED` covers missing/different
video or an unusable baseline rendering path. File/transaction errors do not
automatically establish native serializer defects.

`ADAPTER_INTEGRATION_FAILURE` describes the confirmed, corrected assumption that
no video meant no snapshot, and the related premature framebuffer-cache discard.
It does not explain away genuine retail RAM differences. `UPSTREAM_EMULATOR_LIMITATION`
requires specific evidence: software drawing stubs are visible in the unchanged
pinned source; the separate published ParaLLEl report is related, not proof of the
local save-state causes. The November 22 [standalone retry](Milestone23-6Investigation.md#independent-standalone-comparison--november-22-retry)
now independently records Mario and FFVII RAM continuation divergence in the
unchanged official desktop without project hooks: immediate full RAM matches,
then 37,049 / 5 bytes differ after one native Frame Advance respectively.
These specific standalone configurations carry `UPSTREAM_EMULATOR_LIMITATION`;
this does not identify a CPU/gameplay defect or confirm an upstream bug. Ridge's
three-command standalone endpoint matches all RAM. Different checkpoints,
neutral inputs, the official frontend lifecycle and PS1's default private card
prevent transferring either finding to the 300-call no-card integration matrix.
Its exact failure causes, including distinct N64 video failures, remain
`UNCONFIRMED`; production gates remain active.
M23.7 subsequently identifies the specific initial PS1 resume-phase limitation
and independently reproduces owned N64 presentation failure in a matched
standalone frontend. This narrows attribution without claiming every earlier
byte/video difference or its gameplay impact is explained.

`SUPPORTED_VERIFIED` is available for a configuration whose explicit acceptance
scope has no remaining restriction; this milestone does not apply it broadly to
N64, PS1 discs, raw PCM or hidden-state equivalence. A passing comparison of two
black images cannot promote a row. Strict byte comparisons are preserved.

## Presentation scope

Native original video is available before the accelerated failures; saved and
continued images were inspected privately. The current retail checkpoints include
boot/loading/title and introductory cinematic/dialogue phases. They do **not**
qualify retail player physics, collision, level geometry, character rigs,
animation, camera or HUD semantics. Failure at these checkpoints is sufficient
to withhold production states; successful retail gameplay restoration is still
unverified. Owned working systems separately exercise genuine decoded gameplay,
HUD, characters, audio, cinematic source clocks and environment reset through
actual native states and Vulkan presentation.

The adapter preserves its last genuine restored frame until new native video,
marks repeats honestly and keeps Original fallback available. This does not cure
missing RDP output. Audio queues are cleared and actual upstream save-boundary
PCM is forwarded; raw PCM continuation identity remains restricted. No state is
converted, repaired, seeded or supplemented with fabricated hardware fields.

The rebuilt SDK changes native-DLL identity. Older private states and their
matching old builds remain preserved; a mismatching build is rejected rather
than silently accepted. Battery saves are separate and unchanged.
