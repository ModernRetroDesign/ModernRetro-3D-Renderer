# Milestone 15: complete sprite descriptors

Measured November 19, 2026, after the [scope recovery](Milestone15ScopeAudit.md). This records one preserved renderer/analysis correction; the [completion audit](Milestone15CompletionAudit.md) covers subsequent work and final evidence.

## Change and evidence scope

The saved M15 implementation at checkpoint `aca2a23` replaces an analysis descriptor built from one unflipped 8×8 tile with the complete qualified sprite source image. NES 8×16 sprites include their lower tile and whole-image flips. Unsupported or affine layouts retain explicit first-tile/unavailable coverage rather than fabricated complete pixels. No emulator, gameplay, camera, commercial profile or replacement was changed for this correction.

`spritePatternImage` operates on immutable `GraphicsFrameState` data, with bounded dimensions, validated banks/tile ranges and 64-bit tile arithmetic. Recognition records `SpriteSignatureCoverage`; group evidence qualifies partial/address-only descriptors. Existing tests independently construct lower-tile and flip cases, reject malformed layouts, and compare all NES height/bank/flip combinations with the pre-existing source sampler.

The before measurement evaluates the removed first-tile expression on the **same actual observations** as the corrected expression. It does not install an emulation fault or compare unrelated recordings. The reference is the pre-existing NES OAM source-index sampler, not a screenshot, palette-RGB comparison, semantic annotation or proof of hardware accuracy. Equality is descriptor equality, not confirmed player/enemy identification.

## Actual commercial observations

The implementation was frozen before the held-out input sequence was fixed and run. No mapping/profile was fitted to it.

| Exact-content scenario | Compared input/frame observations | Sprite samples | Tall / flipped samples | Legacy descriptor mismatches → corrected | Legacy aliased pairs → corrected |
| --- | ---: | ---: | ---: | ---: | ---: |
| Super Mario Bros. 3 (USA) (Rev 1), original M14 inputs | 864 | 7,521 | 7,521 / 4,536 | 7,521 → **0** | 1,855 → **0** |
| Same revision, held-out inputs | 894 | 8,091 | 8,091 / 5,076 | 8,091 → **0** | 2,125 → **0** |
| Super Mario Bros. (World), existing cross-game scenario | 444 | 3,464 | 0 / 561 | 433 → **0** | 305 → **0** |

All three runs had **zero unavailable descriptors**, zero corrected NES bank-model pixel mismatches, equal recorded native-control versus capture observations, equal neutral-control prefixes and observed directional response (48, 73 and 81 differing response frames respectively). Native-control runs now actually disable 2D graphics readers. The authority comparison covers recorded input/frame timelines, selected full 2 KiB CPU-RAM snapshots and native framebuffer digests; it is not complete hidden-state or save-state equivalence. Audio is covered separately by original-fixture observation tests, not this commercial diagnostic.

Aliased pairs count per-frame pairs whose reference descriptors differ but whose analysis descriptors match; recurring pairs across frames are counted again. They are not counts of distinct semantic objects. The 8×16 reference covers 962,688 and 1,035,648 source-index pixels; the legacy expression represented half as many. These measurements do not establish world coordinates, camera, animation labels or accepted commercial replacements.

SMB3 exact SHA-256: `1ddc4b429490e298c05fa70389034107c0cb50f671c7c1baaa3f228224afc2e9`. SMB exact SHA-256: `0b3d9e1f01ed1668205bab34d6c82b0e281456e137352e4f36a9b2cfa3b66dea`. The [official ares NES listing](https://ares-emu.net/compatibility/nintendo-nes-famicom?search=Super%20Mario%20Bros.) was checked November 19: the selected title/revision labels are Completable on tested v127. The World listing includes a faulty MMC5-header caveat; our supported local layout is mapper 0. The official listing does not certify these exact hashes, our v148 integration, semantic reconstruction or every variant. Local source: `out/m15-ares-nes.html`.

## Reproduction and provenance

Use the existing app-free `mrr_compatibility_runner --manifest MANIFEST --rom LOCAL_CONTENT --analyze-input --confirm-local-data --output LOCAL_DIRECTORY`. Content paths, captured values and checkpoint signatures remain private. No commercial content was copied into public examples or uploaded.

| Scenario | Manifest | Local evidence |
| --- | --- | --- |
| Original SMB3 | `out/m14-smb3-input-manifest.json` | `test-results/m15/sprite-baseline/`, `out/m15-sprite-baseline.log` |
| Held-out SMB3 | `out/m15-smb3-heldout-manifest.json` | `test-results/m15/sprite-heldout/`, `out/m15-sprite-heldout.log` |
| Existing SMB | `out/m14-smb-input-manifest.json` | `test-results/m15/sprite-crossgame/`, `out/m15-sprite-crossgame.log` |

The held-out run uses 600 neutral warmup frames; Start 2; neutral 180; right 24; right+primary 8; neutral 20; left 24; neutral 12; primary 6; right 18. Checkpoints are 806, 814, 834, 858, 870, 876 and 894. Its 894-frame input sequence was fixed before examining results. Reports include bounded per-checkpoint signature metadata (at most 512 samples), complete summaries and the native binary identity.

All runs use the freshly audited ares DLL SHA-256 `c09495c5da7dcc9edad31f845c72a9c083c809b3a34ede4d47de50ae26ecb63e`, pinned v148 / `0aafd85789215e84e1e43415c07d4c88461b7899`, Release application code from the recovery working tree above checkpoint `aca2a23`. Saved M14 binary/report identities were preserved, not relabeled as new results. Regression/build results and remaining work are in the [scope audit](Milestone15ScopeAudit.md).

The rebuilt **Debug Vulkan** application separately completed the existing SMB3 scenario, **864/864 frames**, on RTX 5080 with validation enabled and no reported validation errors (`out/m15-sprite-vulkan.log`, `test-results/m15/sprite-vulkan/`). That manifest verifies original output and extraction; object, camera, replacement and reconstructed-rendering stages remain not tested. It does not promote the source-frame fallback to verified commercial reconstruction.

Subsequent continuation completed [F10 coverage/timings](Milestone15AnalysisDiagnostics.md), [Game Boy interpretation](Milestone15GameBoyInterpretation.md) and [native-video geometry references](Milestone15SpriteReferenceVerification.md). Final diagnostics preserve equal 864/894/444-frame authority timelines with zero corrected mismatches/unavailable/filter errors. Their nonempty samples are 7,136 / 7,616 / 1,924, with another 385 / 475 / 1,540 complete transparent parts explicitly omitted; these totals reconcile to the historical raw sample counts above. Current descriptor medians are .039006 / .041288 / .009088 ms per frame, measured as a baseline rather than a speedup claim. Evidence: `test-results/m15/final-{smb3-original,smb3-heldout,smb-crossgame}/`. Existing native/Vulkan fixture regressions do not establish arbitrary commercial reconstruction; general semantic/camera/animation mappings remain unverified and unaccepted.
