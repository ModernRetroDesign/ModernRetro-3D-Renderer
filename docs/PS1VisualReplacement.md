# PS1 visual replacement

Launch `ModernRetro3dRenderer.exe --console-demo ps1`. F7 cycles native framebuffer, replacement and comparison. The normal Theme selector switches profiles without resetting the emulator:

| Profile | Presentation |
| --- | --- |
| `ps1-original-geometry` | Actual recovered world polygons in Vulkan with modern Z |
| `ps1-source-order` | Actual world polygons in captured submission order, no Z test/write |
| `ps1-meshes` | Authored meshes replace verified player/enemy mappings |
| `ps1-sprites` | Animated directional sprites replace all three characters |
| `ps1-hybrid` | Sprite player and mesh enemies |
| `ps1-debug-geometry` | Shared shaded-normal diagnostic view |

The original native framebuffer is a separate primary mode and retains the complete screen-only fixture strip. World reconstruction does not pretend those rectangles/lines are 3D objects. The source-order profile reproduces world ordering, but exact PS1 affine texture interpolation, edge/mask behavior and semi-transparent arithmetic remain native-video reference features.

All profiles are ordinary version-one JSON. They reuse the existing asset registry, per-instance suppression, mesh and texture replacement, robot atlas, directional animation, camera, PBR/shadow/HDR/light pipeline and transactional save-copy editor. Player/enemy original meshes are removed only through matching verified source IDs; all other source world geometry remains. The prop demonstrates material/texture-only replacement.

Live tests switch all six profiles and compare the 1024-byte gameplay telemetry before/after selection. The sprite profile requires three sprite replacements, and the source-order profile requires its complete ordered polygon list and explicit renderer policy. The unpaced moving test exercises ROM input, camera, animation and stable live frame association. Captures are written as `out/ps1-*.ppm` by the smoke test. [Development status](../DEVELOPMENT_STATUS.md) records measured results and limits.
