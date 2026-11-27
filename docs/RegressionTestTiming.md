# Regression timing and resource inventory

November 25, 2026. The configured Windows builds register **154 tests per configuration**. This baseline inventory uses the retained same-runtime-source complete Release 753.56s and Debug 1508.18s runs. These are historical observations, not new timeouts or current stability guarantees. The workflow's new complete gates fail: Release 144/154 and Debug 146/154, zero skips. See [current results and timing comparison](RegressionWorkflowReport.md); private per-case current durations are retained in the stage JUnit and result JSON.

There are 73 existing RUN_SERIAL properties, 22 tests without labels, 62 GPU-labelled tests, and no declared test DEPENDS/FIXTURES/RESOURCE_LOCK properties in these two inventories. Several GPU/native tests lack RUN_SERIAL, so arbitrary raw `ctest -j` is not a verified policy. The wrapper never edits these definitions: six reviewed CPU tests may share two workers; all other 148 tests run exclusively in a separate serial phase. Any reviewed source or configured command/property drift disables that parallel group. Tests with declared dependencies/fixtures use one serial phase to preserve ordering.

## Twenty slowest Debug tests

| Test | Release seconds | Debug seconds |
| --- | --- | --- |
| remaster_project_performance | 104.850 | 141.763 |
| vulkan_project_native | 87.430 | 135.507 |
| compatibility_vulkan_acceptance | 41.549 | 81.767 |
| foundation | 16.461 | 69.215 |
| vulkan_character_n64 | 12.041 | 65.575 |
| vulkan_character_ps1 | 10.441 | 64.700 |
| vulkan_cinematic_n64 | 30.212 | 61.103 |
| game_library | 1.289 | 44.226 |
| vulkan_enhanced2d_native | 7.989 | 42.026 |
| vulkan_cinematic | 12.474 | 38.965 |
| remaster_project | 21.072 | 37.124 |
| scene_capture_fresh_owned | 16.080 | 33.474 |
| profile_workbench | 3.681 | 30.913 |
| vulkan_audio | 3.050 | 28.496 |
| disc_native_observation | 18.678 | 27.297 |
| application_progress_process | 12.694 | 21.410 |
| renderer_m28_photo | 7.895 | 19.583 |
| renderer_m28_native_observation | 14.216 | 19.279 |
| compatibility_ares_2d | 9.261 | 18.709 |
| savestate_n64_software_investigation | 23.483 | 16.641 |

## Twenty slowest Release tests

| Test | Release seconds | Debug seconds |
| --- | --- | --- |
| remaster_project_performance | 104.850 | 141.763 |
| vulkan_project_native | 87.430 | 135.507 |
| compatibility_vulkan_acceptance | 41.549 | 81.767 |
| vulkan_cinematic_n64 | 30.212 | 61.103 |
| savestate_n64_software_investigation | 23.483 | 16.641 |
| remaster_project | 21.072 | 37.124 |
| disc_native_observation | 18.678 | 27.297 |
| foundation | 16.461 | 69.215 |
| scene_capture_fresh_owned | 16.080 | 33.474 |
| renderer_m28_native_observation | 14.216 | 19.279 |
| application_progress_process | 12.694 | 21.410 |
| vulkan_cinematic | 12.474 | 38.965 |
| vulkan_character_n64 | 12.041 | 65.575 |
| audio_native | 10.820 | 11.442 |
| vulkan_character_ps1 | 10.441 | 64.700 |
| vulkan_art_cinematic | 9.908 | 10.152 |
| ares_headless | 9.483 | 13.610 |
| compatibility_ares_2d | 9.261 | 18.709 |
| cartridge_progress_process | 9.133 | 9.135 |
| vulkan_environment_n64 | 8.601 | 15.945 |

## Every registered test

Resources: `gpu/native-exclusive` includes all actual GPU-labelled tests, even with no serial property; `native-exclusive` also covers unlabelled native/headless tests. `filesystem-or-unreviewed-exclusive` is conservative. Benchmark labels and functional expensive tests remain in complete regression and are included whenever their changed area requires them. Existing 180-second project-performance and all other limits stay unchanged.

