# Milestone 27 source inventory

November 24, 2026. Compared against the preserved M26.5 1,164-file source
checkpoint, not the already modified Git working tree. Existing user changes
are preserved. Counts cover this milestone only: 24 modified, 27 added.

## Modified existing files

- `CMakeLists.txt`
- `DEVELOPMENT_STATUS.md`
- `README.md`
- `cmake/CopyPublicRuntime.cmake`
- `cmake/Release.cmake`
- `cmake/ReleaseFiles.txt`
- `compatibility/emulator-observation-policy.json`
- `include/ModernRetro3dRenderer/Camera.hpp`
- `include/ModernRetro3dRenderer/Renderer.hpp`
- `include/ModernRetro3dRenderer/Scene.hpp`
- `src/application/ConsoleSession.cpp`
- `src/application/ConsoleSession.hpp`
- `src/application/Main.cpp`
- `src/application/ProjectWorkspace.cpp`
- `src/application/ProjectWorkspace.hpp`
- `src/project/RemasterPackage.cpp`
- `src/reconstruction/SpriteBaker.cpp`
- `src/rendering/VulkanPipeline.cpp`
- `src/rendering/VulkanRenderer.cpp`
- `src/rendering/VulkanRenderer.hpp`
- `src/rendering/VulkanSprites.cpp`
- `src/scene/Camera.cpp`
- `tests/ReleasePackaging.py`
- `tools/release_package.py`

## Added files

- `include/ModernRetro3dRenderer/SceneCapture.hpp`
- `include/ModernRetro3dRenderer/OfflineScene.hpp`
- `include/ModernRetro3dRenderer/ImageIO.hpp`
- `include/ModernRetro3dRenderer/PrimitiveGeometry.hpp`
- `src/capture/SceneCapture.cpp`
- `src/capture/SceneCaptureStorage.cpp`
- `src/capture/SceneCaptureJson.hpp`
- `src/capture/OfflineScene.cpp`
- `src/capture/OfflineViewer.cpp`
- `src/capture/OfflineViewer.hpp`
- `src/capture/OfflineViewerMain.cpp`
- `src/capture/PresentationCaptureUi.cpp`
- `src/capture/PresentationCaptureUi.hpp`
- `src/scene/ImageIO.cpp`
- `src/scene/PrimitiveGeometry.cpp`
- `tests/SceneCapture.cpp`
- `tests/SceneCaptureGpu.cpp`
- `tests/SceneCaptureGpu.hpp`
- `tests/SceneCaptureFreshProcess.py`
- `docs/Milestone27Plan.md`
- `docs/Milestone27ImplementationReport.md`
- `docs/Milestone27Verification.md`
- `docs/Milestone27ScopeReview.md`
- `docs/Milestone27SourceInventory.md`
- `docs/SceneCaptureCapabilities.md`
- `docs/SceneCaptures.md`
- `compatibility/scene-capture-m27-acceptance.json`

## Preservation

The final local source archive and per-file SHA-256 manifest are recorded in
`test-results/milestone27/final-source.private.json`; the archive contains only
this reviewed source inventory and the prior source checkpoint. ROMs, firmware,
saves/cards, captures, screenshots, private evidence and native binaries are
excluded. Existing original-fixture sources, licenses, dependency pins and
M23.6/M23.7/M26/M26.5 evidence sources remain unchanged. README retains all three
AI/human-supervision disclosure paragraphs. Emulator integration changes are
classified in [the scope review](Milestone27ScopeReview.md).
