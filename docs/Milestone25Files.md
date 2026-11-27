# Milestone 25 source changes

Compared with the preserved preimplementation 1,040-file source checkpoint.
This list does not misattribute earlier uncommitted milestone/user changes to M25.
Changes are renderer/authoring (A) and public-interface/read-only integration (B).
No emulator source, dependency revision, license text or native state gate changes.

## Added (27)

- `cmake/ProjectLicense.hpp.in`
- `compatibility/remaster-project-m25-acceptance.json`
- `docs/Milestone25Files.md`
- `docs/Milestone25ImplementationReport.md`
- `docs/Milestone25Plan.md`
- `docs/Milestone25Verification.md`
- `docs/RemasterProjectCapabilities.md`
- `docs/RemasterProjects.md`
- `include/ModernRetro3dRenderer/RemasterPackage.hpp`
- `include/ModernRetro3dRenderer/RemasterProject.hpp`
- `src/application/ProjectAcceptance.cpp`
- `src/application/ProjectAcceptance.hpp`
- `src/application/ProjectDraftAdapters.cpp`
- `src/application/ProjectPresentation.hpp`
- `src/application/ProjectWorkspace.cpp`
- `src/application/ProjectWorkspace.hpp`
- `src/project/PackageTransaction.cpp`
- `src/project/ProjectIo.cpp`
- `src/project/ProjectIo.hpp`
- `src/project/ProjectValidation.cpp`
- `src/project/RemasterPackage.cpp`
- `src/project/RemasterProject.cpp`
- `tests/ProjectCrash.py`
- `tests/ProjectCrashChild.cpp`
- `tests/ProjectPerformance.cpp`
- `tests/RemasterFixture.hpp`
- `tests/RemasterProject.cpp`

## Modified (29)

- `CMakeLists.txt`
- `DEVELOPMENT_STATUS.md`
- `README.md`
- `cmake/CopyPublicRuntime.cmake`
- `cmake/Release.cmake`
- `cmake/ReleaseFiles.txt`
- `docs/DevelopmentRoadmap.md`
- `docs/EmulatorIntegrationLimitations.md`
- `docs/ProfileWorkbench.md`
- `include/ModernRetro3dRenderer/ProfileRuntime.hpp`
- `include/ModernRetro3dRenderer/Profiles.hpp`
- `src/application/ConsoleArt.hpp`
- `src/application/ConsoleAudio.cpp`
- `src/application/ConsoleAudio.hpp`
- `src/application/ConsoleCinematic.cpp`
- `src/application/ConsoleCinematic.hpp`
- `src/application/ConsoleEnvironment.hpp`
- `src/application/ConsoleSession.cpp`
- `src/application/ConsoleSession.hpp`
- `src/application/GameAnalysisUi.hpp`
- `src/application/Main.cpp`
- `src/application/ProfileUi.cpp`
- `src/application/ProfileUi.hpp`
- `src/application/ReconstructionWorkspace.hpp`
- `src/profiles/ProfileManager.cpp`
- `src/profiles/ProfileRuntime.cpp`
- `src/rendering/VulkanSprites.cpp`
- `tests/ReleasePackaging.py`
- `tools/release_package.py`

Private build/test scripts, reports, checkpoints and archives remain outside public
source and are recorded separately in the local final audit.
