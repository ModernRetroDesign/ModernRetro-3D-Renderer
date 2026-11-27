> November 25 qualification follow-up: the original four Debug corrections are inventoried in [their report](DebugRegressionCorrections.md). Subsequent owned-fixture timing changes affect `tests/RendererRecordingGpu.cpp` and `tests/RendererM28.py`; the confirmed recording-start correction affects `src/presentation/Recording.cpp`, `tests/Recording.cpp` and the Python origin checks. The final allocation optimization affects `src/project/ProjectIo.cpp` and `tests/RemasterProject.cpp`: identical fixed grammar and reserved names, no cached input verdicts or filesystem/integrity results. See [project-performance evidence](Milestone28ProjectPerformanceInvestigation.md). No upstream emulator source, dependency or public API/ABI changes. Current 500-code-file hashes are frozen in `test-results/m28-hdr-av-20261125-01/validation-final-code.private.json`; the 1,252-file source checkpoint is `validation-candidate-source.private.json` and `.zip`. Current full Release and Debug each pass 154/154, zero skips (753.56 / 1508.18 seconds). Reports, matrices and README are reconciled separately. The inventory below preserves the original M28 implementation checkpoint.

# Milestone 28 source inventory

Compared with the preserved 1,191-file M27 checkpoint; existing work is retained.
Private exact hashes and the current source archive are in `test-results/milestone28/final-source-02.private.json`.
Earlier source/evidence checkpoints remain preserved.
No upstream emulator source, dependency pin or license text is changed.

## Modified

- `CMakeLists.txt`
- `DEVELOPMENT_STATUS.md`
- `README.md`
- `cmake/CopyPublicRuntime.cmake`
- `cmake/ReleaseFiles.txt`
- `compatibility/emulator-observation-policy.json`
- `docs/GameProgressCapabilities.md`
- `docs/SceneCaptureCapabilities.md`
- `include/ModernRetro3dRenderer/OfflineScene.hpp`
- `include/ModernRetro3dRenderer/Performance.hpp`
- `include/ModernRetro3dRenderer/Profiles.hpp`
- `include/ModernRetro3dRenderer/Renderer.hpp`
- `include/ModernRetro3dRenderer/Scene.hpp`
- `profiles/schemas/visual-profile.schema.json`
- `src/application/AudioOutput.cpp`
- `src/application/AudioOutput.hpp`
- `src/application/ConsoleAudio.cpp`
- `src/application/ConsoleSession.cpp`
- `src/application/Main.cpp`
- `src/application/PerformanceWorkspace.cpp`
- `src/application/PerformanceWorkspace.hpp`
- `src/application/ProjectAcceptance.cpp`
- `src/capture/OfflineViewer.cpp`
- `src/capture/PresentationCaptureUi.cpp`
- `src/capture/SceneCapture.cpp`
- `src/capture/SceneCaptureJson.hpp`
- `src/capture/SceneCaptureStorage.cpp`
- `src/profiles/ProfileManager.cpp`
- `src/profiles/ProfilePresentation.cpp`
- `src/project/ProjectValidation.cpp`
- `src/rendering/VulkanAdvanced.cpp`
- `src/rendering/VulkanPipeline.cpp`
- `src/rendering/VulkanRenderer.cpp`
- `src/rendering/VulkanRenderer.hpp`
- `src/rendering/VulkanSprites.cpp`
- `src/rendering/VulkanSwapchain.cpp`
- `tests/AudioOutput.cpp`
- `tests/ReleasePackaging.py`
- `tests/RemasterProject.cpp`
- `tests/SceneCapture.cpp`
- `tools/release_package.py`

## Added

- `cmake/RendererBuild.hpp.in`
- `compatibility/renderer-m28-acceptance.json`
- `docs/Milestone28Baseline.md`
- `docs/Milestone28ImplementationReport.md`
- `docs/Milestone28Licensing.md`
- `docs/Milestone28Performance.md`
- `docs/Milestone28Plan.md`
- `docs/Milestone28ScopeReview.md`
- `docs/Milestone28Verification.md`
- `docs/RendererPresentation.md`
- `docs/RendererPresentationCapabilities.md`
- `include/ModernRetro3dRenderer/Display.hpp`
- `include/ModernRetro3dRenderer/DisplayJson.hpp`
- `include/ModernRetro3dRenderer/PipelineCache.hpp`
- `include/ModernRetro3dRenderer/Recording.hpp`
- `include/ModernRetro3dRenderer/Startup.hpp`
- `shaders/crt.frag`
- `shaders/crt.vert`
- `src/capture/Photo.cpp`
- `src/presentation/Avi.cpp`
- `src/presentation/Avi.hpp`
- `src/presentation/PipelineCache.cpp`
- `src/presentation/Recording.cpp`
- `src/presentation/Startup.cpp`
- `src/rendering/VulkanCache.cpp`
- `src/rendering/VulkanDisplay.cpp`
- `src/rendering/VulkanDisplayOutput.cpp`
- `src/rendering/VulkanRecording.cpp`
- `src/scene/Display.cpp`
- `src/scene/DisplayColor.cpp`
- `tests/Display.cpp`
- `tests/PipelineCache.cpp`
- `tests/Recording.cpp`
- `tests/RendererCacheGpu.cpp`
- `tests/RendererCacheGpu.hpp`
- `tests/RendererDisplayGpu.cpp`
- `tests/RendererDisplayGpu.hpp`
- `tests/RendererM28.py`
- `tests/RendererNativeM28.py`
- `tests/RendererNativeRecording.cpp`
- `tests/RendererNativeRecording.hpp`
- `tests/RendererOutputGpu.cpp`
- `tests/RendererOutputGpu.hpp`
- `tests/RendererRecordingGpu.cpp`
- `tests/RendererRecordingGpu.hpp`
- `tests/Startup.cpp`
- `tests/StartupCatalog.cpp`
- `docs/Milestone28SourceInventory.md`
