# M23 integration findings and scope

These findings concern application integration and presentation. The pinned cores,
native hardware execution and game data remain unchanged. Failed runs and their
logs remain in ignored local evidence directories.

## Stale Debug objects

The inherited build directory contained renderer objects older than the changed
material layout, without recorded header dependencies. They produced an invalid
material diagnostic and access violations. An isolated clean build using the same
archives, toolchain and SDKs passed the affected Debug suite with Vulkan validation
enabled. This was not an emulator compatibility repair. Final qualification uses
`out/build/m23-verified`; the old failed build evidence is retained.

## PS1 host stack budget

Both retail PS1 GUI qualifications initially exited with Windows exception
`0xc00000fd` (stack overflow). The headless/core evidence and owned PS1 demo were
separate configurations and did not establish adequate stack room for this GUI
path. Moving the application-owned `ConsoleSession` to heap storage resolved the
retail launch failures. The session, audio and authoring buffers retain the same
lifetime and interfaces. No core instruction, initialization data, RNG seed,
controller input, save data or dependency revision was changed. This is a B
integration/storage change, not a PlayStation hardware fix.

Final Fantasy VII then completed its frozen-output qualification. Ridge Racer
reached a separate screen-effect check, demonstrating why launch success is not
the same as environment qualification. The final per-case outcomes belong in the
implementation report and private scalar reports.

## Soft alpha and native underlay controls

The new screen precipitation used opacity below the existing simple-sprite alpha
cutoff. Submitted draws therefore did not prove visible rain. The new environment
sprites explicitly request a zero cutoff for soft alpha; the general sprite
pipeline and older profiles retain their behavior. Translucent new foliage uses
the same explicit policy.

The native image under an authored enhanced-2D treatment now retains Original's
scaling policy. A no-effect underlay control prevents resizing/color differences
from being counted as a weather effect. Controlled public GPU tests and the
retail qualifier exercise low-alpha rain separately from that control.

Retail Original/world-fallback/restoration captures require exact RGBA equality.
The neutral enhanced-2D HDR underlay permits only an RGB-channel absolute-difference
sum of at most 12 per pixel for intermediate rounding. Rain retains the separate
strict changed-pixel threshold. Native exposed RAM, published RGBA/PCM and source
frame checks remain exact; no source comparison was relaxed or normalized.

## Context and event authority

A verified 3D packet must have its camera and current source-frame association.
A selected partial model does not establish a game-world context. A separately
declared world without verified native geometry remains authored, including its
position/event confidence. Source-event decals require verified event provenance;
initialization/recovery primes deduplication rather than replaying a retained
event packet. A storm entry likewise establishes its current schedule without
inventing a historical flash/thunder event.

The unchanged owned N64 game supplies verified positions, camera and world data.
Its pool, climate, foliage and underwater preview remain authored presentation.
This does not establish native swimming, original native water boundaries or
arbitrary retail environment semantics. Current underwater context follows the
bound decoded camera or an explicit authored state; independently authored camera
tracks require their own environment mapping/qualification.

## App-free decoder runtime staging

The single-configuration Ninja app-free build initially copied the audited
decoder DLLs below `Release` while placing executables at the build root. Windows
therefore found a different system FFmpeg through its search path. The existing
version/license assertions rejected it. Selecting the pinned SDK bin directory
explicitly passed 27/27, establishing the runtime-search distinction. The shared
runtime-copy rule now uses the build root for single-configuration generators and
the existing configuration directory for multi-configuration generators. No SDK,
dependency version or license is changed. Final ordinary-search-path results are
recorded in the implementation report; the failed and diagnostic runs are retained.
The allowlisted release already stages and verifies the correct DLLs beside its
executables with matching source and notices.

## Availability and compatibility claims

Environment profile clear/revert requests from the authoring panel are queued.
GPU asset publication/destruction occurs during the application's update, outside
the renderer callback. The native acceptance explicitly queues a clear while
rendering, checks that resources remain alive until the callback ends, then polls
and verifies release. This prevents invalidating submitted handles during drawing.

Retail cases retain every ordinary native input frame. Read-unavailable startup
frames are recorded with their errors and compared for unchanged availability;
they are never called successful RAM comparisons. No ROMs, BIOS, saves, memory
dumps or commercial captures are exported by the qualifier.

Native save/load-state and rewind APIs remain unavailable. Epoch/backward-frame
tests qualify presentation recovery only. Existing experimental PS1 replay/startup
evidence remains intact; a frozen-frame presentation check neither proves
cross-run determinism nor repairs an upstream emulator defect. Loader/observation
restrictions remain integration limitations, separate from upstream emulation
limitations and unavailable renderer semantics.
