# Milestone 21 criterion audit

November 21, 2026. This maps every supplied criterion to actual evidence in the
[implementation report](Milestone21ImplementationReport.md). “Scoped” and
“unavailable” are not universal passes. In particular, native save-state/rewind,
native selective suppression and retail semantic audio replacement are not verified.
The working primary deliverable is qualified on controlled original content;
commercial qualification covers original PCM and explicit authored previews.

| Criterion | Status | Evidence and limits |
|---|---|---|
| 1 | Verified | Original native PCM and raw float-byte unity tests; fifteen local configurations. |
| 2 | Verified | Real WAV/FLAC/Vorbis decoding and invalid format/resource tests. |
| 3 | Verified | Incremental ring streaming and ten-minute 106 MB WAV/Vorbis soaks. |
| 4–5 | Verified | Six smoothed buses, independent gain and bounded mix tests. |
| 6 | Scoped | Five actual output selections, failed selection retention and injected removal; no physical unplug. |
| 7 | Verified | Missing/changed assets reject activation or retain Original; stale failed requests tested. |
| 8–11 | Verified | Playback, separate intro/loop, canonical loop points, finite/infinite repeats and both fade curves. |
| 12–13 | Verified for controlled content | Four AU21 source music states; repeated ID does not restart. Retail identities unavailable. |
| 14 | Verified for controlled content | AU21 accepted counters and qualified N64 FrameState events; no animation inference. |
| 15–17 | Verified | Overlap, priorities, collective instance limits, cooldowns, event deduplication and wrap tests. |
| 18 | Scoped | Invalid resources preserve previous/Original; unknown events produce no fabricated replacement. Full mode intentionally mutes the complete original bus. |
| 19–20 | Verified | Original unity preservation and explicit ALL-original full replacement. |
| 21–22 | Verified capability gate | Native selective requests report unsupported and fall back to Original. |
| 23 | Controlled application buses only | Separated effects preserved byte-for-byte by the mixer test. Native selective test B is unsupported. |
| 24 | Verified | Full/overlay labels and unavailable-selective status; no hardware-channel muting. |
| 25–27 | Verified for known/authored sources | Stereo pan, world/camera/screen coordinates, listener basis and native N64 spatial measurements. |
| 28 | Verified | Missing source position uses non-positional playback; unavailable camera/player uses reported authored listener. |
| 29–30 | Verified | Two-voice ambience crossfade, eight owned textures, low-pass and bounded feedback delay; no physical acoustics claim. |
| 31–32 | Verified | Game pause/resume, silent step, reset and UI preview independence; native/UI plus unit tests. |
| 33 | Native unavailable | Restore notification/reacquisition policy tested; adapters expose no save/load state. Critical E is unexecuted. |
| 34 | Native unavailable | Rewind-generation policy prevents historical replay in controlled tests; no native rewind implementation. |
| 35–36 | Verified policy | Fast-forward mute/freeze, normal policy, generations and event IDs; no emulator timing changes. |
| 37 | Scoped | Output manager has no emulator access; independent device tests and frozen native presentation checks pass. Physical unplug with a running retail game was not tested. |
| 38 | Verified | Strict bound profile loader, schema QA, real profile checks and safe activation. |
| 39–43 | Scoped UI verified | Structured asset/music/SFX/loop/fade/listener/spatial controls and complete JSON editor. Shared authoring actions, actual rendered ImGui/Vulkan UI, copy validation and rollback tested; not every control mouse-automated. |
| 44–45 | Verified | Suppression status visible; invalid profiles/resources retain prior profile. |
| 46 | Verified scope gate | No M21 changes to upstream/core/adapter/overlay files; exact pinned source/SDK identities checked. |
| 47–49 | Verified configurations | Final full Release 69/69, final headless Debug 19/19. Earlier complete Debug 69/69 plus final affected Debug checks; see report for exact checkpoints. |
| 50 | Verified | New core/native/output/schema/Vulkan authoring tests pass on final Release source. |
| 51 | Scoped | Fifteen local original PCM/manual preview qualifications plus native controlled event/spatial tests. Retail semantic replacement and native suppression/restore remain unavailable. |
| 52 | Verified measurements | Mixer/decode/callback/queue measurements recorded; hardware/acoustic latency unmeasured. |
| 53 | Verified bounds | Voice/cache/decoder/ring/queue limits and ten-minute streaming memory measurement; not process-wide leak freedom. |
| 54 | Verified notices and hashes | MIT-0 dr_libs and MIT stb additions; existing pins/licenses unchanged; owned recordings only. |
| 55 | Verified local privacy | No commercial PCM/assets exported; generated profiles/evidence and saves excluded from allowlisted release. |
| 56–57 | Verified documentation | README and DEVELOPMENT_STATUS distinguish measured results, prior checkpoints and unavailable native capabilities. |

Critical A/C/D pass in the named controlled configurations. B is native
unsupported, E is native unavailable, and F is partial at PCM/manual-preview scope.
No unavailable stage is silently counted as passed. Controlled notification tests
do not implement emulator save states, source separation or retail semantics.
