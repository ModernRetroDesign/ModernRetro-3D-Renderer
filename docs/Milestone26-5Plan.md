# Milestone 26.5 stabilization plan

November 24, 2026. Investigation completed; qualification remains **PARTIAL**.
See [actual results](Milestone26-5Verification.md) and the
[root-cause report](Milestone26-5Investigation.md). The M26 acceptance ledger
remains historical evidence, including every failed run. No M27 feature is started.

The 1,152-file M26 final source checkpoint is verified before changes. Pins,
state gates, original fixture/game bytes, private saves/cards/projects/packages,
licenses and the README attribution are preserved. Changes are A (presentation),
B (integration/read-only observation) or D (unconfirmed, isolated); C hardware
changes are prohibited. In particular, original homebrew fixtures are not edited
to manufacture a passing presentation result.

1. Reproduce the current full Release failures without concurrent builds;
   retain child return codes, artifacts, exact media/configuration and inputs.
   Investigate the project timeout with measured isolated/contended execution,
   not a larger timeout or a weakened workload.
2. Trace the same owned PS1 disc/card cases through native publication, published
   VRAM, adapter boundaries and renderer inputs/Vulkan output. Record actual
   callback/frame identities and times; reused images remain marked repeated.
   Public callback observations are preferred over new upstream instrumentation.
3. Match standalone v148 media, BIOS, native controllers, cards, initialization
   and run/input boundaries before drawing an upstream/integration conclusion.
   Retain unavailable-interface and threading differences explicitly. No states,
   seeds, serialization changes, GPU synchronization or hardware workaround.
4. Test a practical existing lawful local retail card-save workflow where one
   can actually reach a save point. Use a new private root, normal inputs and
   fresh processes; do not treat raw card export as restored game progress.
5. Correct only confirmed integration/test-assumption defects, with separately
   reviewed reads/writes and on/off controls where observation changes. Run
   complete Release and Debug plus affected graphics/disc/cards/N64 saves/input/
   project/package/Vulkan/scope checks. Targeted reruns do not certify stability.
6. Publish only sanitized scalar classifications and source/evidence references.
   Update capability/acceptance/status matrices using executed results and give
   an explicit Milestone 27 recommendation. Unsupported mandatory results stay
   visible; no broad multi-disc or production state claim is inferred.
