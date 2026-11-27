# Milestone 28 — baseline audit and executed evidence

November 24, 2026. Baseline qualification is complete. No M28 production source
change was made until the required baseline campaign finished. Implementation
now proceeds in separately verified increments; plans are not acceptance evidence.

## Repository and preservation

The repository is on `master` at
`bddace8792a9e1386b77d8fd4c9fc3acf229eb43`. All 1,191 files match the M27 source
checkpoint; the 150 tracked modifications and 643 untracked source/assets/docs
are existing work, not a clean committed M27 branch. The source checkpoint and
all earlier changes remain preserved.

Before baseline tests, a separate private archive preserved 5,254 prior evidence
and generated-report files. Its per-file hashes and incremental post-run archives
are recorded in `test-results/milestone28/baseline-preservation.private.json`.
No private artifacts are copied into public documentation or runtime allowlists.
Milestone 27.5 remains incomplete; its preservation/baseline records are retained,
and its interrupted native investigation is not resumed.

## Current baseline results

| Configuration | Build | Complete tests | Evidence |
|---|---|---|---|
| Release | Pass, 7.10 seconds | **128/140**, zero skips, 693.17 seconds | `baseline-release-build-01.log`, `baseline-release-tests-01.xml/.log` |
| Debug | Pass, 55.16 seconds | **127/140**, zero skips, 1,833.34 seconds | `baseline-debug-build-01.log`, `baseline-debug-tests-01.xml/.log` |

The twelve Release failures all report `create_hard_link: Access is denied`
during existing authoring/profile publication. They are the unchanged
`vulkan_savestate_gameboy`, `vulkan_savestate_ui`, `vulkan_savestate_audio`,
`vulkan_savestate_cinematic`, `vulkan_savestate_ps1`, `vulkan_audio`,
`vulkan_cinematic`, `vulkan_cinematic_n64`, `compatibility_vulkan_acceptance`,
`vulkan_art`, `vulkan_character_n64` and `vulkan_character_ps1` tests.

These are measured pre-change failures, not new M28 regressions or evidence of
an emulator hardware defect. The exact host cause is not established. Security
settings, permissions, those publication paths and test comparisons are not
changed to manufacture green results. Debug retains the same publication checks
and a `remaster_project_performance` timeout at approximately 180 seconds. The
timeout's cause is unconfirmed. These failures remain part of the baseline and
will not be erased by later passes. This does not authorize a native crash
investigation or additional intrusive diagnostic collection.

## Audited reuse and implementation boundaries

The existing Vulkan renderer creates one in-memory pipeline cache and supplies
it to graphics pipeline creation. Surface selection currently uses SDR formats
and `VK_COLOR_SPACE_SRGB_NONLINEAR_KHR`. Floating-point advanced render targets
are distinct from HDR monitor output. The actual observed test GPU is an NVIDIA
GeForce RTX 5080; no physical HDR qualification follows from that GPU name.

Shader compilation already embeds the scene/sprite/advanced/shadow/post/sky/video
SPIR-V sets. Persistent cache identity must bind those actual contents and the
renderer layout/build/device/driver, rather than relying on profile filenames.
Cache persistence, startup reporting and CRT extend this existing renderer.

M27 already owns immutable typed resources, camera/projection controls, viewport
readback, PNG encoding, comparisons and project history. Photo Mode extends the
standalone viewer; original source/captures remain separate from authored edits.
The application mixer outputs 48 kHz stereo presentation PCM before the existing
SDL output queue. A recording tap must observe that selected final output rather
than create another mixer, change native audio or promise selective source stems.

The pinned FFmpeg 8.0.3 recipe enables decoding only and no encoding/muxing.
The proposed recording variant retains that source version and shared LGPL-only,
no-network configuration while adding an explicitly audited FFV1/FLAC/Matroska
subset. Its availability, codec enumeration, licensing materials and genuine
container decode acceptance remain pending until actually built and tested.
The existing SDK is preserved. The
[FFmpeg license guidance](https://www.ffmpeg.org/legal.html) supports auditing
actual configured components, dynamic linking and matching corresponding source;
the new build cannot be qualified from a decoder flag or a planned codec name.

N64 and retail/disc PS1 native save/load and PS1 visual disc restrictions remain
unchanged. The old intermittent PS1 native access violation remains historical
and unconfirmed; a passing ordinary test does not mark it fixed. No upstream
emulator, original media, dependency revision or hardware timing change is part
of this renderer milestone.
