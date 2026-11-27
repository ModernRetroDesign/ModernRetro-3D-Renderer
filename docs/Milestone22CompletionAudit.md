# Milestone 22 criterion audit

This maps the supplied 55 criteria to implemented behavior and measured evidence.
The [implementation report](Milestone22ImplementationReport.md) records final runs.
“Scoped” and “unavailable” are not unconditional passes. Native save/load-state
acceptance D and retail semantic cinematic replacement F remain unavailable.
Neither is substituted with forced native state, guessed boundaries or relaxed
comparisons. The primary working deliverable is qualified on separately owned
source contracts and authorized replacement media.

| Criterion | Status | Evidence / practical limit |
|---|---|---|
| 1 | Verified | Actual local owned WebM/Matroska files opened through the audited shared decoder; prepared root/content identity checked. |
| 2 | Scoped | Real VP8/Vorbis, VP9/FLAC and VP8/PCM16 files decode; H.264/HDR/corrupt/missing files reject. No claim for other formats or every cross-product. |
| 3 | Verified | Actual Vulkan movie pixels compared against decoded SDR reference at three sample locations. |
| 4 | Verified | Owned 1280×720 30 fps replacement in the pinned native NES sequence; 125-second HD stream measurement. No 4K throughput qualification. |
| 5 | Verified | Monotonic PTS, seek, non-future frame selection and source-position/frame synchronization tests. |
| 6 | Verified | Preserve/pillarbox/letterbox, fill, explicit reframe/stretch and sample aspect across six logical viewports; two real native window resizes. |
| 7 | Verified | Four queued video frames plus one held frame, 64 audio blocks; measured long-file bounds and 24 cancellation cycles. |
| 8 | Verified | Native missing/same-size corrupt owned asset produces pixel-identical explicit Original fallback at the same held frame; original PCM retained. |
| 9 | Scoped | Exact owned NES/N64 source identity, active flags and known start contracts; retail start unavailable. |
| 10 | Scoped | Natural source end and four ordinary original B-skip scenarios in each owned native game. |
| 11 | Verified | Exact binding, identity/scene/priority and per-field confidence/evidence validation. |
| 12 | Verified | Candidate/absent identity, scene, dialogue or timing cannot authorize replacement; local retail reports retain Original. |
| 13 | Scoped verified | Same-held-frame available RAM, complete published RGBA/PCM bytes and native frame count remain identical; source/core/SDK gate. No full serialized-state or independent replay equivalence claim. |
| 14 | Verified | Owned NES verified source ticks; N64 rational native frames since an observed start. Authored wall clock explicitly approximate. |
| 15 | Verified | Native pause/resume and independent paused asset preview; preview does not advance native frames or game audio sample count. |
| 16 | Verified | Four native held-button B skips per fixture, including early/dialogue/fade/mid-sequence; skip also works with failed media. |
| 17 | Verified | Native end/skip retires media, clears overlays and returns gameplay view. Replacement length never extends original execution. |
| 18 | Scoped measured | Matching decoded start PTS, continuous canonical PCM timestamps, 440/880 Hz transition windows, source-time native playback and measured video quantization/SDL queue estimates. Physical display/acoustic latency unmeasured. |
| 19 | Native unavailable | Frame/generation/source-position discontinuity policy and queue/cue/camera reset tested. No native save/load-state API; end-to-end D is not verified. |
| 20 | Verified | Real native reset plus presentation/audio clear; epoch increases and stale scene/media is removed. |
| 21 | Policy verified; native unavailable | Backward frame/position or generation change starts a new epoch; source-clock reconciliation or frame-anchor Original fallback. No native rewind API. |
| 22 | Verified policy | Fast-forward cancels replacement and preserves Original, then reconciles to current source. Presentation toggled at a held native frame in acceptance. |
| 23 | Verified | Duplicate same-frame observations do not duplicate events; verified skip suppression and epoch tests. |
| 24 | Scoped verified | Owned original scripts/controllers progress naturally; held native state/output comparison around every test presentation. |
| 25 | Verified owned scene | Existing skeletal mesh and 8-direction sprite profiles selected in a paused native cinematic; actual skin palette/directional instances required. |
| 26 | Verified owned scene | Existing submitted MRR9 geometry rendered under exact owned hash/current-frame decoder confidence. Retail unavailable geometry is never promoted. |
| 27 | Verified | Cut/linear/smooth camera keys, FOV/exposure interpolation, tracked source object and fade/dissolve transitions. |
| 28 | Scoped verified | Exact qualified owned scene/current-frame camera/world; unknown or screen-only world retains Original. |
| 29 | Verified | Original/Compare, short/late/failed media, unsupported world/semantics and pixel-identical failed-media native GPU comparison. |
| 30 | Verified | Existing M21 mixer and sole SDL output; no new native audio scheduling or output device. |
| 31 | Verified owned media | Embedded movie audio and external looping M21 WAV cinematic bed; source-clock/preview routing tests. |
| 32 | Verified | Actual submitted GPU glyphs required, owned SRT plus source-ID cues, existing UTF-8 font/layout. Complex shaping/OCR unavailable. |
| 33 | Verified owned contract | Two source dialogue IDs drive speaker, portrait, text and declared cue windows; choices are display-only. |
| 34 | Verified | Unverified dialogue cannot authorize captions; required absent/unmapped dialogue falls back to whole Original. Retail semantic text unavailable. |
| 35 | Verified gate | Explicit full-bus muting/overlay duplication labels; native selective requests retain original mixed PCM. Controlled separated-bus mixer tests only. |
| 36 | Verified | Structured fields and complete JSON editing; strict typed loader, schema, prepared private Save As and failed activation rollback. |
| 37 | Verified | Root-confined asset registry/path/author/license selection and actual media preparation; no automatic content-rights inference. |
| 38 | Verified | Timeline table and source/frame/authored speed/offset/duration/end policy editors. No general nonlinear video editor claim. |
| 39 | Verified | Camera key/easing/FOV/exposure/object tracking authoring, paused known-anchor edit and revert. |
| 40 | Verified | Cue/speaker/portrait/locale/source-dialogue/choice timing and strict UTF-8 SRT selection/offset. |
| 41 | Verified | Invalid paths, versions, binding, sources, keys, camera basis/order, precedence and missing resources reject while prior profile remains active. |
| 42 | Verified | One-level previous validated profile revert; paused exact-contract frame anchor retained, changed contract rejected. |
| 43 | Regression evidence | Full current configured backend suite; seven local retail configurations. Earlier experimental PS1 observations remain documented. |
| 44 | Regression evidence | Existing 2D/native/sprite/mesh/character/reconstruction/replacement GPU tests retained. |
| 45 | Regression evidence | Existing M21 mixer/native/output tests and direct cinematic routing/preview/fallback tests. |
| 46 | Final suite evidence | See exact Release/Debug/checkpoint results in report; baseline PS1 failure and strict isolated reruns preserved. |
| 47 | Verified | Pure controller, camera/layout/SRT/profile and actual software decoder tests; separate app-free SDK-off/on configurations. |
| 48 | Verified available configuration | Owned NES/N64 cinematic acceptance plus existing configured GPU suite on the named local Vulkan device. |
| 49 | Measured available validation | Final Debug Khronos/synchronization validation results in report; Release does not install the application's Debug messenger. |
| 50 | Measured | Actual decode/queue/memory and GPU upload/UI measurements; modelled SDL queue/device estimate distinguished from physical latency. |
| 51 | Verified software-license scope | FFmpeg 8.0.3 shared LGPL subset, exact source/runtime configuration/hash/export audit and package corresponding-source gate. Existing pins unchanged; no patent-clearance claim. |
| 52 | Verified source scope | No new core, adapter or source instrumentation change; existing source/overlay/native identities audited. Only one owned N64 decoder hash extension. |
| 53 | Verified release/privacy scope | Explicit public allowlist, private local scalar-only campaign reports, source/save hashes and package audit. No uploads. |
| 54 | Documentation | README points to actual capabilities, limits, source contracts and measured report; historical evidence retained. |
| 55 | Documentation | DEVELOPMENT_STATUS separates measured results, native restoration unavailability and retail semantic limitations. |

Critical A/B/C/E are measured on the owned native configurations described in the
report. D is **unavailable**. F is **partial original-emulation/fallback
qualification**, with cinematic identity/start/end, retail replacement playback,
semantic dialogue and corresponding profile unavailable. Passing Original fallback
does not establish cinematic compatibility or prove that a retail game's movie was
reached. Dynamic resolution switches, every codec/container/audio combination,
arbitrary damaged media, physical device unplug, universal commercial FMV and 4K
real-time throughput are not promoted to verified.
