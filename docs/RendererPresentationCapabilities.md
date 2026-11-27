# Milestone 28 capability matrix

November 25, 2026. Status is scoped to executed evidence. The 64-requirement
matrix is `compatibility/renderer-m28-acceptance.json`. Earlier milestone
matrices remain historical; this document does not erase their failures.

| Capability | Status | Actual scope and limit |
|---|---|---|
| Private Vulkan cache | IMPLEMENTED_AND_VERIFIED | Release storage tests and actual cross-process Vulkan acceptance, corruption/recovery, identity/shader invalidation, clear and exact owned pixels. Driver hit counts unavailable. |
| Startup diagnostics | IMPLEMENTED_AND_VERIFIED | Actual bounded stage/pipeline/catalog reports and first-present API return. OS loader/scanout and unopened game/audio stages unobserved. |
| Local pipeline-startup improvement | IMPLEMENTED_AND_VERIFIED | Eight balanced fresh-process pairs: enabled median 2.01445 ms, disabled 17.87825 ms; identical pixels/shaders/pipeline count. Uncontrolled OS/driver caches prevent generalization. |
| General startup acceleration | PARTIAL | Some warm pipeline work is faster. Disabled controls overlap warm startup; general end-to-end improvement unestablished. |
| CRT | IMPLEMENTED_AND_VERIFIED | Five presets, neutral exact bypass, static output, masks/scanlines, resize/content-viewport and editor exclusion on owned Release fixtures with validation. Native baked HUD cannot be separated. |
| Captured Photo Mode | IMPLEMENTED_AND_VERIFIED | Orbit/pan/zoom/roll, actual orthographic projection, derived visual settings, named project-bound viewpoints/history/export, fresh-process restore/delete and immutable source. Native-only surfaces have no recovered camera/geometry. |
| High-resolution photo | IMPLEMENTED_AND_VERIFIED | Actual owned geometry rerender at 1600 × 1200. Other dimensions/aspects are not universally qualified. No invented source detail. |
| Photo depth of field | MISSING | Explicitly unavailable. |
| Local raw AVI encoder/muxer | IMPLEMENTED_AND_VERIFIED | Real exclusive-finalized AVI, BGR24 + optional PCM16, independent frame/audio/index/clock decode. No compressed codec, MP4 or HDR video. |
| Runtime recording | IMPLEMENTED_AND_VERIFIED | Short owned GPU and NES/GB native prefixes, pause lifecycle and no extra steps. Physical devices, every title and long/60-FPS stress remain unverified. |
| Offline recording | IMPLEMENTED_AND_VERIFIED | Actual loaded project/Photo Mode video decoded independently; static captures have audio disabled. |
| A/V synchronization | IMPLEMENTED_AND_VERIFIED | Startup-corrected complete Release and Debug pass all M28 recording cases, with actual short SDR/scRGB AVI/PCM decode inside the unchanged 50-ms bound and separate source-audio fidelity checks. A common first-video source offset removes unobserved leading intervals without backdating images. Physical display/speaker latency and long/60-FPS GPU stress remain unverified. |
| Buffered pause A/V | IMPLEMENTED_AND_VERIFIED | Recorder-owned stale tail is trimmed at pause. Decoded 30/60-FPS frame/mid-frame and pause-before-first cases, plus actual SDR/scRGB clips, pass. Encoded edge audio retains at most one-frame quantization. The old independent fixture scheduling error is corrected; original 50-ms comparison remains. |
| Recording errors/bounds | IMPLEMENTED_AND_VERIFIED | Queue limits, exclusive conflicts, no-frame failure, actual file-size limit, partial retention and invalid configuration tested. Not an exhausted-disk/driver-loss campaign. |
| scRGB surface output | PARTIAL | Actual enabled-HDR desktop selects format 97/colorspace 1000104002; numeric grayscale, primaries, UI white, CRT, three actual resizes and fresh SDR restart verified. Physical panel luminance/gamut/calibration unverified; restart selection only. |
| HDR10/PQ output | MISSING | Surface pair detection only; no HDR10 output implementation. |
| Unsupported-HDR request on an SDR-only display | IMPLEMENTED_UNVERIFIED | Ordinary/default SDR is actually tested on this HDR-capable surface. The unavailable-pair fallback is implemented but a separate SDR-only physical configuration is not exercised. |
| HDR recording/highlight-preserving SDR mapping | MISSING | PNG/AVI normalize at paper white, clip brighter values and encode 8-bit SDR. |
| Project preferences/privacy | IMPLEMENTED_AND_VERIFIED | Display/recording drafts and viewpoints use existing history. Private recognized cache/AVI/preferences/metadata rejected by release and portable-project guards, including renamed payloads. |
| New Debug renderer verification | IMPLEMENTED_AND_VERIFIED | Current real user-built Debug complete suite passes154/154, zero skips,1508.18s, all eleven M28 and available GPU cases. Code/binary hashes match. Physical and untested platforms remain unqualified. |
| Overall regression stability | PARTIAL | Current complete Release154/154 (753.56s) and Debug154/154 (1508.18s), zero skips. Current Debug benchmark141.76s under unchanged180; earlier timeout trigger remains unconfirmed. No universal stability or wall-time improvement claim. |

The M28 results above are historical qualification checkpoints. Later complete
pre-M29 gates failed (Release144/154 and Debug146/154), and current M29 source has
no complete final Release/Debug gate. Current targeted results and retained
failures are in [Milestone29Verification](Milestone29Verification.md); older green
results do not establish present full-suite stability.

## Backend qualification remains bounded

| Backend / feature | M28 observation | Existing restriction |
|---|---|---|
| ares v148 NES owned fixture | 180 ordinary steps × three fresh processes; complete exposed 2-KiB CPU RAM/native video/PCM/frame/input traces exact across off/off/on; before/after render checks pass | No all-mapper/title claim |
| SameBoy 1.0.5 GB owned fixture | Three 180-step processes: video/PCM/IDs/boundaries/input exact, all before/after render checks pass. Full 8-KiB WRAM differs from step 0 in off/off and on/off | UNCONFIRMED_COLD_INITIALIZATION_VARIATION: strict byte difference without established gameplay impact or recording causation; no forced initialization |
| Other existing 2D backends | Existing native/extraction/progress tests retained | No new per-title recording campaign |
| N64 ares v148 | Existing native/renderer/progress evidence retained; M28 records completed renderer output | Production save/load disabled; retail reconstruction/persistence limits unchanged |
| PS1 ares v148 | Normal regressions only; no M27.5 crash work | Retail/disc states disabled, owned exception unchanged, disc visual continuation PARTIAL; historical issue unconfirmed |
| Standalone viewer | No native target linked; actual old-capture/fresh-project/Photo Mode workflows | Captured presentation cannot resume gameplay |

See [progress](GameProgressCapabilities.md), [states](SaveStateCapabilityMatrix.md)
and [offline source qualification](SceneCaptureCapabilities.md). M28 does not
upgrade per-system emulation, card, disc, state or reconstruction capabilities.
