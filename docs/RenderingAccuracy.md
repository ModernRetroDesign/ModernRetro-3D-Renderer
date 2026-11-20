# Rendering accuracy

Accuracy metrics retain their reference provenance. Native pixels, qualified geometry/camera packets, source object transforms and authored replacement expectations establish different facts. Missing references are unavailable, never perfect zeroes.

Checkpoint evaluation measures world position/orientation/scale, explicit world bounds, normalized projected displacement, authored-viewport screen displacement and camera alignment. It checks replacement kind/asset/actor/rule, duplicates, suppression and absent/despawned objects. Independent class/clock references require actual observations.

F11 shows original and reconstructed images plus difference, overlay and side-by-side when dimensions match. The image utility computes RGBA mean/maximum error and changed-pixel fraction. Only an explicit golden reference/tolerance enforces pixel equality; modern artistic changes need not match original pixels.

Owned images are labelled with their checkpoint; the checkpoint slider selects metric records. A metadata-only imported report cannot borrow the current run's images. Interactive rendering processes UI input while omitting overlay pixels from scene-only captures, so controls remain usable during stepping without contaminating accuracy evidence.

Vulkan visualization readback is sampled from the authored viewport after letterboxing. Native framebuffer hashing uses unscaled bytes. The image comparator itself performs no resizing.

A–D live pixel probes verify fixture sprite visibility, retained environment and foreground depth. They do not prove arbitrary retail hidden geometry. See [geometry](GeometryReconstructionValidation.md).

