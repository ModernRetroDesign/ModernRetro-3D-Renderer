# Automatic Windows Debug builds

The `Windows Debug build` workflow prepares an ordinary Visual Studio 2022 x64
developer environment on a GitHub-hosted `windows-2022` runner. It first compiles
and executes a fresh minimal C++ program with `/MDd /Zi /FS`, requiring both
compiler and linker PDB files. It then uses the existing CMake/Ninja build with
`CMAKE_BUILD_TYPE=Debug`, builds the application and all applicable targets, and
retains the actual compiler/configure/build output in that job's fresh directory.
No Debug information or compiler/security settings are changed to avoid C1902.

This is a development-time service. The application remains local-only.

## Owner-triggered native/GPU qualification

The Windows Debug workflow now has a separate `qualify_native_gpu` manual input.
This lane accepts only the repository owner's manual dispatch on `main` or the
reviewed M29 follow-up branch. Supply the exact40-character `qualification_sha`;
the driver requires it to match both the workflow SHA and the clean checkout.
It never accepts PR-triggered work and has no publishing permission or step.
Native/GPU jobs share an exclusive concurrency group and run Release/Debug
sequentially. Logs, test results, private migration inputs and packages remain
on the runner; none are automatically uploaded.

One-time Windows setup uses the existing pinned SDK/toolchain and an ordinary
logged-in graphical session. It does not install a service or change permissions,
execution policy, compiler flags, emulator pins or hardware behavior. The prepared
host uses a short independent root; its work directory and unique checkouts stay
separate from the original project and evidence. The source workspace is never
used as an Actions checkout. Only trusted owner-reviewed source may execute on
this host; a separate folder alone does not isolate untrusted code.

`tools/prepare_native_runner.py prepare` captures the SDK/decoder DLL identities,
private migration baseline, existing dependency-source overrides, CMake/Ninja/
shader tools and Vulkan validation settings from a qualified reference build.
It copies only the allowed validation keys from the reference test environment,
not credentials, agent-control variables or game/firmware locations.
`download` verifies the official Actions runner v2.339.1 archive against its
published SHA256 before bounded safe extraction. It does not execute or register
the downloaded runner, retrieve stored credentials, or overwrite an existing host.
The runner is development infrastructure, separate from application runtime.

The generated `RegisterRunner.cmd` invokes GitHub's normal interactive registration.
The owner obtains the short-lived registration token from the intended repository's
Settings → Actions → Runners → New self-hosted runner page and enters it directly
into that console, never into chat or source. Choose **N** for service installation;
do not replace an existing registered runner. The required labels are `self-hosted`,
`Windows`, `X64`, `mrr-native` and `mrr-gpu`. Then `StartRunner.cmd` supplies the private
configuration and starts the ordinary console runner. Keep its graphical desktop
available and avoid other builds/tests/input during qualification. Existing virtual
controller fixtures retain their no-physical-controller prerequisite.

In Actions → Windows Debug build → Run workflow, select the reviewed source branch,
leave `prepared_native` false, enable `qualify_native_gpu`, and supply its exact
commit SHA. The new driver imports the standard VS2022 x64 developer environment,
uses the normal `/MDd /Zi /FS` probe, configures a fresh Ninja Multi-Config native
application/test build with GPU/stress/migration inputs, and builds both variants.
Actual tests use the unchanged regression wrapper, original test commands,
assertions, deadlines, exclusive resource scheduling and validation requirements.
A core-only/missing-GPU catalog is refused; skipped tests cannot count as passes.
No local execution option fakes GitHub authorization or bypasses the ordinary
Debug environment limitation. `--plan` validates inputs without compiling/running.

The current catalog still contains the explicitly prohibited
`disc_native_observation`. The driver never invokes it: all other registered
cases are planned and executed, and the blocked diagnostic is separately recorded.
Even if every permitted case passes, **the full gate remains incomplete and the
job fails closed**. No registration or assertion is removed to manufacture a full
pass. Any source/SDK drift, failed build/test, missing input or unavailable required
coverage also prevents a pass. Existing N64/retail-PS1 state and PS1 disc restrictions
remain unchanged; no M27.5 investigation is resumed. Release readiness still needs
the existing complete evidence/acceptance gates and human checks; the workflow
does not publish, enable unsupported features or promote partial results.

Current setup/control-plane evidence is in the private native-runner setup report.
Runner registration and real native/GPU results must be verified separately;
successful preparation or public hosted builds are not native qualification.

## Automatic public configuration

After publication, source/build/resource/test changes on pushes and pull requests
trigger the hosted build. Documentation-only changes do not. It can also be
started from GitHub's Actions page using **Run workflow**. The workflow uses a
fresh checkout/build directory, preserves failures and does not cancel older runs
or automatically remove their evidence. GitHub's own hosted-runner lifecycle and
log-retention limits still apply.

This configuration builds the application, Captured Scene Viewer, shared code,
command-line tools and applicable test executables with the pinned CMake
dependencies. It has **no ares or SameBoy SDK and no optional FFmpeg SDK**. Native
adapter branches and decoder-enabled branches therefore need the prepared-native
build below. No Vulkan device, game, GUI or emulator is launched by the build job.

