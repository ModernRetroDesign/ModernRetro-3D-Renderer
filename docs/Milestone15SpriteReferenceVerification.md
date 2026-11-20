# Milestone 15: native-video references for sprite grouping

This investigation found and corrected an analysis defect in the existing NES pipeline: complete, fully transparent OAM parts were included in inferred object bounds. A small visible player could therefore acquire a candidate box twice its visible height. The correction omits only parts whose complete copied source image proves every index is zero. Raw OAM, source patterns, emulator execution, original framebuffer, input, collision and gameplay remain unchanged. Partial/unknown source images are retained with their existing qualifications.

## Independent reference protocol

The exact existing Super Mario Bros. (World) content remains SHA-256 `0b3d9e1f01ed1668205bab34d6c82b0e281456e137352e4f36a9b2cfa3b66dea`, mapper 0, pinned ares v148. The official compatibility cross-check and faulty-MMC5-header caveat remain in [prior NES verification](Milestone15SpriteVerification.md); no additional commercial title or variant was selected.

A 644-frame controller sequence was fixed before inspecting its new native frames or groups: 180 warmup; Start 2; neutral 180; right 40; right+primary 24; right 24; neutral 16; left 16; right+primary 18; right 30; neutral 18; right+primary 18; right 54; neutral 24. Six exact prefixes end at 402, 426, 482, 530, 566 and 644. Each prefix ran twice with strict repeated comparisons from frame 181, preserving executed startup observations. All six passed; together they executed 6,100 native frames. This is bounded walking/jumping/scrolling evidence, not a completed-game claim.

Native 256×240 BMPs were inspected before inferred groups. Agent-reviewed references locate the visible player through a fixed three-color native RGB mask in a local region anchored by its red pixels. No RAM, OAM, pattern indices or predicted groups were used to choose the reference extents. The final reference metadata was frozen with SHA-256 **`800b1f2341c508cbc0320020660cf84730ca2c6e9ca6809e24a0a53e6b9f03a1`** before group generation/inspection. Bounds use exclusive maxima and nominal two-pixel uncertainty; the question-block overlap at frame 644 was explicitly marked color-ambiguous before evaluation. These are limited agent annotations, not an external human-labeled dataset or exact isolated sprite masks.

`tools/measure_sprite_reference.py` requires that frozen metadata hash, checks every original image's SHA-256 and raw RGBA digest, and requires the candidate snapshot's video digest to match. It rejects changed content/system, pixels, duplicate/missing frames, invalid bounds and world/screen-space confusion. Six negative evidence mutations plus overlap/edge/ambiguity checks pass its self-test. The exporter retains at most 16 checkpoint snapshots, each using at most eight observed frames; source data remains private.

## Measured correction on the original reference set

The evaluator selects the candidate with greatest box overlap with each reference. This measures whether a suitable geometric candidate exists; it does not establish that the application identifies the player, preserves identity through arbitrary states or chooses the correct semantic mapping. Other scene entities are unannotated, so semantic precision/recall is unavailable. No compatibility status or accepted mapping is changed by this measurement.

| Native frame | Before best-box IoU | After best-box IoU | After center error, pixels |
| ---: | ---: | ---: | ---: |
| 402 | .439453 | .878906 | .707107 |
| 426 | .500000 | 1.000000 | 0 |
| 482 | .439453 | .878906 | .707107 |
| 530 | .439453 | .878906 | .707107 |
| 566 | .500000 | 1.000000 | 0 |
| 644 | .482042 | .660377 | 2.692582 |

Mean best-box IoU improves **.466734 → .882849**; coverage at the fixed .5 threshold improves **2/6 → 6/6**. The original candidates were 16×32 boxes containing eight hardware parts. After filtering proven-transparent parts, they are 16×16 candidates. Remaining transparent margins, annotation uncertainty and the recorded frame-644 overlap still affect the result. None of the best candidates in this bounded set carries the grouping algorithm's ambiguity flag, but semantic identity remains unverified.

