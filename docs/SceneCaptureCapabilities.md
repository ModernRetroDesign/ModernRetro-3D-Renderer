# Scene capture capability matrix

M28 adds qualified Captured Photo Mode, named viewpoints and bounded local
recording; see the [renderer matrix](RendererPresentationCapabilities.md).
The per-system source/geometry and native restrictions below remain unchanged.

November 24, 2026. Qualifications name the tested presentation, not an entire
game or console. Final complete-suite results are in the M27 verification ledger.
Integrity success does not prove original geometry, gameplay or emulation accuracy.

| Configuration | Capture/reopen status | Actual verified scope | Limits |
|---|---|---|---|
| Original renderer fixtures | IMPLEMENTED_AND_VERIFIED | Owned 2D, 2.5D and 3D; mesh/indices, frozen skin palette, directional sprite pose, PBR maps, lights/sky, static UI; same-camera byte-identical Vulkan restoration; real PNG/glTF imports, undo/redo, historical comparisons, revision restore and fresh-process edited project | Static observed presentation only. Static glTF reader supports its existing bounded subset, not skeletal glTF import or unseen geometry. |
| SameBoy 1.0.5 / original Sky Dock | IMPLEMENTED_AND_VERIFIED | Normal native startup and input, exposed WRAM/published video/PCM/frame checks, actual capture controls, isolated reopen without ROM/native DLL, exact GPU pixels and independently decoded PNG | Tested owned prefix only; no whole-game or other-GB-title certificate. |
| ares v148 / original NES Signal Yard | IMPLEMENTED_AND_VERIFIED | Actual hybrid renderer geometry and sprites, material/texture closure, native original/remaster/split screenshots, frozen public observations and isolated reopen | Renderer replacement geometry is distinct from recovered native game-world geometry. |
| ares v148 / original N64 demo | IMPLEMENTED_AND_VERIFIED | Current extracted/custom and renderer geometry, textures/materials/camera, exact restored Vulkan output and no native state calls | One controlled original fixture/prefix. Production N64 emulator states remain disabled. |
| ares v148 / original PS1 EXE demo | IMPLEMENTED_AND_VERIFIED | Current original-fixture meshes/textures/materials, native publication boundaries, exact restored Vulkan output and isolated process | Direct EXE qualification is not retail disc/BIOS, memory-card progress or multi-disc gameplay qualification. |
| ares v148 / existing private Super Mario 64 prefix | PARTIAL | Normal startup, 600 no-input frames, static native surface captured/reopened privately with byte-identical GPU output; authority/screenshot controls checked | **No reconstructed geometry at this checkpoint.** It is not a complete 3D scene or restored gameplay. No save-state support enabled. |
| ares v148 / existing private Ridge Racer prefix | PARTIAL | Normal disc/BIOS startup, 600 no-input frames, static native surface captured/reopened privately with byte-identical output; quiet repeat retained | **No reconstructed geometry at this checkpoint.** It does not qualify racing progress, disc changes or full-game compatibility. |
| Other existing ares systems / retail profiles | IMPLEMENTED_UNVERIFIED | Generic renderer packet interfaces are available; pre-existing native/extraction/renderer regressions remain separately recorded | No new per-title scene capture campaign is claimed. Original output and existing extraction limitations remain authoritative. |
| N64 production emulator save/load | NOT_APPLICABLE to capture | Existing disabled capability gate is preserved and regression tested | Capture has no hardware/serializer/continuation interface. M23.7 restrictions apply. |
| Retail/disc PS1 production emulator save/load | NOT_APPLICABLE to capture | Existing disabled gate is preserved; narrow owned exception is not broadened | Static presentation success does not qualify native state restoration. |
| PS1 disc visual continuation | PARTIAL, inherited | M26.5 native tray/content/card results remain separate from visuals | M27 does not repair or qualify the inconsistent original disc presentation. |
| Complete regression stability / PS1 disc-card availability | PARTIAL | Complete Debug 140/140; original card/save tests and non-disc capture cases pass | Complete Release attempt 1 and isolated Release disc repeat 5 fail an observation-off read child with a native access violation. Root cause and correction are unconfirmed; no capture library or Vulkan is used by that child. |
| Capture resource accounting | PARTIAL | Typed size/count budgets, transactional rejection, process memory/timings and balanced mesh/texture retirement measured | Dedicated captured-scene allocator/driver peak VRAM is unverified. Native-UI counters and process commit do not establish it. |
| Physical Print Screen / operating-system interception | IMPLEMENTED_UNVERIFIED | Actual synthetic SDL event follows the same queued screenshot route; rendered controls and preview are checked | Physical keyboard/OS interception is not certified by synthetic input. |

Per-row implementation: [capture format/viewer](SceneCaptures.md),
[source scope and pins](Milestone27ScopeReview.md), the machine-readable M27
acceptance matrix and private executed logs. The separate viewer links renderer,
project and existing runtime libraries; it links no ares/SameBoy target.

Missing/modified resources, unsupported versions/renderer features and unsafe
paths are refused before activation. Old valid presentation remains available;
unresolved native or source semantics remain unknown. Cross-GPU/driver pixel
identity, physical input-device behavior, full-game reconstruction and dynamic
cinematic/audio continuation are unverified or outside M27's static scope.

Shared Scene/Vault/Session types preserve existing projects, authored components,
manual revisions and autosaves. An attached capture can initialize captured-scene review
inside that same project without replacing unrelated drafts; the writer lease
prevents concurrent editors from silently overwriting each other. Private capture,
comparison/review, screenshot and usage evidence is excluded from portable packages.
