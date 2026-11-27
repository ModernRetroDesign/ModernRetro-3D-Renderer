# Milestone 26 disc continuation: measured scope

The ordered game-set frontend binds the initial CUE to an exact member identity
and uses the existing pinned ares public hot-swappable tray port. Cards keep a
stable game-set namespace as discs change. No reset, serializer, device-memory
mutation, synchronization workaround, upstream change or dependency upgrade is used.

## Original fixture and data-path observations

`homebrew/ps1-disc/disc.c` boots through the ordinary NTSC-U BIOS/CUE path. Its
original CPU code saves three button-driven progress changes and reads distinct
LBA-200 content using normal CD-ROM commands. Both discs contain the same original
program and different markers. No commercial sectors or logos are copied. The
earlier original EXE card fixtures keep their exact hashes.

The builder follows sector layout in
[ECMA-168 C.2.1](https://www.ecma-international.org/wp-content/uploads/ECMA-168_2nd_edition_december_1994.pdf)
and directory/volume structure in
[ECMA-119](https://ecma-international.org/publications-and-standards/standards/ecma-119/).
`disc-sector-tests-01.log` verifies all 512 sectors' EDC, independent P/Q
syndromes, boot records and markers; injected data/parity damage is rejected.
Format checks remain separate from emulator compatibility.

| Item | SHA-256 |
|---|---|
| Disc one CUE/member closure | `d00e26293cd47f4426e253507e36569b57004671862a0021a832fecc30efd61e` |
| Disc two CUE/member closure | `8dd0ca584d396e2756ad00f30db0b1cc3fc47efe60f06bdb47125e6f9b9c9d0b` |
| Ordered group | `7e448da19f9038bdbf6d2e1991734080e0c6dd0672f6886a4c563a9cd0668ad2` |
| Existing private BIOS | `11052b6499e466bbf0a709b1f9cb6834a9418e66680387912451e971cf8a1fef` |

`disc-observation-01.private.json` records four distinct processes, capture
on/off, empty cards followed by normal fresh BIOS boot on disc two. Write cases
read disc one, change/read disc two, reinsert/read disc one and exit with the
tray open. There are three original CD reads, three original card saves, no
card/CD errors, an increasing original loop counter and zero state calls.
Both raw card hashes remain unchanged across tray operations and fresh boots.
Seven within-process checks freeze full published 2-MiB RAM, video, PCM and frame
across tray/validation operations. Device connection state intentionally changes;
whole-hardware equality is not claimed.

Out-of-set indices, cancellation, missing descriptors, a changed owned track and
unpaused tray requests are refused. Only disposable owned fixture media is
changed for failure injection, then restored before insertion.

## Visual qualification remains partial

Strict runs `disc-continuation-01` through `04`, plus the capture-off run, fail
the unchanged counter-pixel comparison. The initial write failure already
exists before any tray change. At the final observed boundary, counter 3 and
three successful CD reads are reported, but native 320x240 pixels do not show
the counter. Existing capture observes 33 GP0 words and zero new draws. Some
other VRAM/framebuffer content remains visible; a blanket black-screen claim
would be inaccurate.

The preserved standalone pinned diagnostic reproduces the pre-swap pixel
symptom without extraction hooks or state calls
(`disc-standalone-02.private.json`). It exposes no card attachment API, so its
cards are absent and original card operations report errors. This difference
prevents an identical peripheral comparison or proof of a specific hardware defect.

`disc-saved-card-01.private.json` adds one fresh process per capture mode: boot
disc one using the **genuine game-generated** saved card, read disc one, change/
read disc two and reinsert/read disc one. Capture-on read/continuation cases
display the counter in this run; capture-off counterparts do not. Card data,
normal progress loads and CD reads pass in all six processes. Visual continuation
is inconsistent, rather than repeatably qualified across those configurations.

Cause: **D / unconfirmed presentation failure reproduced outside integration**.
Neither an adapter defect nor a particular upstream defect is established. No
emulator repair or speculative initialization/transfer workaround is made.
The default strict qualification still fails on the pixel comparison. The
explicit `disc_native_observation` evaluates and retains that result as
`PARTIAL`; data-path success does not become visual success or complete
multi-disc compatibility. Commercial multi-disc and desktop-widget qualification
remain unverified.

N64 and retail/disc PS1 production states remain disabled. These experiments do
not establish state restoration; matching card files alone cannot establish
correct gameplay or presentation.

## Final broad-run stability finding

`final-release-02.xml` adds one failed `disc_native_observation` execution:
the capture-on fresh read child exits unsuccessfully after ordinary BIOS/CD
diagnostics. The older harness records no numeric exit code or native frame
for that failure; it does not establish an OS crash, a card corruption, a tray
failure, an adapter defect or a particular upstream defect. This is a further
unconfirmed native-process result, separate from the already measured pixel
failures. The passing write phase cannot qualify the failed read phase.

The same unmodified comparisons then pass in the isolated
`final-ps1-isolated-02.xml` run; its disc verdict remains `PARTIAL`, not visually
qualified. The harness now retains private media/cards, stdout/stderr and the
numeric child outcome before reporting failure, instead of deleting a temporary
test directory. No core, game program, comparison, timeout or native execution
boundary was changed to obtain that rerun. Overall disc qualification stays
partial; an isolated successful diagnostic does not erase the earlier failure.