| Test | Release s | Debug s | Labels | Existing serial | Workflow resource |
| --- | --- | --- | --- | --- | --- |
| cinematic_decoder_audit | 0.128 | 0.129 | cinematic;compliance | False | filesystem-or-unreviewed-exclusive |
| cinematic | 0.224 | 0.353 | cinematic | False | reviewed-cpu-guarded |
| file_publication | 0.337 | 0.350 | privacy;publication | False | filesystem-or-unreviewed-exclusive |
| art_direction | 0.522 | 3.246 | art;profiles | False | filesystem-or-unreviewed-exclusive |
| environment | 0.033 | 0.064 | environment;profiles | False | filesystem-or-unreviewed-exclusive |
| audio | 0.903 | 1.027 | audio | False | reviewed-cpu-guarded |
| local_recording | 1.091 | 0.969 | audio;privacy;recording | False | filesystem-or-unreviewed-exclusive |
| display_settings | 0.018 | 0.040 | (none) | False | reviewed-cpu-guarded |
| renderer_pipeline_cache | 1.410 | 1.545 | cache;privacy;renderer | False | filesystem-or-unreviewed-exclusive |
| renderer_startup | 0.066 | 0.097 | privacy;renderer;startup | False | filesystem-or-unreviewed-exclusive |
| scene_capture | 2.910 | 3.561 | capture;privacy;project | False | filesystem-or-unreviewed-exclusive |
| controller_profiles | 0.142 | 0.272 | input;privacy | False | filesystem-or-unreviewed-exclusive |
| remaster_project | 21.072 | 37.124 | privacy;project | False | filesystem-or-unreviewed-exclusive |
| remaster_project_performance | 104.850 | 141.763 | performance;privacy;project | False | performance-exclusive |
| launch_preflight | 0.303 | 0.377 | launch;privacy;progress | False | filesystem-or-unreviewed-exclusive |
| game_progress_files | 0.643 | 0.367 | privacy;progress | False | filesystem-or-unreviewed-exclusive |
| game_disc_sets | 0.043 | 0.057 | media;privacy | False | filesystem-or-unreviewed-exclusive |
| audio_native | 10.820 | 11.442 | audio;gpu;native | True | gpu/native-exclusive |
| audio_output | 0.146 | 0.163 | audio | False | filesystem-or-unreviewed-exclusive |
| renderer_m28_cache | 2.190 | 3.374 | gpu;m28;privacy;renderer | False | gpu/native-exclusive |
| renderer_m28_crt | 3.969 | 10.009 | gpu;m28;privacy;renderer | False | gpu/native-exclusive |
| renderer_m28_photo | 7.895 | 19.583 | gpu;m28;privacy;renderer | False | gpu/native-exclusive |
| renderer_m28_recording | 5.296 | 8.006 | gpu;m28;privacy;renderer | False | gpu/native-exclusive |
| renderer_m28_recording_hdr | 5.358 | 8.182 | gpu;m28;privacy;renderer | False | gpu/native-exclusive |
| renderer_m28_hdr | 4.628 | 9.005 | gpu;m28;privacy;renderer | False | gpu/native-exclusive |
| renderer_m28_native_observation | 14.216 | 19.279 | gpu;m28;native;privacy;renderer | False | gpu/native-exclusive |
| controller_sdl_routing | 0.123 | 0.223 | input;privacy;sdl | False | filesystem-or-unreviewed-exclusive |
| vulkan_project_native | 87.430 | 135.507 | gpu;native;privacy;project | True | gpu/native-exclusive |
| savestate_storage | 0.074 | 0.096 | privacy;savestate | True | native-exclusive |
| vulkan_savestate_gameboy | 2.069 | 3.285 | gpu;native;savestate | True | gpu/native-exclusive |
| vulkan_savestate_ui | 2.363 | 4.419 | gpu;native;savestate | True | gpu/native-exclusive |
| vulkan_savestate_audio | 1.981 | 2.895 | gpu;native;savestate | True | gpu/native-exclusive |
| vulkan_savestate_cinematic | 2.039 | 2.986 | gpu;native;savestate | True | gpu/native-exclusive |
| vulkan_savestate_ps1 | 3.860 | 7.061 | gpu;native;savestate | True | gpu/native-exclusive |
| savestate_sameboy | 0.207 | 0.216 | native;savestate | True | native-exclusive |
| savestate_ares_native_recovery | 1.187 | 1.200 | native;savestate | True | native-exclusive |
| savestate_ares_nes-ntsc | 1.023 | 0.395 | native;savestate | True | native-exclusive |
| savestate_ares_famicom | 0.629 | 0.396 | native;savestate | True | native-exclusive |
| savestate_ares_nes-pal | 0.615 | 0.436 | native;savestate | True | native-exclusive |
| savestate_ares_master-system | 0.491 | 0.259 | native;savestate | True | native-exclusive |
| savestate_ares_mark-iii | 0.462 | 0.235 | native;savestate | True | native-exclusive |
| savestate_ares_genesis | 0.531 | 0.592 | native;savestate | True | native-exclusive |
| savestate_ares_mega-drive | 0.837 | 0.536 | native;savestate | True | native-exclusive |
| savestate_ares_snes | 0.962 | 1.014 | native;savestate | True | native-exclusive |
| savestate_ares_super-famicom | 0.947 | 0.696 | native;savestate | True | native-exclusive |
| savestate_ares_gba | 0.831 | 0.671 | native;savestate | True | native-exclusive |
| savestate_n64_limitation | 3.738 | 3.684 | limitation;native;savestate | True | native-exclusive |
| savestate_n64_software_investigation | 23.483 | 16.641 | limitation;native;savestate | True | native-exclusive |
| savestate_ares_ps1 | 1.117 | 0.985 | native;savestate | True | native-exclusive |
| enhanced2d | 0.014 | 0.028 | (none) | False | reviewed-cpu-guarded |
| enhanced2d_native | 1.298 | 1.368 | enhanced2d;native | False | native-exclusive |
| performance | 0.057 | 0.583 | (none) | False | reviewed-cpu-guarded |
| character | 0.232 | 2.282 | (none) | False | reviewed-cpu-guarded |
| compatibility | 0.203 | 0.668 | (none) | False | filesystem-or-unreviewed-exclusive |
| file_publication_processes | 0.866 | 0.545 | crash;privacy;publication | False | filesystem-or-unreviewed-exclusive |
| remaster_project_crash | 3.084 | 2.293 | crash;privacy;project | False | filesystem-or-unreviewed-exclusive |
| performance_reports | 0.109 | 0.102 | (none) | False | filesystem-or-unreviewed-exclusive |
| character_bake_export | 1.429 | 3.799 | (none) | False | filesystem-or-unreviewed-exclusive |
| release_packaging | 1.615 | 1.413 | compliance;packaging | False | filesystem-or-unreviewed-exclusive |
| release_notices | 0.107 | 0.107 | compliance;packaging | False | filesystem-or-unreviewed-exclusive |
| release_notice_sources | 0.334 | 0.369 | compliance;packaging | False | filesystem-or-unreviewed-exclusive |
| emulator_scope | 0.137 | 0.117 | compatibility;scope | False | filesystem-or-unreviewed-exclusive |
| sprite_reference_metrics | 0.071 | 0.066 | reconstruction | False | filesystem-or-unreviewed-exclusive |
| track_continuity_metrics | 0.074 | 0.067 | reconstruction | False | filesystem-or-unreviewed-exclusive |
| art_schemas | 0.207 | 0.185 | art;profiles;schemas | False | filesystem-or-unreviewed-exclusive |
| audio_profile_schemas | 0.187 | 0.181 | audio;profiles | False | filesystem-or-unreviewed-exclusive |
| cinematic_profile_schemas | 0.190 | 0.176 | (none) | False | filesystem-or-unreviewed-exclusive |
| environment_profile_schemas | 0.241 | 0.226 | environment;profiles | False | filesystem-or-unreviewed-exclusive |
| profile_workbench_schemas | 0.173 | 0.165 | (none) | False | filesystem-or-unreviewed-exclusive |
| compatibility_schemas | 0.772 | 0.761 | compatibility | False | filesystem-or-unreviewed-exclusive |
| game_library | 1.289 | 44.226 | compatibility | False | filesystem-or-unreviewed-exclusive |
| compatibility_gameboy | 1.189 | 3.796 | compatibility;native | True | native-exclusive |
| vulkan_art_cinematic | 9.908 | 10.152 | art;cinematic;gpu;native | True | gpu/native-exclusive |
| vulkan_art_ui | 4.542 | 8.802 | art;gpu;native | True | gpu/native-exclusive |
| vulkan_art_n64 | 7.345 | 11.651 | art;gpu;native | True | gpu/native-exclusive |
| vulkan_art_ps1 | 5.101 | 9.481 | art;gpu;native | True | gpu/native-exclusive |
| vulkan_audio | 3.050 | 28.496 | audio;gpu;native | True | gpu/native-exclusive |
| vulkan_cinematic | 12.474 | 38.965 | cinematic;gpu;native | True | gpu/native-exclusive |
| vulkan_cinematic_n64 | 30.212 | 61.103 | cinematic;gpu;native | True | gpu/native-exclusive |
| compatibility_ares_2d | 9.261 | 18.709 | compatibility;native | True | native-exclusive |
| compatibility_n64 | 5.310 | 7.306 | compatibility;native | True | native-exclusive |
| compatibility_ps1 | 2.271 | 6.146 | compatibility;native | True | native-exclusive |
| compatibility_vulkan_acceptance | 41.549 | 81.767 | compatibility;gpu | True | gpu/native-exclusive |
| reconstruction | 0.223 | 1.630 | (none) | False | filesystem-or-unreviewed-exclusive |
| game_analysis | 0.160 | 0.390 | (none) | False | filesystem-or-unreviewed-exclusive |
| profile_workbench | 3.681 | 30.913 | (none) | False | filesystem-or-unreviewed-exclusive |
| foundation | 16.461 | 69.215 | (none) | False | filesystem-or-unreviewed-exclusive |
| profile_cli | 0.468 | 0.379 | (none) | False | filesystem-or-unreviewed-exclusive |
| profile_m16_ridge_model | 0.437 | 0.044 | (none) | False | filesystem-or-unreviewed-exclusive |
| profile_m16_smb_reference | 0.304 | 0.049 | (none) | False | filesystem-or-unreviewed-exclusive |
| profile_m17_smb_scene_reference | 0.492 | 0.051 | (none) | False | filesystem-or-unreviewed-exclusive |
| gameboy_progress_process | 1.065 | 1.017 | native;privacy;progress | False | native-exclusive |
| sameboy_headless | 1.469 | 4.974 | (none) | False | native-exclusive |
| ps1_progress_process | 1.679 | 1.735 | native;privacy;progress | False | native-exclusive |
| ps1_adapter_progress_process | 2.517 | 2.655 | native;privacy;progress | False | native-exclusive |
| ps1_progress_port2_process | 1.597 | 1.690 | native;privacy;progress | False | native-exclusive |
| ps1_adapter_progress_port2_process | 2.537 | 2.584 | native;privacy;progress | False | native-exclusive |
| ps1_hot_media | 1.013 | 1.274 | input;native;privacy;progress | False | native-exclusive |
| disc_fixture_sectors | 0.952 | 0.948 | homebrew;media | False | filesystem-or-unreviewed-exclusive |
| disc_native_observation | 18.678 | 27.297 | diagnostic;media;native;privacy;progress | False | native-exclusive |
| controller_native_process | 2.294 | 2.487 | input;native;privacy;progress;sdl | False | native-exclusive |
| game_progress_workflow | 0.829 | 0.950 | native;privacy;progress;ui | False | native-exclusive |
| progress_performance | 2.142 | 2.234 | native;performance;progress;sdl;ui | False | native-exclusive |
| reconstruction_native | 2.009 | 2.117 | (none) | False | native-exclusive |
| reconstruction_n64 | 2.009 | 2.098 | gpu | False | gpu/native-exclusive |
| reconstruction_ps1 | 0.517 | 0.535 | gpu | False | gpu/native-exclusive |
| analysis_native | 4.832 | 7.439 | (none) | False | native-exclusive |
| profile_batch_native | 6.006 | 11.015 | compatibility;native | True | native-exclusive |
| ps1_native | 2.287 | 2.433 | (none) | False | native-exclusive |
| analysis_n64 | 3.363 | 7.094 | gpu | False | gpu/native-exclusive |
| n64_native_controllers | 1.859 | 1.900 | input;n64;native | True | native-exclusive |
| n64_native | 8.542 | 8.517 | gpu | False | gpu/native-exclusive |
| progress_storage_crash | 0.939 | 0.399 | privacy;progress;storage | False | filesystem-or-unreviewed-exclusive |
| private_save_storage | 0.377 | 0.291 | native;privacy | False | native-exclusive |
| cartridge_progress_metadata | 0.052 | 0.046 | media;native;progress | False | native-exclusive |
| cartridge_progress_process | 9.133 | 9.135 | native;privacy;progress | False | native-exclusive |
| snes_progress_process | 2.396 | 2.459 | native;privacy;progress | False | native-exclusive |
| ares_headless | 9.483 | 13.610 | (none) | False | native-exclusive |
| scene_capture_fresh_nes | 4.235 | 14.159 | capture;gpu;native;privacy;project | True | gpu/native-exclusive |
| scene_capture_fresh_n64 | 4.554 | 8.460 | capture;gpu;native;privacy;project | True | gpu/native-exclusive |
| scene_capture_fresh_ps1 | 3.899 | 8.943 | capture;gpu;native;privacy;project | True | gpu/native-exclusive |
| scene_capture_fresh_owned | 16.080 | 33.474 | capture;gpu;native;privacy;project | True | gpu/native-exclusive |
| scene_capture_fresh_gb | 3.478 | 9.423 | capture;gpu;native;privacy;project | True | gpu/native-exclusive |
| vulkan_enhanced2d | 5.733 | 6.012 | enhanced2d;gpu | True | gpu/native-exclusive |
| vulkan_enhanced2d_native | 7.989 | 42.026 | enhanced2d;gpu;native | True | gpu/native-exclusive |
| vulkan_performance | 3.342 | 10.477 | gpu;performance | True | gpu/native-exclusive |
| vulkan_smoke | 1.792 | 1.889 | gpu | True | gpu/native-exclusive |
| vulkan_sprites | 0.827 | 0.962 | gpu | True | gpu/native-exclusive |
| vulkan_arena | 1.872 | 1.993 | gpu | True | gpu/native-exclusive |
| vulkan_profiles | 1.406 | 3.960 | gpu | True | gpu/native-exclusive |
| vulkan_graphics | 1.887 | 2.347 | gpu | True | gpu/native-exclusive |
| vulkan_environment | 6.070 | 6.681 | environment;gpu | True | gpu/native-exclusive |
| vulkan_art | 2.000 | 5.533 | art;gpu | True | gpu/native-exclusive |
| vulkan_sameboy | 1.862 | 6.099 | gpu | True | gpu/native-exclusive |
| application_progress_process | 12.694 | 21.410 | gpu;native;privacy;progress | True | gpu/native-exclusive |
| application_controller_process | 6.011 | 9.185 | gpu;input;native;privacy | True | gpu/native-exclusive |
| application_launch_process | 7.470 | 12.775 | gpu;launch;privacy;project | True | gpu/native-exclusive |
| vulkan_reconstruction_2d | 3.073 | 6.420 | gpu | True | gpu/native-exclusive |
| vulkan_reconstruction_reuse | 4.598 | 13.260 | gpu | True | gpu/native-exclusive |
| vulkan_reconstruction_n64 | 3.849 | 7.664 | gpu | True | gpu/native-exclusive |
| vulkan_reconstruction_ps1 | 3.047 | 6.984 | gpu | True | gpu/native-exclusive |
| vulkan_analysis | 3.833 | 10.537 | gpu | True | gpu/native-exclusive |
| vulkan_ares | 3.777 | 16.554 | gpu | True | gpu/native-exclusive |
| vulkan_master_system | 2.326 | 8.571 | gpu | True | gpu/native-exclusive |
| vulkan_genesis | 2.570 | 9.017 | gpu | True | gpu/native-exclusive |
| vulkan_snes | 2.862 | 9.496 | gpu | True | gpu/native-exclusive |
| vulkan_gba | 2.730 | 9.205 | gpu | True | gpu/native-exclusive |
| vulkan_performance_n64 | 3.794 | 5.236 | gpu;native;performance | True | gpu/native-exclusive |
| vulkan_n64 | 2.846 | 7.698 | gpu | True | gpu/native-exclusive |
| vulkan_environment_n64 | 8.601 | 15.945 | environment;gpu;native | True | gpu/native-exclusive |
| vulkan_character_n64 | 12.041 | 65.575 | character;gpu;native | True | gpu/native-exclusive |
| vulkan_performance_ps1 | 3.295 | 4.808 | gpu;native;performance | True | gpu/native-exclusive |
| vulkan_ps1 | 2.391 | 7.882 | gpu | True | gpu/native-exclusive |
| vulkan_character_ps1 | 10.441 | 64.700 | character;gpu;native | True | gpu/native-exclusive |

