# Milestone 23.7 investigation plan

Keep production v148, native SDK, all state gates and earlier evidence intact.
The 967-file starting source checkpoint is preserved before changes. No upstream
code, game bytes, serializer or hardware execution changes are permitted.

1. Reconcile existing earliest failures and the short standalone observations.
2. Build a disposable command-driven diagnostic frontend against verbatim
   upstream sources. Match media, firmware, empty save devices, peripherals,
   inputs and public run/save/load boundaries; identify every unmatched surface.
   Read CPU registers, device fields and public debugger memories at owner-thread
   boundaries without invoking MMIO, synchronization or serializer to observe.
3. Repeat genuine native restore continuations at existing safe run boundaries,
   compare RAM, CPU/device fields, original graphics and native PCM separately,
   and contrast the original integration's earlier snapshot boundary.
4. Build the same isolated frontend against official upstream revision
   `3246d77419ff926d144ff1b501181f62f1c4183f` (November 22). Do not change the
   project pin or load old-version states into the newer build. Compare the same
   scenarios, including initialization differences and unavailable semantics.
5. Retain strict comparisons and production restrictions. Report confirmed
   adapter issues separately from upstream limitations, graphics failures,
   meaningful gameplay changes, strict bytes and unresolved causes. Do not infer
   gameplay impact from RAM alone or success from a matching black image.

Only the four named retail contents and existing owned fixtures are in scope.
Private media, firmware, native states, CPU traces and captures remain local.
Diagnostic code is class B; no new core instrumentation is authorized or needed.
Record source/archive/binary identities and all diagnostic reads/writes. Run the
affected existing scope/native/state/Vulkan regressions and retain actual limits.
