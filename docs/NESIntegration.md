# NES and Famicom integration

Launch `ModernRetro3dRenderer.exe --nes-demo` after building with the ares SDK. The app starts the original Signal Yard cartridge and opens the source and enhanced 2D views side by side when the first verified frame is ready. Select **Signal Yard · Sprites in 3D** or **Signal Yard · Full 3D** under **Theme**. **F7** cycles original, replacement and side-by-side. **F6** reloads the theme. **P** pauses or resumes, **.** steps while paused, and **R** resets the core. [Build instructions](Building.md)

Move with the arrows, A/D, the gamepad D-pad or the left stick. Use Z, Space or gamepad south for A to jump. X or gamepad east supplies B. Return and Backspace supply Start and Select. The game uses A and the D-pad for gameplay. The optional SDL audio stream consumes 48 kHz stereo samples from the core.

| System ID | ares variant | Measured nominal rate | Presentation |
| --- | --- | --- | --- |
| `nes-ntsc` | NTSC-U | 60.0985 Hz | Original and all three Signal Yard themes |
| `famicom` | NTSC-J | 60.0985 Hz | Original video and hardware inspection |
| `nes-pal` | PAL | 50.0070 Hz | Original video and hardware inspection |

The homebrew profile binds to NTSC-U. Pass `--nes-demo --system nes-pal` or `--nes-demo --system famicom` to run the same image with regional timing and original video. For other homebrew, use `--rom PATH` or the **ROM path** control. Supported iNES NROM images with unknown hashes use the original framebuffer. Mapper and format limits are described in the adapter guide. [Cartridge support](AresAdapter.md)

**Memory** shows regions, physical sizes, bank sizes, hexadecimal offsets, signed and unsigned values, changes across frames, and watches. **Graphics** or **F8** opens the pattern, nametable, palette, OAM and PPU latch inspector. **Alignment** shows same-frame OAM and replacement anchors with optional ground and deck guides. The Vulkan GPU smoke directly compares original pixels with core output, checks mapped actor and collision heights, changes themes during live execution, tests keyboard and a virtual gamepad, then loads an unmatched ROM and switches families in the same application. [Extraction reference](NESGraphicsExtraction.md)

## Milestone 14 cartridge and inspection scope

Bounded iNES/NES 2.0 layouts now cover the reviewed common mapper 0–4 paths, with unsupported submappers, trainers, four-screen and exponent encodings still rejected. Mapper-visible CHR/nametable snapshots include current bank/RAM state. Shared analysis metadata uses the captured sprite pattern control, including 8x16 bank/base-tile rules and flips. Logical mirroring tests compare mapped bytes rather than snapshot host-pointer aliasing. This does not establish scanline-exact reconstruction across every mid-frame bank change. [Commercial measurements](Milestone14Verification.md).
