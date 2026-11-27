# ares adapter

The M23.6 state bridge requires integration SDK marker
`mrr-ares-native-state-2` at the unchanged v148 pin. Rebuild the integration into a
new SDK directory when configuring these sources; do not upgrade ares or replace
the preserved old SDK. The new API reports host snapshot/video publication flags
independently. The existing synchronized serializer and its markers are unchanged.
See the [state investigation](Milestone23-6Investigation.md). Strict native-DLL
identity intentionally rejects states from another SDK build; keep the matching
old build and private files rather than converting payloads or relaxing checks.

Retail N64 cartridges now use normal firmware boot and unchanged pinned MIA cartridge analysis. See [retail loading and integration restrictions](N64RetailLoading.md). Existing demo boot paths remain separate.

Ordinary SNES LoROM/HiROM cartridges now use pinned MIA board metadata and normal VFS save RAM, with a local SPC700 IPL. [SNES loading and restrictions](SnesRetailLoading.md) distinguish connected SRAM from unavailable save-file persistence.

The optional Windows x64 DLL embeds Famicom, Master System, Mega Drive, Super Famicom and Game Boy Advance from ares v148, commit `0aafd85789215e84e1e43415c07d4c88461b7899`. The project's private `mrrAres*` C ABI crosses the DLL boundary. The application sees `ICartridgeBackend`. Native nodes, pak ownership, coroutines and live pointers stay within the DLL.

1. Validate the cartridge and explicit system when provided. Hash the entire image. Each core receives the cartridge through an in-memory pak with its own attributes and ROM resources.
2. Connect the standard controller for the selected core and power the native system. Derive the clock from the native video rate and publish it as a rational with four decimal places.
3. Apply one input sample and advance the native scheduler through its frame event. The common platform caches the port-one digital buttons, original video callbacks and resampled audio.
4. Publish the frame number, RGBA8 image and available read-only physical regions. The narrow CMake source overlays select synchronous native video and record a visible-frame snapshot before CPU VBlank preparation. Normal source capture still includes the hardware's rendering effects.

Ares uses a process-global platform. Load, step, reset and unload use one owner thread. On same-backend switches, header and hash validation precede replacing the old native core. On a different backend, the cartridge session can stage the candidate first. Reset clears the previously published arrays and restarts the native core. Unload disconnects owned nodes and frees the paks.

NES covers legacy iNES NROM and supports NTSC-U, NTSC-J and PAL. The additional systems publish their own memory regions and controller layouts. GBA uses the original lab bootstrap for no-firmware-call cartridges. Only the exact SNES lab fixtures (including the existing unmatched-profile padding variant) retain their original SPC idle program; ordinary cartridges require local `ipl.rom`. The ares adapter now manages private SNES/N64 cartridge files through normal VFS media. Other ares families still lack file persistence, and save states remain unavailable. [Private save files](SaveFilePersistence.md). [Per-system scope and aliases](CompatibilityMatrix.md) · [Graphics capture](GraphicsExtraction.md) · [Build and packaging](Building.md)