The workflow deliberately performs **compilation only**, plus the minimal compiler
probe. It does not launch both full regression suites after every edit. Existing
`tools/regression.py` selection rules still apply to testing. A green build is not
a passing test suite, M29 acceptance, or full native Debug qualification. No build
products, source ZIPs, ROMs, captures, SDKs, private logs or caches are uploaded as
artifacts by this workflow.

## Prepared emulator-enabled Debug build

To stop manually rebuilding the full local configuration, a one-time setup is
still needed: register a dedicated ordinary Windows x64 GitHub Actions runner
with the existing `mrr-native` label and the working Visual Studio 2022,
CMake/Ninja, Python and pinned SDK/tool environment. Keep its checkout/work
directory separate from the user's source, saves, projects and test evidence.
The workflow does not install a runner or change Windows permissions/security.

Set these existing SDK/tool locations in that runner's **private process/service
environment**, rather than putting personal paths in the public workflow or job
`env` block:

- `MRR_ARES_SDK` and `MRR_ARES_LLVM_DIR`.
- `MRR_SAMEBOY_ROOT`, `MRR_SAMEBOY_LLVM_DIR` and `MRR_RGBDS_DIR`.
- `MRR_N64_ZIG`.
- `MRR_FFMPEG_ROOT`.
- `MRR_ARCHIVE_DIR`.

Use the already qualified pins/build recipes. No dependency upgrade or native
SDK upload is required. All locations must exist; missing inputs fail rather
than silently compiling a mock-only configuration. Existing CMake SDK/content
and FFmpeg gates remain authoritative. Path masks are registered before child
output; prepared-runner log privacy must still be checked during its first run.

On trusted `main`, select **Run workflow → prepared_native** for an initial
build. Once that runner is qualified, setting the repository variable
`MRR_NATIVE_DEBUG_AUTOMATIC` to `true` enables its build on pushes to `main`.
That variable is only an opt-in boolean, never an SDK path or secret. The job
does not run for pull requests. Leave it disabled until the dedicated runner is
ready; a hosted success does not establish that such a runner exists.

The native job registers/builds the available GPU/native test targets but never
runs them. It does not invoke the interrupted PS1 investigation. N64 and
retail/disc PS1 production state restrictions and all disc restrictions remain.
Actual native/GPU/controller/display qualification stays separate, using the
existing evidence-preserving wrapper in its supported environment.

## Current evidence

The first [hosted Debug run](https://github.com/ModernRetroDesign/ModernRetro-3D-Renderer/actions/runs/46033745329)
passed on commit `60d51c4`: MSVC 19.44.35230.0, successful `/MDd /Zi /FS` compiler
and linker PDB checks, and successful application/Captured Scene Viewer links in
about eight minutes. There was no C1902. Non-fatal compiler warnings remain.
This verifies the hosted public configuration's compilation, not its tests or the
prepared-native configuration; the native job was skipped.

The earlier [Compatibility run](https://github.com/ModernRetroDesign/ModernRetro-3D-Renderer/actions/runs/45942561417)
successfully configured and built the app-free **Release** configuration. It ran
38 tests: **36 passed, 2 failed**. `remaster_project` failed the exact license-text
comparison; `foundation` reported `Duplicate profile ID: arena-hybrid` instead
of several expected validation errors. These remain failures, not exclusions or
proof of a compiler error. No test assertion or project code was changed to hide
them. Its original job log and source identity are preserved locally under
`test-results/github-debug-ci-20261127-01/`.

The same two failures recur in [the second Release run](https://github.com/ModernRetroDesign/ModernRetro-3D-Renderer/actions/runs/46033745316).
Their project-side causes are isolated without modifying emulator code:

- CMake's ordinary text read converts CRLF to LF. Project notices now use a
  hexadecimal read and escaped C++ literal chunks, preserving exact source bytes.
  Git attributes retain the canonical `LICENSE` blob bytes across checkouts, so
  existing package notices do not vary with Windows checkout conversion. The
  license itself and the original exact-equality assertion are unchanged.
- A primary profile's lexical Windows path could differ from the catalog's
  canonical spelling. The same file was then counted twice. Validation now uses
  the existing canonical confinement result for the primary path too. Distinct
  duplicate IDs are still rejected. A drive-case regression reproduces the old
  duplicate error and verifies the correction and continued duplicate rejection.

Owned exact-byte fixtures cover LF, CRLF, mixed newlines, UTF-8/quotes/backslashes,
empty text and literal chunk boundaries through the production embedding helper.
The two affected CTest cases pass locally in Release; original cloud failures,
the pre-fix regression and an intermediate synthetic-input writer failure remain
preserved under `test-results/github-regression-fixes-20261127-01/` and the
immutable regression-wrapper results. No existing assertion, timeout, workload,
emulator revision or compatibility restriction is relaxed.

The Compatibility workflow now verifies the complete applicable public-core
catalog in separate Release and Debug jobs using the serial evidence-preserving
wrapper. Its exact CTest transcript is retained in each GitHub job log. CI checks
on the fix commit establish the actual result; targeted local success alone is
not a full gate. This core-only catalog is smaller than the native/GPU desktop
configuration and cannot qualify the full milestone.

The latest full local Debug gate remains 166/169, independently of build-only CI.
See [local-only verification](LocalOnlyVerification.md) and
[the regression workflow](RegressionTestingWorkflow.md).
