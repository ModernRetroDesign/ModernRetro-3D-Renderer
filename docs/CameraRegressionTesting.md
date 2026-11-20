# Camera regression testing

Camera references are explicit checkpoint cameras or qualified native decoded cameras with separately authored intentional adjustments. The existing follow offset moves the eye only, leaving the target unchanged.

Metrics check eye/target alignment, projection type/FOV/orthographic height, normalized projected object displacement and authored-viewport pixels. Both matrices use the manifest aspect ratio. Missing camera/world points are unavailable.

Native 3D association uses the immutable graphics packet's sourceFrame. The ROM's committed simulation tick can differ from the emulator frame counter. A core regression test preserves that distinction; packet/video associations remain checked.

The original N64 acceptance renders source geometry and camera, then meshes/sprites while orbiting. Camera-driven directional bins and original three-axis movement are observed. Metadata-assisted PS1 world interpretation remains restricted to qualified packets.

Free-camera inspection displays captured geometry and can omit hidden/unsupported effects. It is not evidence of complete retail-world reconstruction.

