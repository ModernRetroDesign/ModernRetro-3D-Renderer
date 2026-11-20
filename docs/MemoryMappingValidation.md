# Memory mapping validation

Selections reuse M11 immutable snapshots with region identity, offset, extent and optional bank. Capture checks bounds, overlap, byte budgets, selected bank and frame/mapping stability. Native pointers and writable emulator buffers do not escape.

Health rules reuse typed width/byte-order/signedness/scaling interpretation and bounded pointer chains. They check ranges, enumerations, structure signatures and per-frame deltas. Invalid pointers/banks/ranges or missing bytes are invalid/unavailable. An unusual value is suspicious unless the authored threshold is explicitly strict. Address/sign/scale causes remain hypotheses.

Some native adapters withhold RAM during boot. The runner retains that executed input frame and available graphics/video without zero substitution. A required checkpoint with unavailable RAM blocks; an invalid manifest selection still fails.

Default exports redact detailed mapped values. Selected RAM bytes require an explicitly confirmed captured-data export for private content. Process working-set/private-commit and payload accounting are aggregate measurements, not isolated diagnostic overhead.

Use the existing F9 discovery/recording workflow to review mappings and F11 scenarios to validate them repeatedly.

