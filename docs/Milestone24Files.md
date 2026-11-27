# Milestone 24 source inventory

All changes are scope A: renderer, presentation, original fixtures, profile
authoring, tests and documentation. No core/adapter/hardware behavior change is
included. Existing source and user work are preserved against the 975-file
M23.7 checkpoint; no reset or recovery rollback is performed.

The unchanged baseline is retained at `out/m24-baseline-source.zip`. The completed
private recovery snapshot is `out/m24-final-source.zip`; its per-file SHA-256
manifest and archive digest are recorded privately at
`test-results/milestone24/final-source.private.json`. The snapshot retains existing
local scenario recipes exactly as in the baseline. It excludes generated/private
profiles, ROMs, BIOS, battery saves, state payloads, native binaries and private
captures. It is not a public release/package; no upload is initiated.

## Modified existing files (30)

- [CMakeLists.txt](../CMakeLists.txt)
- [DEVELOPMENT_STATUS.md](../DEVELOPMENT_STATUS.md)
- [README.md](../README.md)
- [cmake/ReleaseFiles.txt](../cmake/ReleaseFiles.txt)
- [include/ModernRetro3dRenderer/Graphics.hpp](../include/ModernRetro3dRenderer/Graphics.hpp)
- [include/ModernRetro3dRenderer/ObservedSprites.hpp](../include/ModernRetro3dRenderer/ObservedSprites.hpp)
- [include/ModernRetro3dRenderer/ProfilePresentation.hpp](../include/ModernRetro3dRenderer/ProfilePresentation.hpp)
- [include/ModernRetro3dRenderer/Profiles.hpp](../include/ModernRetro3dRenderer/Profiles.hpp)
- [include/ModernRetro3dRenderer/Scene.hpp](../include/ModernRetro3dRenderer/Scene.hpp)
- [include/ModernRetro3dRenderer/Sprite.hpp](../include/ModernRetro3dRenderer/Sprite.hpp)
- [include/ModernRetro3dRenderer/UI.hpp](../include/ModernRetro3dRenderer/UI.hpp)
- [profiles/schemas/visual-profile.schema.json](../profiles/schemas/visual-profile.schema.json)
- [shaders/advanced.glsl](../shaders/advanced.glsl)
- [shaders/post.frag](../shaders/post.frag)
- [src/application/ConsoleSession.cpp](../src/application/ConsoleSession.cpp)
- [src/application/ConsoleSession.hpp](../src/application/ConsoleSession.hpp)
- [src/application/Main.cpp](../src/application/Main.cpp)
- [src/profiles/ProfileManager.cpp](../src/profiles/ProfileManager.cpp)
- [src/profiles/ProfilePresentation.cpp](../src/profiles/ProfilePresentation.cpp)
- [src/profiles/ProfileRuntime.cpp](../src/profiles/ProfileRuntime.cpp)
- [src/rendering/UICompositor.cpp](../src/rendering/UICompositor.cpp)
- [src/rendering/VulkanAdvanced.cpp](../src/rendering/VulkanAdvanced.cpp)
- [src/rendering/VulkanPipeline.cpp](../src/rendering/VulkanPipeline.cpp)
- [src/rendering/VulkanRenderer.cpp](../src/rendering/VulkanRenderer.cpp)
- [src/rendering/VulkanRenderer.hpp](../src/rendering/VulkanRenderer.hpp)
- [src/rendering/VulkanSprites.cpp](../src/rendering/VulkanSprites.cpp)
- [src/scene/Graphics.cpp](../src/scene/Graphics.cpp)
- [src/scene/ObservedSprites.cpp](../src/scene/ObservedSprites.cpp)
- [src/scene/Scene.cpp](../src/scene/Scene.cpp)
- [tests/Profiles.cpp](../tests/Profiles.cpp)

## New public source/data files (61)

