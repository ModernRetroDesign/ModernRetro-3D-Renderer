# Camera discovery

Record camera-only observations with player controls neutral, then release/settle. Separate scroll registers, world camera eye/target and projected object positions. A following camera can correlate strongly with player X, so movement correlation alone is insufficient.

The Camera form maps eyeX/Y/Z, targetX/Y/Z, upX/Y/Z, vertical fov in radians, orthoHeight, near and far. Fields accept reviewed typed locations, bounded pointers or presentation constants. Projection is explicit. Invalid values fail decoding safely. Combined arbitrary matrices are not silently decomposed. An existing verified current 3D camera can be selected.

Full-RAM camera-only experiments precede oracle comparison. PS1 leaves 905 candidates, with independent camera-X ranked 578/905. N64 leaves 41,312 candidates; the bounded first 4,096 offsets are ranked, with camera-X at 1,051 within that subset. These are ambiguous results, not automatic camera recovery.

After discovery, reviewed homebrew words 16-21 at offset 0x1000 are evaluated declaratively and compared to independent native graphics. Eye-position error is 0 world units for N64 and approximately 0.043985 for PS1 (GTE quantization). N64 evidence uses its verified submitted protocol; PS1 world/camera association remains metadata-assisted and exact-homebrew-specific.

Signal Yard maps reviewed scroll to camera eye/target X as scroll/16 + 8 with orthographic height 15. Export preserves native resolution. No arbitrary commercial-game camera compatibility is claimed.

