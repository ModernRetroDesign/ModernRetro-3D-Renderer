# Contributing

Build and run the foundation tests before sending changes. See [Building](docs/Building.md) for headless and GPU test commands. When changing Vulkan resources, include the tested device, driver, and validation status. Include a replay or minimal test for changes to gameplay, timing or frame snapshots.

- Keep emulator, decoder, scene and rendering code independently testable. Route input to the emulator and keep gameplay decisions out of scene reconstruction.
- Add dependency versions, source links, license IDs, and any bundled notices to the [license inventory](THIRD_PARTY_LICENSES.md) before integrating them.
- Use original or demonstrably redistributable assets and test ROMs. Record provenance and terms with the asset.
- Keep generated build output under `out/`. Document observable behavior and verification in [DEVELOPMENT_STATUS.md](DEVELOPMENT_STATUS.md).

Original contributions use the repository's [MIT license](LICENSE).
