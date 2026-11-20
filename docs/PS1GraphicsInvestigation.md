# PlayStation graphics investigation (Milestone 10)

Investigation completed before adding PS1 native overlays on 2026-11-18. Implementation and measured results are tracked separately; the decisions below are not claims of completed support.

## Pinned source and execution

The existing ares v148 archive is retained: commit `0aafd85789215e84e1e43415c07d4c88461b7899`, archive SHA-256 `6d4370c39a2e43f20a934ea86b99aec3315170634f12240a1255c0ac61447d99`. Its `ares/ps1` unity target depends on the m68hc05 processor. The core interprets R3000A instructions, implements the GTE, and rasterizes GP0 primitives into a 1024 by 512 array of 16-bit VRAM words. This GPU does not require a second Vulkan device.

The NTSC-U system identifier is `[Sony] PlayStation (NTSC-U)`. `system/system.cpp` loads a 512 KiB `bios.rom`; CPU reset begins at `0xbfc00000`. The upstream Disc Tray supports an `executable` pak containing `program.exe`, independently of `cd.rom`. `System::power` loads that executable into `cpu.exe`. In `CPU::instructionHook`, reaching `0x80030000` triggers the existing executable loader: it obtains entry, GP and destination from PS-X EXE header offsets 0x10, 0x14 and 0x18, and copies the payload after the 2048-byte header into RAM. This is verified source behavior, not an assumed frontend feature.

Selected legal fixture boot: an original reset stub branches to that upstream loader address. The original executable initializes its own stack, BSS, CP0/GTE and devices, and calls no Sony BIOS services. The adapter must validate the executable bounds before loading. This is a deliberately restricted bare-metal test boot path, not a replacement BIOS or support for arbitrary retail executables. No Sony firmware, SDK, game data or disc images are distributed. Disc-image boot and BIOS service compatibility remain outside the verified path.

Homebrew Mode seeds emulated RAM/VRAM deterministically. The ordinary core otherwise seeds memory from host entropy, which is unsuitable for capture parity tests. The fixture uses the upstream Homebrew Mode setting in both capture configurations.

## Toolchain audit

PSn00bSDK v0.24 resolves to commit `06e65bea3a778b2dae5af77a7935ae3868ddd4d3`. The official tag archive SHA-256 is `8a778ccac94e997973196d0a6f4632cfb659e28cd1a77cb066b597457943ca5a`; a local verified archive and extracted source were inspected. Its pinned `LICENSE.md` licenses the core libraries, CMake and some tools under MPL-2.0, with an additional permission for examples/templates. mkpsxiso/dumpsxiso are separately GPL-2.0-or-later, bundled GCC is GPL-3.0, and ancillary tools have their own notices. These licenses must not be conflated with ares's license.

The selected initial build uses the already pinned Zig 0.14.1 bundled Clang plus LLVM LLD/objcopy, with original freestanding source, instead of importing SDK libraries that expect BIOS services. MIPS-I little-endian output, load delays, GTE assembly, executable layout and actual boot must be verified before declaring this toolchain supported. Native Windows LLVM 20.1.8 lacks MIPS code generation; Zig supplies that backend. No PSn00bSDK source or binary is required or copied into the distributed application by this choice. A PS-X EXE needs no disc authoring tool.

## Observation points and ownership

`gpu/gp0.cpp::writeGP0` receives CPU and DMA words and parses complete commands. `GPU::Render` records the effective draw area/offset, mask bits, texture page/depth, CLUT, texture window, blend mode, colors, coordinates and UVs. `Renderer::queue` submits these pre-raster records; `Render::execute` consumes them. Lines, rectangles and polygons are distinct operations; a quad must retain its source identity even when presented as two triangles.

The pinned accuracy configuration enables a separate GPU renderer thread. Its consumer executes each render under `gpu.vram.mutex`. `Blitter::queue` also acquires that mutex while copying the visible framebuffer before `screen->frame()` and the scheduler frame exit. Full VRAM snapshots and completed-render records must be sealed together under that same lock. Submission records and executed records are different timelines: pending threaded work must not silently be attributed to the displayed frame. Instrumentation may not drain queues, change emulated timing, or introduce a new GPU synchronization policy only when capture is enabled. Bound all buffers and report truncation.

GTE transforms are implemented by `cpu/interpreter-gte.cpp`. RTPS/RTPT call RTP, which multiplies the rotation matrix and translation, updates depth FIFOs, performs perspective division using H/OFX/OFY, and pushes saturated screen coordinates. Input vectors, matrices, projection values and actual output FIFOs can be observed on the CPU thread. Record operation and sequence identity. A GTE call has no inherent game object ID or guaranteed one-to-one relationship with a later GPU packet.

The host owns copied snapshots; no emulator pointer crosses into the Vulkan renderer. CPU RAM and scratchpad snapshots are read-only debugger regions. The existing ares singleton lifetime and stepping boundary remain in force.

## Reconstruction boundaries

GPU positions are screen coordinates and carry no world Z or camera. Raw capture is useful for polygons, ordering, texture references, sprites and diagnostics, but must never be labeled verified world geometry. GTE input vectors and matrices provide stronger transform evidence, though model/view decomposition and object identity can still be ambiguous. The original fixture can expose a versioned, independently checked homebrew debug contract. Any reconstruction using it must be explicitly labeled metadata-assisted, including camera provenance. Unknown programs retain their native framebuffer and partial/raw diagnostics.

VRAM decoding must distinguish 4-bit and 8-bit indexed texels with CLUT lookup from direct 15-bit color (red in the low five bits), zero-color transparency and bit-15 semi-transparency. Texture-window masking precedes lookup; coordinates wrap in 1024 by 512 VRAM. Cache identity includes texels, palette and addressing state. Framebuffer feedback and exact source blend fidelity require explicit limitations if unsupported. Source submission order, executed order and ordering-table DMA links are separate facts.

PS1 source-order compatibility and modern depth-buffer rendering are separate presentation policies. Modern world meshes and directional sprites reuse the common Graphics3DFrame, asset registry, camera, lighting and renderer. N64 RSP/RDP decoding remains independent. No PS1 command or screen coordinate is passed off as an N64 task or inferred universal world scene.

## Verification required

Before completion: boot a real original executable, exercise the serial digital controller, verify source GPU and GTE observations against native output and independent fixture values, validate indexed/direct textures and palette changes, exercise all requested fixtures and live modes, compare capture on/off emulated state and output, measure threaded capture overhead and bounded memory, and run previous systems' regressions. Baseline before PS1 changes: 17/17 tests pass in both Debug and Release. Later integration documents must distinguish measured support from this investigation's design decisions.
