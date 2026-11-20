# Failure reproduction

Every export includes versioned manifest.json, report.json/report.md, actual backend/profile revisions and checkpoints. A failure recipe preserves the full cold-load input prefix and trims the suffix after earliest raw divergence, first failed semantic checkpoint or execution error. Repeat failures retain the repeat count. Neutral warmup remains neutral when divergence occurs before gameplay. A failed capture retains a native committed-frame count when the host can expose it.

Exact content hash and optional DLL digest are checked. The declared emulator commit is a build pin, not source-build attestation. Missing content/firmware/profile data blocks; unsupported save-state initialization is not substituted.

Exported recipes clear the original local ROM path. Rerun using --manifest PATH/manifest.json --rom LOCAL_CONTENT --profiles ROOT --output NEW_OUTPUT. Matching local profile definitions and asset dependencies are also required; the bundle does not copy arbitrary source assets. No game content is embedded.

Default bundles omit RAM, pixels and detailed object/camera observations. Request observations to retain the M11 recording and explicitly opt into selected RAM bytes when needed. Private captured-data export needs preview/confirmation.

Keep the failing evidence, save corrections through existing profile-copy authoring and rerun the same input history. A diagnostic cause remains a hypothesis until independently established.

Image export retains the owned latest checkpoint images and capture.json identifies their exact scenario/backend/video frames and dimensions. Earlier checkpoint metrics remain in the report. Rerun a trimmed recipe to inspect an earlier failing checkpoint; metadata-only history imports do not load prior pixels.