## Shared outputs and dependencies

- CTest itself rewrites Testing/Temporary/LastTest.log, failed-test state and cost data even for discovery. The wrapper obtains its repository-wide OS file lock and copies existing evidence before discovery/each stage; every new log/XML/result has a new run directory. All commands retain original registered working directories, environments, timeouts and assertions.
- Native process/application tests have fixed build-level `--report` JSON paths. Those are copied before/after stages; actual fixture processes keep their unique owned work/card/project paths. The Release and Debug wrapper invocations share one coordinator because some report/work paths do not include configuration.
- Reconstruction exports use a fixed `out/reconstruction-bake-tests` relative to registered cwd; the environment profile test uses a fixed temporary directory. They stay exclusive. The former is explicitly backed up as fixed evidence; neither is treated as parallel-safe. Fixed benchmark report/fixture directories are preserved too.
- Audio and cinematic CPU tests use distinct owned temporary prefixes and readonly original assets. Character, display, enhanced2d and scheduling/statistics unit tests use memory/readonly fixtures. These six alone have a reviewed parallel permission, bound to source identity; no GPU, SDL/device, native or benchmark-labelled test is allowed into that phase.
- Homebrew/native media and shaders are existing build inputs. No test declares dependence on a previous test result; generated media is prepared by the existing build graph, not an assumed earlier CTest order. Any future DEPENDS or fixture is closed transitively and tested with a single serial stage. No fixture setup/cleanup suppression flags are passed.

