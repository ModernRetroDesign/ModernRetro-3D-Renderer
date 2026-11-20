# ares adapter

The optional Windows x64 DLL embeds Famicom, Master System, Mega Drive, Super Famicom and Game Boy Advance from ares v148, commit `0aafd85789215e84e1e43415c07d4c88461b7899`. The project's private `mrrAres*` C ABI crosses the DLL boundary. The application sees `ICartridgeBackend`. Native nodes, pak ownership, coroutines and live pointers stay within the DLL.

1. Validate the cartridge and explicit system when provided. Hash the entire image. Each core receives the cartridge through an in-memory pak with its own attributes and ROM resources.
2. Connect the standard controller for the selected core and power the native system. Derive the clock from the native video rate and publish it as a rational with four decimal places.
3. Apply one input sample and advance the native scheduler through its frame event. The common platform caches the port-one digital buttons, original video callbacks and resampled audio.
4. Publish the frame number, RGBA8 image and available read-only physical regions. The narrow CMake source overlays select synchronous native video and record a visible-frame snapshot before CPU VBlank preparation. Normal source capture still includes the hardware's rendering effects.

Ares uses a process-global platform. Load, step, reset and unload use one owner thread. On same-backend switches, header and hash validation precede replacing the old native core. On a different backend, the cartridge session can stage the candidate first. Reset clears the previously published arrays and restarts the native core. Unload disconnects owned nodes and frees the paks.

NES covers legacy iNES NROM and supports NTSC-U, NTSC-J and PAL. The additional systems publish their own memory regions and controller layouts. GBA uses the original lab bootstrap for no-firmware-call cartridges. The SNES host provides original SPC idle code for ROM-only operation. The ares adapter exposes no save-state API or cartridge persistence. [Per-system scope and aliases](CompatibilityMatrix.md) · [Graphics capture](GraphicsExtraction.md) · [Build and packaging](Building.md)
