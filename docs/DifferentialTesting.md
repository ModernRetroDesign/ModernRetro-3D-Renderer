# Differential testing

Report comparison first checks exact content/system/backend version/commit/DLL hash, initial conditions, configuration, controller history, capture windows and viewport. Uncontrolled profile/render-mode changes block; reviewed visual experiments can explicitly allow profile changes.

Raw checkpoint digests are compared before later semantic blame. Earliest memory/video/graphics difference is divergence. In-run repeats compare per-frame observations and locate divergence more precisely than exported checkpoint-only summaries.

A previously passing scenario becoming failed, blocked or skipped is a regression. New checkpoint issue/source associations are identified. Performance checks require compatible hardware/settings and sufficient samples.

A–D additionally compares complete M11 authoritative recordings between visual experiments: RAM/native pixels, frame/input history and gameplay metadata must agree. The cross-game wrapper modifies presentation observations only, proving shared diagnostics detect a transform defect on real NES/SMS runs. It does not claim a modified shader/emulator test.

A different backend revision is a distinct experiment. Preserve both reports and their limitations rather than blaming rendering after native state already differs.

