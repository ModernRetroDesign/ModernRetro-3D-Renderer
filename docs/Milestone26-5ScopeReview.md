# Milestone 26.5 scope review

## Increment 1 — optional host publication observation (B)

Pinned ares remains v148 / `0aafd85789215e84e1e43415c07d4c88461b7899`.
The M26 source checkpoint and native SDK are retained. No original game or
homebrew program is edited. No upstream source/overlay, algorithm, serializer,
GPU execution, emulated timing or dependency version is changed.

Existing `Platform::video` supplies the original native ARGB pointer, pitch and
viewport. The public backend view exposes only converted pixels and a boundary
label; it does not retain the source argument or publication identifiers/times.
That is insufficient to locate a conversion/publication-layer mismatch.

The optional observer copies bounded source rows before existing conversion,
and records host run/snapshot/callback/publication counters, accepted/rejected
callback metadata, raster coordinates/strides and steady host timestamps. Native
PS1 display/draw fields are read at the existing snapshot boundary: display
disable/start/ranges/depth/interlace/field/mode, drawing area/offset/mask flags,
display size/dotclock and horizontal/vertical counters. No MMIO read method,
GPU wait/flush, queue mutation, hardware synchronization or clock alteration is
used. These fields are observations, not a complete hardware snapshot.

Writes are limited to host-owned counters, vectors and explicitly requested
private diagnostic files. Queries reject a running core or wrong owner thread.
Default observation is off. Existing normal video conversion and execution
boundaries remain unchanged. Source and converted bytes are compared in the
same running core; repeated pixels are not inferred fresh from a byte hash.
On/off controls and the normal regressions must be executed before promotion.

The new trace helper reads existing published main RAM/VRAM and backend views,
retains exact per-call identifiers/times and stage images, and preserves every
original disc scenario input, boundary and strict pixel assertion. It does not
wait for a desirable image. At most 10,000 rows are retained per explicit run;
no tracing occurs without the explicit private diagnostic destination.

Files reviewed: `AresBridge.h/.cpp`, `NativeHost.hpp`, `NativePs1.cpp` and
`AresAdapter.hpp/.cpp`; the owned test helper/caller are diagnostic B changes.
The existing single-threaded **frontend video publication** header setting is
preserved; it is distinct from the unchanged GPU rendering implementation.

## Increment 2 — independent frontend and application readback (B)

`tools/ps1_presentation_probe` compiles the pinned PS1 sources without the
project's snapshot/graphics hooks. It reuses only the existing frontend video
header setting to match synchronous callback publication. The PS1 GPU's own
threaded execution is unchanged. This is a diagnostic command frontend, not an
official ares desktop binary. Its inputs, BIOS, two card payloads, digital pad
mask and ordinary run/tray sequence are bound by private configuration and the
retained adapter trace. Native startup entropy and worker scheduling are not
forced; adapter-only filesystem validation has no standalone counterpart.
Direct field observations do not establish a complete CPU/device snapshot.

The frontend copies actual callbacks, reads the existing CPU RAM and published
blitter surface, and records display/draw fields. It invokes normal native
node power/run/save and tray/controller/card interfaces. Its only media writes
are private exported cards at the normal idle boundary. It has no serializer,
MMIO observation, source patch, pending-GPU flush, thread wait or timing change.
Normal CUE paths are normalized for the upstream frontend parser; failed setup
attempts remain retained and are not classified as emulator failures.

`PresentationAcceptance.cpp` runs only the explicit `disc-presentation`
diagnostic mode of the existing application progress harness. It borrows the
production session's original texture/scene, renders without an overlay and
compares every native viewport pixel against real Vulkan readback at its
nearest-sampled source coordinate, including alpha. It never replaces the
texture with a diagnostic upload. Tray-open captures reuse the unchanged
publication identifiers and are not called fresh native frames. The fixture's
strict counter verdict is recorded separately from faithful presentation.
Original inputs, cards, CPU execution and source images are never corrected.

`Ps1RetailCards.cpp` accepts only explicit private media/identity/input recipes,
uses the existing production adapter and private save store, writes native
checkpoint images and retains raw card copies. It never calls a state API.
Its successful exit means normal execution/checkpointing completed, not that a
game has accepted progress. Game Save/Load responses and any actual restored
records need separate image inspection. No commercial recipe/data enters CTest.

The strict native integration comparison remains unchanged in scope/oracle.
It can explicitly enable the optional host observer in the second process and
retain whole published RAM at calls 1/80 for diagnosis. A cold-process byte
difference stays a failure; no seed, memory mask or comparison exemption is
introduced. Host records and normal private files are the only added writes.
