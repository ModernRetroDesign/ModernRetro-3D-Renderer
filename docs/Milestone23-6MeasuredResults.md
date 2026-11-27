# Milestone 23.6 — Measured native results

Exact identities/settings, comparison scope and limitations are in the [investigation](Milestone23-6Investigation.md) and [capability matrix](SaveStateCapabilityMatrix.md). The [scalar record](../compatibility/save-state-qualification-m236.json) retains every per-cycle count and first difference. No payload, RAM bytes, private path or commercial image is included.

All 16 configurations save successfully and accept genuine immediate/delayed/fresh-process loads. Immediate full main RAM matches in every case. Each row compares three 300-call continuations in the saving process and three after a new process launch. Snapshot availability matches and all 300 resumed calls publish fresh main-RAM snapshots in every cycle. All 48 processes close normally. The original matrix below remains unchanged. The separately requested November 22 standalone retry is recorded separately below.

| Content / renderer / graphics observation | Payload bytes | Same-process RAM differences (three cycles) | Fresh-process RAM differences | Same / fresh native-video differences | First RAM difference: same / fresh (step:byte) | Reviewed status |
|---|---:|---|---|---|---|---|
| Owned N64 native scene / software / on | 4,318,616 | 0,0,0 | 0,0,0 | 0,0,0 / 0,0,0 | none,none,none / none,none,none | `PRESENTATION_FAILED` |
| Owned N64 native scene / software / off | 4,318,616 | 0,0,0 | 0,0,0 | 0,0,0 / 0,0,0 | none,none,none / none,none,none | `PRESENTATION_FAILED` |
| Owned N64 native scene / gpu / on | 4,318,616 | 0,0,0 | 0,0,0 | 300,300,300 / 300,300,300 | none,none,none / none,none,none | `PRESENTATION_FAILED` |
| Owned N64 native scene / gpu / off | 4,318,616 | 0,0,0 | 0,0,0 | 300,300,300 / 300,300,300 | none,none,none / none,none,none | `PRESENTATION_FAILED` |
| Super Mario 64 (USA) / software / on | 8,513,432 | 0,0,0 | 0,0,0 | 0,0,0 / 0,0,0 | none,none,none / none,none,none | `PRESENTATION_FAILED` |
| Super Mario 64 (USA) / software / off | 8,513,432 | 0,0,0 | 0,0,0 | 0,0,0 / 0,0,0 | none,none,none / none,none,none | `PRESENTATION_FAILED` |
| Super Mario 64 (USA) / gpu / on | 8,513,432 | 88,89,89 | 87,88,87 | 300,300,300 / 300,300,300 | 0:49384,0:49384,0:49384 / 0:49384,0:49384,0:49384 | `CONTINUATION_FAILED` |
| Super Mario 64 (USA) / gpu / off | 8,513,432 | 90,90,89 | 90,90,90 | 300,300,300 / 300,300,300 | 0:49384,0:49384,0:49384 / 0:49384,0:49384,0:49384 | `CONTINUATION_FAILED` |
| Ocarina of Time (USA) (Rev 2) / software / on | 8,545,688 | 0,0,0 | 0,0,0 | 0,0,0 / 0,0,0 | none,none,none / none,none,none | `PRESENTATION_FAILED` |
| Ocarina of Time (USA) (Rev 2) / software / off | 8,545,688 | 0,0,0 | 0,0,0 | 0,0,0 / 0,0,0 | none,none,none / none,none,none | `PRESENTATION_FAILED` |
| Ocarina of Time (USA) (Rev 2) / gpu / on | 8,545,688 | 0,0,0 | 0,0,0 | 300,300,300 / 300,300,300 | none,none,none / none,none,none | `PRESENTATION_FAILED` |
| Ocarina of Time (USA) (Rev 2) / gpu / off | 8,545,688 | 0,0,0 | 0,0,0 | 300,300,300 / 300,300,300 | none,none,none / none,none,none | `PRESENTATION_FAILED` |
| Ridge Racer (USA) / pinned PS1 software GPU / on | 4,019,632 | 32,17,140 | 3,28,133 | 0,0,0 / 0,0,0 | 3:505568,0:57860,3:2096744 / 0:57860,3:505568,3:505568 | `CONTINUATION_FAILED` |
| Ridge Racer (USA) / pinned PS1 software GPU / off | 4,019,632 | 32,17,140 | 3,28,133 | 0,0,0 / 0,0,0 | 3:505568,0:57860,3:2096744 / 0:57860,3:505568,3:505568 | `CONTINUATION_FAILED` |
| Final Fantasy VII (USA) (Disc 1) / pinned PS1 software GPU / on | 4,019,632 | 276,276,273 | 214,276,273 | 273,273,273 / 0,273,273 | 0:58112,0:58112,0:58112 / 0:58112,0:58112,0:58112 | `CONTINUATION_FAILED` |
| Final Fantasy VII (USA) (Disc 1) / pinned PS1 software GPU / off | 4,019,632 | 276,276,273 | 214,276,273 | 273,273,273 / 0,273,273 | 0:58112,0:58112,0:58112 / 0:58112,0:58112,0:58112 | `CONTINUATION_FAILED` |

The first video difference is resumed step zero for every accelerated N64 cycle. Owned N64 loses publication in all 300 calls; the retail N64 cases still publish video but its bytes differ. Full RAM includes graphics buffers: a RAM mismatch is not an isolated instruction/gameplay diagnosis. PS1 differences vary by repeated load despite identical saved payload/input; snapshot/video availability still matches. FFVII can also show video differences. Reference/continued private captures were inspected; FFVII is black at the initial checkpoint, Ridge progresses from its loading screen to title, Mario is in its introductory camera sequence, and Ocarina is in opening dialogue. No retail gameplay restoration is promoted.

The software N64 rows repeat an unusable baseline. Their zero RAM/video differences are retained as measured facts, not a support repair. The unchanged pinned drawing handlers are empty. Additional owned software testing records three 600-call continuations with zero RAM, telemetry or video-reference differences and the same black-presentation restriction.

PCM differences are retained per cycle in the scalar record; raw PCM identity is not claimed. Observation-off disables existing graphics observation, not every compiled hook. The 30-call prefix / 24-call original owned GPU probe is also rerun by CTest with corrected snapshot flags. This integration matrix alone does not establish an upstream save-state defect.

## Independent standalone retry

Official v148 without project hooks uses native Save/Load, neutral unmapped controls,
native Frame Advance and full-region read-only debugger exports. Each reference
is collected before its measured load. All immediate full-RAM restorations match.

| Case | Full RAM bytes | Native Frame Advance commands per path | Endpoint differing bytes | First differing offset (zero-based) |
|---|---:|---:|---:|---:|
| Mario 64 USA, title head, SD GPU | 8,388,608 | 1 | 37,049 | 24,342 |
| Ridge Racer USA, attract race | 2,097,152 | 3 | 0 | none |
| FFVII USA Disc 1, credits | 2,097,152 | 1 | 5 | 58,028 |

Each row is one same-process measured cycle and one RAM endpoint, with original
video visibly redrawing after load. No video-byte, PCM, hidden-state, repeated-load
or fresh-process equivalence is claimed. The PS1 standalone default private card
remains attached; its settings/checkpoints differ from the integration matrix.
Mario/FFVII corroborate a standalone continuation limitation outside our adapter;
Ridge's short match leaves its longer failure unresolved. Exact earlier failure
causes remain unconfirmed. See [method and limits](Milestone23-6Investigation.md#independent-standalone-comparison--november-22-retry)
and [standalone scalar evidence](../compatibility/save-state-standalone-m236.json).
