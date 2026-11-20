# Coordinate discovery

Coordinates are hypotheses about changing memory. Repeat movement both ways, stillness after releasing/settling input, wall contact, jumping/falling/landing and camera-only motion. The action and note annotate evidence; they do not prove the intended event occurred. **Run labeled controller trial** feeds ordinary emulator input for bounded frames and adds no host movement or physics.

The eight native experiments scan full exposed work RAM without a supplied memory map. NES/GB/SMS/Genesis/SNES/GBA use bytes; PS1 uses signed Q8 little-endian words and N64 signed Q8 big-endian words. Encoding selection is explicit, not automatic type inference. The oracle is consulted only after the blind search.

The NES Vulkan acceptance separately discovers X through horizontal trials and Y through jumping/returning to baseline. Later checks require playerX = OAM[0].x + scrollX + 4 and playerY = OAM[0].y + 8. Authored presentation transforms those pixels to x/16 and (200-y)/16 without changing the emulated positions.

X numerical alignment is automatically validated against 36 changing held-out frames. The validator requires at least three distinct frames, changing expectations, matching context/region/bank, a named independent reference and error within tolerance. It records maximum error and contradictions. That status establishes the stated numerical relationship, not causal identity. Constant expectations, duplicate frames and mismatches cannot earn it. Y and semantic identity remain user-reviewed.

The preview projects mapped world positions with the authored camera and native aspect, or explicitly accepts raw pixel mappings. Source anchor offsets compensate feet/center versus top-left. Arbitrary PS1 screen polygons do not establish world coordinates.

