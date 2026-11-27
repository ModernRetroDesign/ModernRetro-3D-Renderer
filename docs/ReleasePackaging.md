# Local release packaging

Milestone 22 decoder-enabled builds additionally pass the configured
`MRR_FFMPEG_ROOT` as `--ffmpeg-sdk` to the local package tool. The package gate
re-audits actual FFmpeg 8.0.3 runtime exports/configuration and file hashes,
then includes exactly five matching shared DLLs plus corresponding unmodified
source archive, build recipe/configuration, changes record, SDK identity and full
LGPL terms. The ZIP verifier checks those identities again. A decoder-linked
application without this source bundle is rejected before package creation.
No installed FFmpeg encoder, SDK directory scan or import library is packaged.
Owned M22 movies/portraits/profiles and the two separately named original
cartridges are explicit additions to the public allowlist. Private generated
cinematic drafts/evidence and all user media/saves remain excluded.

The packaging changes address F01 and F02 from the [licensing audit](licensing-audit/LICENSE_COMPLIANCE_ACTION_PLAN.md). They add complete runtime notices and an explicit public-file boundary. Emulator source, native SDK binaries, dependency pins and existing license files are unchanged. Historical audit findings remain preserved; this document records the subsequent remediation.

## Build a local Windows archive

From the existing configured build and developer environment:

```powershell
cmake --build out/build/verified --config Release --target mrr_release --parallel 8
```

The target builds the application/tools using the existing configuration, reproduces the committed notice bundle from the pinned dependency sources, and creates a new directory and ZIP under `out/build/verified/packages/Release`. The build prints both exact paths. It does not upload, publish, relicense, install dependencies or overwrite prior packages. Packaging uses the existing Python build/QA tool and its standard library; ordinary runtime-data staging still uses CMake alone. The release target currently supports Windows; no new cross-platform packaging qualification is implied.

Use this archive as the release candidate. The shared `Release/` developer directory can contain tests, private authoring work and stale files from previous builds. Existing private files there are deliberately preserved. They are not inputs to the fresh release package. Do not ZIP the entire developer directory or SDK.

## Included files and exclusion rules

`cmake/ReleaseFiles.txt` explicitly lists reviewed public profiles/assets, compatibility metadata and the three common notice files. Adding a public runtime file requires a reviewed manifest addition. Merely adding a file below `profiles/games`, `profiles/assets` or a tracked directory does not opt it into release distribution.

The package additionally selects only the configured application, four supported CLI tools where built, shader binaries, enabled emulator DLLs/notices and named original homebrew fixtures. Test executables, compiler/assembler tools, SDKs, private captures and user firmware/game files are not enumerated. `profiles/generated`, `profiles/analysis`, community quarantine, other private paths and unlisted files are excluded. No directory-wide runtime scan or recursive development-tree copy is used. Traversal, duplicate/case-alias names, reserved Windows filenames and source symlinks/reparse points are rejected.

Every package starts in a fresh unique directory. Existing private data and earlier outputs are never recursively removed. A per-file SHA-256 `release-manifest.json` records relative paths without private source paths. The ZIP is reopened and checked against the selected input list and digests before the target reports success. These checks establish local payload integrity; they are not a signed authenticity certificate or a content-rights adjudication.

The normal application build now copies the same public allowlist and common notices into its working directory instead of copying all source profiles/compatibility recursively. It does not delete earlier developer/private files. The dedicated release target is the clean publication boundary.

## Notice provenance

New `THIRD_PARTY_NOTICES.txt` contains full pinned upstream notices for application JSON and its embedded contributors, SDL and its stb/HIDAPI/yuv/libm/stdlib material, Vulkan headers and Apache terms, application volk, Dear ImGui, its embedded stb code and default ProggyClean font. Existing `LICENSE` and `THIRD_PARTY_LICENSES.md` are copied byte-for-byte. Native `LICENSE.Ares`, `LICENSE.ymfm`, `LICENSE.N64` and `LICENSE.SameBoy` are copied unchanged when those backends are enabled.

The bundle preserves upstream text and attribution. It does not change any upstream grant, replace component terms with project MIT or add a distribution restriction. Test executables and GPL build tools are outside this app archive; the separate SDK/tool distribution issue F03 remains conditional and is not addressed by bundling those tools here. Vendor runtimes/drivers and user content still need their own applicable rights if separately redistributed.

To verify the committed notice text against the already fetched dependencies:

```powershell
python tools/release_package.py notices --source . --dependencies out/build/verified/_deps --output THIRD_PARTY_NOTICES.txt --check
```

The same command without `--check` regenerates only the new notice bundle from existing pinned files. It does not edit original license files. A dependency upgrade is a separate authorization and audit decision; this command does not select new versions.

## Verification

`release_packaging` exercises synthetic private/unlisted files, stale previous packages, notice passthrough, path/case collisions, missing notices, unexpected ZIP payloads and source links. On Windows it uses a junction if ordinary symlink creation requires privileges. `release_notices` independently reproduces the committed text from local dependency files. Both are registered alongside existing native/rendering tests where their prerequisites exist.

Local remediation evidence is recorded in ignored `out/release-packaging-*.log` and subsequent scope/package checks. The final verification includes the complete Release regression suite, actual packaged executable smokes and exact core/dependency/license identity comparisons. Nothing was published as part of the fix.

Verified November 20, 2026:

- Full Release suite: **50/50**, including 23 GPU-labelled tests (135.61 seconds).
- Affected Debug suite: **18/18**, including 15 Vulkan tests (71.11 seconds), with validation enabled and no reported VUID/validation errors.
- Clean ZIP extraction: **17/17** actual runtime/CLI scenarios, covering all eight console families, materials, profiles, 2D/3D reconstruction, template reuse and authoring.
- Final notice refresh: packaging and exact notice reproduction **2/2**. It adds pinned HIDAPI contributor headers; all executable, DLL, shader, asset and profile bytes match the archive used for the runtime smokes.
- Final archive: **219 payload files plus the integrity manifest**, all three common notice files and four enabled native notice files, zero private paths and zero test executables.

The first deeply nested authoring smoke hit the existing Windows path-length limit. Its failure evidence is retained; the unchanged packaged executable passes when the isolated test output uses a short working directory. This packaging fix does not alter that authoring-path limitation or emulator execution. Normal private source drafts and older developer outputs remain intact.
