# Reconstruction testing

Core tests cover grouping/coherence/overlap, prediction/lifecycle, signature collisions, geometry topology/spaces/shared transforms, ranked assets/licenses/paths, sticky review priority/undo, tile regions/cache/unknowns/slopes, 4/8/16-direction baking/pivots/timing/alpha, project context, generated profiles and counted GPU resource ownership. A bounded benchmark reports actual CPU stage distributions.

Native coverage includes the original NES composite ROM, held-out Master System pack reuse, raw Genesis/SNES/GBA and SameBoy observations, plus qualified N64/PS1 geometry. Candidate generation precedes oracle membership/class checks. Synthetic shapes/motion are engineering/tuning fixtures; native composites and second-system reuse are validation/acceptance fixtures. Thresholds are deterministic rather than trained ML parameters.

Four windowed entries run actual workflows: vulkan_reconstruction_2d, _reuse, _n64, _ps1. A checks composite recognition, reviewed ground/platforms, export/reload and native landing/scrolling. B bakes an authorized model and checks world axes/camera/grounding/visible pixels/depth/full-RAM continuity. C exposes target matches and unknowns. All six F10 panels render.

Run full Debug/Release CTest and mock/native app-free builds. Debug enables Vulkan validation/synchronization checks. Measurements and scope are in [verification](Milestone12Verification.md). Controlled success is not arbitrary commercial-game compatibility.
