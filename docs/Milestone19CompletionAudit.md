# Milestone 19 — 61-criterion evidence audit

November 21, 2026. This is an evidence audit, not a claim that every configuration
or commercial game is verified. “Tested” means the scope cited below; “qualified”
explicitly retains a material limit. See the [implementation report](Milestone19ImplementationReport.md)
for numbers, commands, local evidence and the unchanged emulator boundaries.

Final suites pass Release 59/59 (175.46 s), Debug 59/59 (616.89 s), with 28
GPU-labelled tests each, and app-free mock-only Release 17/17 (11.47 s). Debug
Khronos/synchronization validation reports no VUID/validation errors. Source
gates preserve 24 integration entries/overlays, 3,633 ares/637 SameBoy files and
all 77 protected source/dependency/license identities.

| # | Specification criterion | Result and evidence |
|---:|---|---|
| 1 | CPU frame timing available | Tested: bounded F12/history and fixture frame-wall/update/prepare/record/wait distributions; finite-value/statistic tests. |
| 2 | GPU timing on supported hardware | Tested on RTX 5080: completed timestamp frame/pass costs; unsupported queries remain unavailable rather than zero performance claims. |
| 3 | Emulator execution measured separately | Tested: native-core/current executed work, handoff and copy separated; unchanged 80-frame N64 component comparison and native/retail reports. |
| 4 | Graphics extraction measured | Tested: native extraction plus separate existing RSP/RDP/texture-conversion timing. Required source payloads unchanged. |
| 5 | Scene reconstruction measured | Tested: native scene/decoder and controlled geometry update/preparation timing; no claim for unavailable retail semantics. |
| 6 | Animation cost measured | Tested: scene character mapping, independent actors, globals/palette/attachment reference and sprite update. |
| 7 | Memory inspectable | Tested: Win32 process working set/private commit/peak and application mesh/texture/target bytes, uploads/releases. Native internals/driver VRAM not completely observable. |
| 8 | Latency/queue diagnostics | Qualified: source-frame association, publication age, backlog/deleted wall time, two-state capacity and fence/acquire/submit/present CPU timings. Physical input-to-photon unavailable. |
| 9 | Reproducible benchmark conditions | Tested: three normal Release processes at both scales, warmup/frames/resolution, executable hash, driver/API/host/layer identity and strict comparison mismatch rejection. |
| 10 | Emulation independent of rendering FPS | Qualified: rational source clock, at most four ticks/update, bounded wall debt; no display-FPS clock. Serial overload can slow real-time progress, explicitly reported. No claim of unlimited headroom. |
| 11 | Correct snapshot association | Tested: native video/geometry source-frame checks, published ownership and frozen before/after RAM/video/frame comparisons; resize retries retain the same scene. |
| 12 | Bounded presentation queues | Tested: previous/current pair, one submitted GPU fence, bounded swapchain, worker pending/result slots and backlog limits. Compositor queues outside application accounting. |
| 13 | Visual dropping preserves gameplay | Tested scope: scheduler catch-up invokes every actual source step/input/observation/event and skips only presentations; authority suites remain strict. Excess wall time never skips native instructions. |
| 14 | Authoritative events preserved | Tested: retained M18 controller/event/root/playback regressions, no repeated mock tick while paused; native per-step event path preserved. No new retail animation-event truth claimed. |
| 15 | Pause/resume/reset/step | Tested: timed native controls, exact single native step and frozen paused render; legacy controls/scheduling suites. |
| 16 | No new sync regression | Tested scopes: full native/compatibility/GPU suites and corrected extended runs. Existing retail replay divergences remain unchanged. |
| 17 | Static geometry reuse | Tested: content-qualified handles, immutable prepared-instance reuse, static scale benchmarks and upload/hash counters. |
| 18 | Avoid unchanged texture uploads | Tested: immutable texture identity + dependency-qualified profile asset reuse; benchmark upload totals unchanged; changed bytes still invalidate. |
| 19 | Transform-only efficiency | Tested: transform changes reuse mesh upload; performance cache test compares handles/counts; GPU matrices remain independent. |
| 20 | Correct object lifetime | Tested: owned publication survival/clear, hidden duplicates, despawn invalidation and existing reconstruction/character lifetime tests. |
| 21 | Dynamic invalidation | Tested: changed vertex and texture bytes produce new resources; order/suppression changes invalidate prepared views. Borrowed references always revalidate. |
| 22 | Camera-only reuse | Tested: owned frame hash bytes stay fixed while camera changes; 112,206,848→1,078,912 bytes over 104 views, 103 hits. |
| 23 | Accuracy intact | Tested controlled pixels/reconstruction and scoped retail references; no tolerance changes or promotion of unavailable world/entity semantics. |
| 24 | Major pass profiling | Tested: existing shadow/main/post GPU timings plus CPU prepare/record/fence/acquire/submit/present. Isolated vertex-only skin timing unavailable. |
| 25 | Feasible bottlenecks addressed | Tested: measured immutable rehash, state/submission, joint traversal, sprite identity and synchronous preparation costs addressed. GPU gains are mixed and reported honestly. |
| 26 | Measured resource reuse | Tested: descriptor and call counts, immutable hashing, dependency/rig reuse and unchanged upload totals; no cross-frame descriptor lifetime shortcut. |
| 27 | Correct visual modes | Tested: pixel references for opaque/mask/blend/shadow and source ordering, unbatched/instanced comparisons, independent skin palettes and retained visual-mode tests. |
| 28 | Synchronization validated | Tested configuration: Debug Khronos plus synchronization validation, fence-safe descriptor/buffer reuse and final log scan; no broader device certification. |
| 29 | Presets functional | Tested: existing graphics smoke all four presets and native light/high transitions; no silent quality reduction. |
| 30 | Capability fallbacks | Tested: existing graphics capability/fallback suite and ray tracing disabled on this run. Other vendors and device-loss recovery untested. |
| 31 | Skeletal resource reuse | Tested: shared model/mesh/texture identity, independent palettes, same-file asynchronous rig continuity and changed-dependency reset. |
| 32 | Animation synchronized | Tested controlled native source-step mapping, independent actor phases, M18 playback/root/retarget/event tests; retail animation recovery unavailable. |
| 33 | Skinning measured | Qualified: CPU palette/globals reference and total skeletal CPU/GPU render workload. Isolated GPU vertex skin-only cost is not measured. |
| 34 | Sprite cost measured | Tested: 512/2,048 actors, update/preparation/record/GPU distributions, frame-local identity index and atlas sharing. |
| 35 | Correct playback retained | Tested: all existing character/controller suites, exact reference palettes and async phase continuity; no change to gameplay animation authority. |
| 36 | Attachments aligned | Tested: globals-based versus checked attachment transforms, independent equipment, hidden/missing attachments, native/GPU character tests. |
| 37 | Appropriate CPU budgets | Tested: default 64 MiB / maximum 256 MiB decoded profile admission, existing per-file parser/asset bounds, one worker/pending/result and bounded telemetry/report parsing. Not a process-memory cap. |
| 38 | GPU resource lifetimes | Tested: frame-fence pool reset, transactional commit/error rollback, owner-thread GPU assertions and fixture map counts restored after destruction. |
| 39 | Safe cache eviction | Tested: capacity/invalidation/clear cases and preserved renderer wait/release rules; immutable publication owner drops on clear. |
| 40 | Load errors/cancellation | Tested: superseded requests, malformed/budget/context errors, cancellation, deactivate and repeated worker shutdown; active presentation preserved on failure. In-progress decode may finish before join. |
| 41 | Repeated loading bounded growth | Qualified: tested application GPU maps/payloads remain bounded through 6/2 reloads and resets plus ownership/destruction tests. Process RSS/commit rises; finite runs do not establish process-wide leak freedom or multi-hour bounds. |
| 42 | Profile switching resources | Qualified: 131 N64 / 55 PS1 switches, bounded owned maps, same-asset reuse and exact fixture resource release. Driver/native/process-wide leak freedom is not claimed. |
| 43 | Actual extended duration | Tested: actual replacement N64 180.9088775 s and PS1 60.5740941 s, with nonzero mesh/sprite counts and recorded controls. Earlier accidental original-video runs excluded. |
| 44 | Shutdown/reset reliability | Tested scopes: worker stop/notify/join repeated eight times, superseded100-request test, native resets/reloads/clean exit and GPU/cache teardown. Device loss and forced termination untested. |
| 45 | Available real-game benchmarks | Tested: twelve exact selected revisions on baseline/final, same 7 pass/2 diverge/3 block. Separate mapped windowed SMB reference and actual Ridge GPU cases; SMB has no completed GPU timing samples. No invented retail reconstruction or forced pass. |
| 46 | Native/renderer overhead separated | Tested: native/copy/extraction/decode/scene distributions, N64 RSP/RDP/texture components and render/GPU/wait timings. No core optimization attribution. |
| 47 | Before/after evidence | Tested: preserved baseline, three matched original-fixture runs, unchanged N64 component recipe and exact retail campaign; negative flags/raw files retained. |
| 48 | Emulator gameplay authority | Tested boundary/scope plus native authority comparisons; no emulator files, observed memory, game binaries, initialization/RNG or hardware timing changed. Equality claims limited to reported scope. |
| 49 | Rendering regression tested | Tested: strict original pixel digests, 12 batched-reference cases and full existing GPU/reconstruction/replacement suites. |
| 50 | Upstream issues documented | Tested process: `UPSTREAM_EMULATOR_LIMITATION` records preserve hashes/reproduction/off-result-unavailable/uncertainty/impact. Replay divergence is not treated as confirmed emulator breakage. No repair. |
| 51 | Backends retained | Tested controlled ares NES/SMS/Genesis/SNES/GBA/N64/PS1 and SameBoy regressions; unchanged pins. Existing retail blocks remain. |
| 52 | Rendering modes retained | Tested sprites, original/native, mesh, skeletal, hybrid, graphics presets and source-order fallback suites. |
| 53 | Previous tests pass | Final full suites include all original 54 registrations; see final report for actual Release/Debug totals and durations. |
| 54 | New tests pass | New performance statistics/scheduler/cache/reference tests, report comparison checks, async/sprite foundation cases and three GPU performance registrations. |
| 55 | Available GPU tests pass | Final Release/Debug GPU-labelled totals and actual results in the report; no skipped optional feature is promoted to verified. |
| 56 | Vulkan validation run | Debug final suite uses Khronos + synchronization validation and disabled implicit overlays; exact configuration/log result retained. |
| 57 | Benchmark reports generated | Tested: local JSON + Markdown, matched comparison flags, explicit export, bounded F12 report inspection and private native/retail summaries. No automatic upload. |
| 58 | License compliance retained | Existing licenses/notices/dependency revisions preserved and fresh package allowlist/privacy/digest checks. No new mandatory proprietary dependency. |
| 59 | No core fixes | Protected source identities and pristine archive scope gate; adapters/emulation/overlays untouched. Application changes classify A/B. |
| 60 | README updated | Links measured performance/limits, F12 and commands; retains earlier milestone evidence. |
| 61 | Status reflects verification | Current status records actual totals, optimization numbers, unchanged retail outcomes, memory/latency/hardware limits. Older totals remain historical. |

Untested broader claims are deliberately excluded: physical display latency,
multi-hour/process-wide leak certification, device-loss recovery, other GPU
vendors, arbitrary save-state/cold-start equivalence and unavailable retail
world/entity/character/animation semantics. These limits are not waived to turn
the audit into 61 unconditional passes.