- [compatibility/art-direction-m24-acceptance.json](../compatibility/art-direction-m24-acceptance.json)
- [compatibility/art-direction-m24.json](../compatibility/art-direction-m24.json)
- [docs/ArtConsistency.md](../docs/ArtConsistency.md)
- [docs/ArtDirection.md](../docs/ArtDirection.md)
- [docs/ArtDirectionCapabilities.md](../docs/ArtDirectionCapabilities.md)
- [docs/ArtDirectionLicensing.md](../docs/ArtDirectionLicensing.md)
- [docs/MaterialCandidates.md](../docs/MaterialCandidates.md)
- [docs/Milestone24CompletionAudit.md](../docs/Milestone24CompletionAudit.md)
- [docs/Milestone24Files.md](../docs/Milestone24Files.md)
- [docs/Milestone24ImplementationReport.md](../docs/Milestone24ImplementationReport.md)
- [docs/Milestone24Plan.md](../docs/Milestone24Plan.md)
- [docs/TextureEnhancement.md](../docs/TextureEnhancement.md)
- [include/ModernRetro3dRenderer/ArtBatch.hpp](../include/ModernRetro3dRenderer/ArtBatch.hpp)
- [include/ModernRetro3dRenderer/ArtDirection.hpp](../include/ModernRetro3dRenderer/ArtDirection.hpp)
- [include/ModernRetro3dRenderer/ArtProfileExport.hpp](../include/ModernRetro3dRenderer/ArtProfileExport.hpp)
- [include/ModernRetro3dRenderer/ArtTexture.hpp](../include/ModernRetro3dRenderer/ArtTexture.hpp)
- [include/ModernRetro3dRenderer/ColorGrade.hpp](../include/ModernRetro3dRenderer/ColorGrade.hpp)
- [profiles/art/classic-pixel.json](../profiles/art/classic-pixel.json)
- [profiles/art/enhanced-pixel.json](../profiles/art/enhanced-pixel.json)
- [profiles/art/hand-painted-2d.json](../profiles/art/hand-painted-2d.json)
- [profiles/art/modern-3d.json](../profiles/art/modern-3d.json)
- [profiles/art/retro-3d.json](../profiles/art/retro-3d.json)
- [profiles/art/stylized-3d.json](../profiles/art/stylized-3d.json)
- [profiles/assets/art/PROVENANCE.json](../profiles/assets/art/PROVENANCE.json)
- [profiles/assets/art/glass-height.rgba](../profiles/assets/art/glass-height.rgba)
- [profiles/assets/art/glass.rgba](../profiles/assets/art/glass.rgba)
- [profiles/assets/art/job.json](../profiles/assets/art/job.json)
- [profiles/assets/art/metal-height.rgba](../profiles/assets/art/metal-height.rgba)
- [profiles/assets/art/metal.rgba](../profiles/assets/art/metal.rgba)
- [profiles/assets/art/stone-height.rgba](../profiles/assets/art/stone-height.rgba)
- [profiles/assets/art/stone.rgba](../profiles/assets/art/stone.rgba)
- [profiles/assets/art/vegetation-height.rgba](../profiles/assets/art/vegetation-height.rgba)
- [profiles/assets/art/vegetation.rgba](../profiles/assets/art/vegetation.rgba)
- [profiles/assets/art/water-height.rgba](../profiles/assets/art/water-height.rgba)
- [profiles/assets/art/water.rgba](../profiles/assets/art/water.rgba)
- [profiles/assets/art/wood-height.rgba](../profiles/assets/art/wood-height.rgba)
- [profiles/assets/art/wood.rgba](../profiles/assets/art/wood.rgba)
- [profiles/schemas/art-direction.schema.json](../profiles/schemas/art-direction.schema.json)
- [profiles/visuals/interface-art.json](../profiles/visuals/interface-art.json)
- [profiles/visuals/n64-art.json](../profiles/visuals/n64-art.json)
- [profiles/visuals/ps1-art.json](../profiles/visuals/ps1-art.json)
- [shaders/video.frag](../shaders/video.frag)
- [shaders/video.vert](../shaders/video.vert)
- [src/application/ArtAcceptance.hpp](../src/application/ArtAcceptance.hpp)
- [src/application/ArtGpuAcceptance.cpp](../src/application/ArtGpuAcceptance.cpp)
- [src/application/ArtNativeAcceptance.cpp](../src/application/ArtNativeAcceptance.cpp)
- [src/application/ConsoleArt.cpp](../src/application/ConsoleArt.cpp)
- [src/application/ConsoleArt.hpp](../src/application/ConsoleArt.hpp)
- [src/art/ArtDirection.cpp](../src/art/ArtDirection.cpp)
- [src/art/ArtProfile.cpp](../src/art/ArtProfile.cpp)
- [src/art/Batch.cpp](../src/art/Batch.cpp)
- [src/art/BatchMain.cpp](../src/art/BatchMain.cpp)
- [src/art/Consistency.cpp](../src/art/Consistency.cpp)
- [src/art/MaterialMaps.cpp](../src/art/MaterialMaps.cpp)
- [src/art/ProfileExport.cpp](../src/art/ProfileExport.cpp)
- [src/art/Texture.cpp](../src/art/Texture.cpp)
- [src/art/TextureConfig.cpp](../src/art/TextureConfig.cpp)
- [tests/ArtDirection.cpp](../tests/ArtDirection.cpp)
- [tests/ArtSchemas.py](../tests/ArtSchemas.py)
- [tools/generate_art_fixtures.py](../tools/generate_art_fixtures.py)
- [tools/generate_art_schema.py](../tools/generate_art_schema.py)

The texture/material library, strict policy parser, consistency analyzer and batch
CLI are in `src/art`. The existing asset registry and presentation/runtime are
extended rather than replaced. Vulkan grading/map use and the five-tab workspace
are in the existing rendering/application layers. New example assets are original
MIT procedural artwork; generated/private revisions remain outside this inventory.