## Repeated work and deliberate independent qualification

Repeated full runs after every diagnostic edit are the main avoidable development cost. The wrapper records a successful complete-run key over configuration, definitions, executed artifacts, source identity and environment fingerprint; an identical successful full run requires a specific additional repeat reason. Failed reruns use the immutable prior wrapper result, never mutable CTest last-failure state.

Regional/backend alias tests validate distinct accepted identities; low-level versus adapter and port1/port2 tests validate different integration paths; fresh-process card/capture tests validate restart behavior; SDR/scRGB verify different surface paths. They are not deleted or collapsed. CPU mocks do not replace real native execution. GPU/native and benchmark timings are not assumed safe for overlap merely because files have distinct names.

Smoke tests repeatedly copy source profiles into unique mutable work areas (ConsoleSession, project acceptance and capture fixtures). The inputs can be immutable, but those independent copies exercise authoring, rejection, recovery or separate process behavior. Reusing mutable projects/emulator execution state would change the qualification. No such setup cache, hardlink substitution, test assertion or fixture-generation change is made. Existing shared FetchContent source overrides and pinned build archives remain reused, and the wrapper does not rebuild unchanged components automatically.

The inventory is scoped to configured tests: full project/platform/hardware coverage is not implied. Localization has existing UTF-8/font/fallback/wrapping/UI checks but no translation-catalog or complete localized-navigation gate. Accessibility has existing text/scaling/controller checks, not screen-reader/comprehensive acceptance. Selecting those subsystems exposes these limitations instead of inventing tests.

See [workflow and commands](RegressionTestingWorkflow.md). Private per-test commands, fixed-output examples and complete resource inventory are retained under test-results/regression-workflow-20261125-01/. No private media/environment values are published.

## Host device precondition observed during workflow qualification

The unchanged SDL fixture assumes only its owned virtual gamepads are visible.
Current runs observe one extra gamepad; the user confirms a physical controller
is connected. Some native input smoke tests also fail, but their exact causal
link is unconfirmed. Serial scheduling alone does not isolate physical/OS virtual
devices or user input. No device is disabled, filtered or modified by the wrapper,
and no count/input assertion is weakened to hide this condition.
