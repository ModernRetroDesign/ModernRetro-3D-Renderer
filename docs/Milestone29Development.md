# Milestone 29 development contracts

The phase-1 implementation is in `mrr_experience` (preferences, catalogs, bounded
diagnostics) and `mrr_application_ui` (SDL/ImGui shell). These sit above existing
project/core utilities. No reverse dependency from core modules to project or UI
modules is added. Shared file publication remains below core/project code.

`PreferenceStore` uses the existing validated private-root/lease/atomic-JSON
utilities with a stale-head identity check. Load must succeed before save.
Malformed settings, unsupported versions, aliases and concurrent changes fail
without replacing the existing file. There is no game/project/save/card migration.

The shell owns one bounded control observation vector (64 items) and one font
atlas. Frame changes scale/style without rebuilding/uploading the atlas.
Observations are main-thread only and expire at the next draw. Never expose a
renderer, core pointer or arbitrary callback to an accessibility-provider thread.
Native UI Automation actions/events and real assistive-technology verification
remain pending; see [Accessibility](Accessibility.md).

Input events belong first to an active mapping capture. The native console loop
does not forward captured keyboard/text/gamepad events into ImGui, and the shell
suspends navigation through capture and release. Menu actions are queued and
serviced on the existing owner between frames. A library menu entry does not
initialize a default game; explicit media still goes through existing preflight.
Menus never invoke an emulator serializer, alter hardware or request extra source
frames. Preserve the opt-in Guide policy and the existing Start/F12 controls.

Diagnostic `Summary` is typed and has no arbitrary text/path/attachment slots.
`preview` constructs exact bounded JSON plus integrity metadata. `exportReviewed`
validates the unchanged preview and consent hash before closed-file, same-volume,
atomic no-replace publication. Local `Session` owns a journal lease; only an
explicit normal finish writes a clean marker. Destruction during exception
unwinding does not claim a clean exit. Tests deliberately interrupt an owned
non-emulator child after a completed start marker.

Both CMake runtime staging and the archive builder reject private M29 formats,
including generated small JSON renamed with a non-JSON suffix. This is defense in
depth beside the explicit public allowlist. Do not copy a development tree,
preference directory, journal or private result recursively into a release.

Use `tools/regression.py`. M29 adds `ui_experience`, `ui_navigation`,
`diagnostics_process`, `renderer_m29_interface`, `renderer_m29_native_input` and
`renderer_m29_library_transition`; all remain exclusive. The navigation test is
labelled SDL. The GPU cases use isolated owned roots, explicit validation and
bounded child processes. The native-input case requires the exact original NES
fixture and no connected gamepads; it uses read-only public input/frame
observations and requests no save states. The library-entry case loads no game.
The `upgrade_workflow` contracts use owned temporary files only. The optional
`renderer_m29_upgrade` registration requires an explicit private
`MRR_M29_UPGRADE_BASELINE` CMake file path; it never scans user data automatically.
It verifies old source identities, copies independently, compares actual output
with historical source-bound PNG pixels and revalidates originals/history. It
must report its tested schema/data families and actual validation configuration;
it is not a universal migration gate.
Catalog, locale, UI and diagnostic paths map to actual new tests plus transitive
input/project/privacy obligations. Unknown/changed definitions still broaden to
the full configured suite; no parallel source hashes are refreshed to force speed.

Pure unit/model results do not qualify the full native application. Compilation
inputs for the first ordinary-shell Release/Debug build are frozen in the private
build request. The helper inherits the user's existing Native Tools environment,
preserves logs/source identities, and changes no compiler flags or security
settings. Build success is distinct from targeted, subsystem and complete tests.
Phase-1 ordinary Release/Debug builds and three targeted cases per configuration
passed. Phase-2 ordinary builds also succeeded; their affected Debug selection
retained two failures before an unchanged isolated pass. Current phase-3 inputs
need the separate incremental build request; do not use old Debug binaries to
qualify them. The demo/library handoff must end the
entire previous authoring/resource scope, including its registry lease, before
creating another workspace. Releasing just a lock while the old editor remains
alive would not establish safe ownership.
Final qualification still needs one complete rebuilt Release and genuine Debug
gate, Vulkan validation, package/portable/privacy checks and truthful hardware
limits. See [the phase ledger](Milestone29Verification.md).

The phase-3 request freezes565 compilation-input identities, including embedded
license/schema/demo resources, and identifies each generated executable/DLL after
the build. It builds the existing Release and Debug regression trees and the
separate production Release tree with `BUILD_TESTING=OFF`. Logs/settings/source
identities remain in a new unique private folder. It performs no tests, packaging,
cleanup, flag changes or environment repair. Test-definition review and genuine
regression execution follow only after the build result and hashes are checked.

`recording_m29_boundaries` distinguishes controlled logical time from actual wall
time. `MRR_ENABLE_M29_RECORDING_STRESS` explicitly enables the two120-second cases
and actual2047-MiB case; all remain exclusive. `recording_io_failure` exists only
as a Windows test executable and substitutes API call sites solely in its owned
translation unit. No production injection switch or OS hook is introduced.
`renderer_m29_recording_resize` observes real Vulkan output, exact source pixels,
old-size finalization and new-size continuation. Recording index arithmetic is a
host presentation concern and must never repair or retime an emulator clock.

For the M29 portable candidate, invoke the existing audited package tool with no
`--homebrew` arguments: exclude all ROMs, including owned fixtures. The existing
general `mrr_release` target intentionally bundles owned examples and therefore
does not satisfy that narrower M29 candidate policy unchanged. Include only the
reviewed public data, approved tools, pinned runtime libraries and matching terms
and FFmpeg corresponding source. Build-tree assets are not permission to ship
private profiles, evidence or test executables.
