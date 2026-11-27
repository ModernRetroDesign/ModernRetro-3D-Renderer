# Selected Ridge Racer title model

Experimental standalone profile root: `examples/reconstruction/m16-ridge-model/profiles`.
It matches only the documented USA CUE SHA-256. It is not installed in the default profile library.

The reviewed `projectionModel` rule selects a complete 29 by 21 grid from copied GTE inputs at the declared program counter and prior observation age. All 560 opaque quads must share a rigid transform, GPU drawing origin and texture source. The derived model-frame camera must project every selected vertex within two pixels of GP0 coordinates relative to that origin. The title's `(0,0)`/`(0,240)` VRAM-buffer offsets are normalized to local viewport coordinates; native-video alignment is independently checked in the documented scenario. This is not general display-window recovery. Missing cells, contradictory evidence, capture drops, unsupported projection or texture data retain native fallback. No missing geometry or depth is synthesized.

Positions and deformation come from native GTE inputs. The 1/32 presentation scale, clipping range and source-group alias 1 are authored conventions. This is a selected model and camera relative to its input coordinate frame. Native gameplay identity, world placement, gameplay state and animation clip semantics remain unavailable. Other title elements and gameplay are outside this contract. Whole-scene PS1 emulation, raster arithmetic and blending are not reproduced by the modern renderer.

The `source` visual uses the actual copied texture page at runtime. The `material` visual assigns an original orange/cyan checker to the same live deforming mesh. It is a material replacement; it keeps source geometry and does not claim commercial mesh suppression. The only bundled image is the original 16 by 16 checker generated for this project. Commercial textures and geometry are never bundled.

Use the standard profile validation CLI with this explicit root. The live profile requires the separately qualified expanded observation SDK described in [the source review](../../../docs/Milestone16Ps1SourceReview.md). The preserved default SDK can truncate this model and must fall back. See the implementation report for actual qualification, limitations and private local replay recipes.