The corrected three-run input diagnostic preserves **all 644 recorded input/frame, selected 2 KiB RAM and native-video observations** between native-control and capture trials. It checks 3,444 nonempty sprite samples with **zero corrected descriptor mismatches**, zero unavailable samples and zero transparent-filter errors. Another **2,600 complete transparent parts** are explicitly counted as omitted across the capture run. The source-index sampler supplies this transparency check independently of grouping; it does not replace the frozen RGB reference. Raw extracted hardware counts are not reduced. The new unit case preserves nonempty lower tiles and unknown/partial layouts, counts only complete transparent omissions and checks copied source bytes remain unchanged.

Private artifacts: `out/m15-smb-long-reference-manifest.json`, `out/m15-smb-native-reference-*.json`, `test-results/m15/native-reference-*/`, `test-results/m15/smb-video-reference.private.json`, before/after `smb-screen-reference*-measurement.private.json`, `smb-long-analysis/` and `smb-long-analysis-filtered-verified/`. No commercial pixels or extracted assets were added to public fixtures. The first mixed-layout build caused by editing a header during compilation is excluded from evidence; the subsequent consistent rebuild and focused checks passed, with logs retained separately.

## Held-out inputs and remaining validation

A different 644-frame input sequence and six native prefixes were frozen after the correction and before inspecting their images/groups. Agent-reviewed native-video references were finalized before held-out group inspection, SHA-256 **`9bf10aae62e2e9646c95d508abdf38f0ec145024ed97e40d7492e70a0fdaf3ab`**. Its checkpoints are 406, 452, 504, 558, 618 and 644. All six repeated native prefixes pass, executing 6,364 frames with 2,102 post-boot comparisons; the 644-frame native/capture diagnostic also matches its complete recorded authority timeline.

The diagnostic reconstructs only the removed inclusion of proven complete transparent parts on the identical copied source, in original source order. It does not change native execution or production recognition. On the original six-frame set, this analytical legacy model reproduces the preserved actual before-fix candidate keys, bounds, counts, ambiguity and IoU exactly. The same validated model supplies the held-out before values below; it is not represented as a separate old-binary run on held-out inputs.

| Held-out native frame | Legacy inclusion model IoU | Corrected IoU | Corrected center error, pixels |
| ---: | ---: | ---: | ---: |
| 406 | .500000 | 1.000000 | 0 |
| 452 | .322266 | .644531 | .707107 |
| 504 | .439453 | .878906 | .707107 |
| 558 | .355469 | .710938 | .500000 |
| 618 | .500000 | 1.000000 | 0 |
| 644 | .351563 | .703125 | .500000 |

Held-out mean best-box IoU improves **.411458 → .822917**, with fixed-threshold coverage **2/6 → 6/6**. The generic filter was not tuned on this input sequence. These remain geometric candidate measurements; the semantic-selection limitations above apply to both sets. Private evidence: `smb-heldout-video-reference.private.json`, `smb-heldout-analysis-final/`, `smb-heldout-{legacy-model,corrected}.private.json` and `smb-original-legacy-model.private.json` under `test-results/m15/`. The metric tool's optional `--legacy-transparent-inclusion` selects the explicitly labeled diagnostic model, and exclusive-create output protects existing evidence from accidental overwrite.

Final Release/Debug suites pass **40/40** each, app-free native **22/22**, mock-only **7/7**; see the [completion audit](Milestone15CompletionAudit.md). The actual held-out Debug Vulkan scenario passes **1,288/1,288 executed frames**, validation enabled, with source/extraction verified and downstream reconstruction stages not tested (`out/m15-final-heldout-vulkan.log`). A final rendered F10 check reports 11 complete descriptors, eight omitted transparent parts and camera unavailable at native source frame 2623 (`out/m15-final-ui-observation.json`); no mapping was accepted. The existing eight-family regressions and prior SMB3 held-out descriptor evidence retain their separate scopes.
