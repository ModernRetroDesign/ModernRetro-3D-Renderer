# Milestone 23.5 completion criteria

Acceptance applies only to actually qualified configurations. N64 and PS1 disc
state operations are explicitly unsupported. Output limits and unavailable retail
replacement semantics are conditions of this audit, not silently promoted support.
See the [measured report](Milestone23-5ImplementationReport.md) and
[capability audit](SaveStateCapabilityAudit.md).

| # | Criterion | Evidence / scope |
|---|---|---|
| 1 | Common capability interface | Optional dedicated IEmulatorSaveState, independent save/load flags and structured errors. |
| 2 | SameBoy | DMG/CGB native buffers, repeated genuine load, WRAM/publication/frame and continuation tests. |
| 3 | Supported ares systems | Eleven model configurations pass genuine owned main-RAM/player round trips and strict continuations; native PCM/video limits measured separately. |
| 4 | Unsupported capabilities | N64 and PS1 discs disabled after qualification failures; original execution remains available. |
| 5 | Compatibility metadata | Versioned exact-bound container includes game/system/backend/revision/build/format/configuration, timestamp/frame and checksums. |
| 6 | Corrupt data | Length/type/version/key/checksum/trailing-data checks before native load. |
| 7 | Wrong-game states | All eight exact identity fields independently rejected. |
| 8 | Slots | Quick plus 1–9; description, metadata, listing, backup, deletion and refresh. |
| 9 | Quick Save | F2/queued owner-boundary native capture; real GPU tests. |
| 10 | Quick Load | F3/queued transactional native restore; real GPU tests. |
| 11 | Atomic writes | Exclusive new staging, flush, atomic replacement, previous backup and preserved valid read-only target. |
| 12 | Resume execution | Same-input native continuations after three ares loads / repeated SameBoy loads. |
| 13 | Gameplay restoration | Owned per-system gameplay; bounded local Aria gameplay checkpoint; retail menus/intros distinguished. |
| 14 | Snapshots | New generation and fresh decode/extraction; Original fallback until actual telemetry available. |
| 15 | Object tracking | Clear transient tracking/history/worker state; retain authored projects. |
| 16 | Animations | Re-evaluate native action, reset unavailable phase; PS1 baked and skeletal real-load tests. |
| 17 | HUD | Native UI20 restored via actual source observations; retail semantics remain unavailable. |
| 18 | Camera | Fresh decoded camera/profile evaluation, stale override cleared. |
| 19 | Audio | Queue/voice/job invalidation and music context re-evaluation; documented unknown-position restart. |
| 20 | Cinematics | Verified native source clock seeks; unknown wall-time clock uses Original until fresh start. |
| 21 | Environment | Transient decals/particles reset; authored water/weather/light context re-evaluated; no invented native climate. |
| 22 | Stale events | First restored source batch primed/suppressed; frozen presentation does not replay effects. |
| 23 | Existing emulator behavior | Upstream files/overlays/pins unchanged; native and observation regressions run. |
| 24 | Previous tests | Full Release 97/97; full Debug 96/97 with one retained intermittent arena failure, then three unchanged arena passes. Final affected Release/Debug 9/9 each; app-free 26/26 and 27/27. |
| 25 | New tests | Genuine native, container/failure and five Vulkan restoration tests; final suite counts recorded in report. |
| 26 | Vulkan validation | 41 GPU tests per full configuration; no observed VUID/validation errors in full/affected/extracted logs. Final eight extracted-runtime checks pass. |
| 27 | No emulator-core changes | 3,633 ares and 637 SameBoy upstream files unchanged; only public APIs added in own integration. |
| 28 | Documentation | Guide, exact per-system audit, complete report, status and current README; old evidence retained. |

The source/archive/privacy checks preserve prior work and private game data.
Checkpoint history has a tested genuine backward load but continuous rewind is
not declared complete. No hardware-emulation or serializer repair is authorized
or included. Physical controller shortcut use, whole-game retail coverage and
retail replacement semantic reconstruction remain unverified.
