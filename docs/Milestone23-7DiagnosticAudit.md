# Milestone 23.7 diagnostic scope audit

The new `tools/ares_state_probe` target and
`tools/investigate_state_boundaries.py` are disposable class B diagnostic
frontends. They are not a production emulator integration or a replacement for
the official desktop. They do not edit upstream sources. Production core pins,
native SDK, capabilities, profiles and original programs remain unchanged.

## Why these interfaces

The existing C bridge exports memory/output snapshots, not CPU registers, device
clocks or disc fields. Public upstream debugger memory/trace interfaces and
read-only access to the core's existing public C++ structures permit observation
without adding hooks. The upstream Vulkan implementation is opaque; its private
queue, fences and ParaLLEl internal state cannot be safely inspected through these
interfaces. Unavailable pending-state information stays unavailable.

The pure target compiles original core translation units and their original
headers, including upstream threaded video. It uses upstream's generated metadata
template and official paraLLEl source inventory. It supplies media through normal
VFS paks, reusing the unchanged pinned MIA cartridge analyzer. The integration
diagnostic target compiles the existing adapter and its unchanged observation
overlays plus the observer. Its video threading differs from the pure target;
that difference is explicitly retained in comparisons. Neither build replaces
the production DLL or changes `cmake/AresNative`.

## Reads

- Owner-boundary CPU GPRs, PC, HI/LO, pipeline and clocks; available accrued-cycle
  fields. This is partial CPU state, not complete CPU equivalence.
- N64 VI fields, RDP command registers, RSP clock and public Vulkan instance/
  availability information. No MMIO read, command dequeue, fence/timeline signal,
  GPU wait or command replay is invoked by the observer.
- PS1 disc LBA/sector data digest and exposed command/IRQ fields, GPU scanout
  fields, CPU/GPU/SPU clocks, scheduler serialization flag and scratchpad digest.
- Logical N64 RDRAM and PS1 RAM; existing bridge snapshots; actual video callbacks
  and resampled native audio callbacks. Full raw memory stays private. N64 GPU
  writes may be asynchronous; observation does not manufacture atomic quiescence.
- Existing owned-fixture committed telemetry at its documented hash/boundary.
  Retail memory addresses are not promoted to gameplay meanings.

## Writes and lifecycle

Observer exports write only frontend-owned buffers, hashes and reports. They do
not invoke serialization to take observations. Load/save tests separately call
the existing public synchronized serializer/unserializer, without payload edits.
The optional desktop-undo comparison invokes the original public save call before
load, matching native desktop bookkeeping; it does not introduce a hardware fix.

The diagnostic loader writes ordinary VFS media/attributes and public startup
options, attaches the same supported controller and supplies normal input values.
Empty battery media uses the same original 0xff device initialization as the
adapter; no emulated RAM, RNG seed or retail startup code is injected. Owned
fixtures retain their existing original boot stubs verbatim. No user media,
BIOS, save or source file is overwritten by this loader.

Audio reads drain public frontend stream output and mix at the same 48 kHz as the
adapter. Buffer clearing is frontend-owned; upstream filters/resamplers and raw
hardware audio equivalence are not asserted restored. Video uses actual output;
the owned N64 frontend crop is presentation-only and matches the existing adapter.

The optional PS1 instruction trace uses upstream debugger settings and
`Platform::log`, without stepping, redirecting execution or changing instructions.
It changes debugger enable/history/mask settings, not emulated hardware state.
Trace-enabled and trace-disabled continuations are compared separately. Raw
instructions and register values remain private; only scope, indices and counts
are eligible for public evidence. N64 instruction-tracer toggling resets its host
JIT cache, so this investigation does not use that interface for N64 tracing.

## Preservation and validation

All genuine state payloads, full memory, raw CPU/device observations and images
are stored privately outside public fixtures; earlier states are not converted
or migrated. Different-version payloads are not exchanged. A shared v148 payload
is used only in explicitly identified disposable comparisons with matching
media/firmware/peripherals. This does not relax production build binding.

Probe setup failures and unmatched configurations are excluded from acceptance.
In particular, the initial pure owned N64 probe selected the recompiler while
the original integration uses its upstream interpreter default; those rows need
a matched rerun and cannot establish a cross-frontend cause. The earlier source
and binaries are retained with their measured records.

Some preliminary shared runs performed an extra immediate preload before the
measured cycles. The corrected v2 cross-frontend runs use that first shared load
as the first measured cycle and are primary. The comparison controls serialized
state and input; it does not claim identical unexposed state across processes.
Both newer owned-fixture baselines fail their telemetry contract and cannot
qualify an upgrade. Ridge trace controls remain inconclusive; the report does
not infer harmlessness from read-only intent or suppress the failed controls.

## Reproduction entry points

Configure `tools/ares_state_probe` in a disposable build directory with the exact
`ARES_SOURCE`, `MRR_SOURCE`, existing `JSON_INCLUDE` and pinned SDK's
`PINNED_MEDIA_INCLUDE` paths. Use the installed clang-cl Windows toolchain and
set `PROBE_REVISION` to the actual source identity. `PROBE_INTEGRATED=ON` builds
the unchanged integration plus observer; provide a separate
`MRR_NATIVE_OUTPUT_DIRECTORY` to preserve old SDK files. The pure target uses no
upstream overlay. Do not point either target at the production output directory.

`tools/investigate_state_boundaries.py --help` lists the private case/DLL/work/report
arguments. Keep work outside source checkouts and reports private: reports contain
source register observations and optional instruction text. Reuse the preserved
case identities/input recipes, choose offsets 0/1/60, and compare the three
32-call continuations. `--source-report` selects a genuine same-revision reference
for explicitly controlled cross-frontend loading. `--desktop-undo` exercises the
public desktop-style pre-load serialization. `--trace` is a separate PS1-only
debugger experiment and needs the matching trace-off controls; it is not a
production feature. Raw states of different revisions must never be exchanged.

Scope/hash gates, existing affected native/presentation tests and available Vulkan
validation are recorded with actual results in the root-cause report. No review
inventory or passing hash is presented as proof of hardware equivalence.
