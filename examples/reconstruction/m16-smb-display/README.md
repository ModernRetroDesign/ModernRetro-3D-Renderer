# Experimental SMB display-coordinate reference

This standalone profile library targets only SMB (World), SHA-256 `0b3d9e1f01ed1668205bab34d6c82b0e281456e137352e4f36a9b2cfa3b66dea`, using the existing pinned ares v148 backend. It contains authored rules and no commercial content, captures or assets. Select it explicitly with `--profiles examples/reconstruction/m16-smb-display/profiles`. The default library and existing verified game profiles are unchanged.

The selected player point is a screen-space foot anchor represented in an authored plane: 16 pixels per unit, image origin at the top left, plane origin at the bottom left. X is `(RAM[941]+8)/16`; Y is `(208-RAM[952])/16`. Both coordinates and the selected activity byte at 1904 use the previous copied memory observation (`frameDelay: 1`). The fixed orthographic camera, Z=0, actor bounds, health/action defaults and instance alias 1 are authored conventions. They are **not recovered native camera, depth, collision, health or hardware-sprite ownership**. No animation/state mapping or environment reconstruction is certified. System capabilities deliberately remain inferred/unsupported.

Six independently frozen native RGB annotations were used to select/calibrate these fields and their observation age. Maximum point error improved from 3.606 pixels to 1 pixel; a separate, previously frozen six-checkpoint input sequence then measured a maximum of 1.414 pixels. The nominal two-pixel annotation uncertainty was fixed before the profile correction. Both corrected scenarios execute 644 frames twice; all checkpoint native-video digests match the frozen references. These are bounded coordinate tests, not whole-game semantic precision or identity accuracy. See the [campaign](../../../docs/Milestone16Campaign.md).

The visual profile contains no replacement assets and requests the existing original-source rule. **Extraction mode and the native framebuffer view are the validated presentation routes.** This partial decoder does not provide the untouched commercial scene, and the visual profile cannot manufacture missing source meshes/tiles for an enhanced view. Do not activate destructive suppression using alias 1 as if it proved native ownership. The profile's `complete` flag means the selected declared coordinate program has its required fields; it does not mean the whole game is decoded.

Mapping age is optional and defaults to zero. Values 0–8 select exact copied observations; missing history, gaps, reset and invalid mappings retain native fallback. Current display frame IDs remain current, while decoder diagnostics report the memory age. No emulator stepping, memory, timing, input or game file is changed. Roll back by selecting the default profile library, removing the explicit experimental selection or restoring the prior profile copy.

Validate without a ROM:

```powershell
mrr_profile_check --validate-profile examples/reconstruction/m16-smb-display/profiles/visuals/m16-smb-display-reference-source.json --profiles examples/reconstruction/m16-smb-display/profiles
```

Local acceptance uses M13 extraction manifests with explicit `references[].decodedObjects`, frozen native-video digests and a position tolerance of 2/16 units. Those annotations and source paths stay in ignored local evidence. Reference IDs name authored comparison aliases; a matching decoded point alone does not prove native identity. Original project rules are MIT-licensed.
