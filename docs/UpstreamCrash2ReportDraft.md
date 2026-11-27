# Unsubmitted upstream clarification draft

Category: `UPSTREAM_EMULATOR_LIMITATION` — suspected repeatability limit, not a confirmed gameplay defect. This is a public-safe draft only; no issue or patch has been submitted.

Environment: ares v148, pinned commit `0aafd85789215e84e1e43415c07d4c88461b7899`, existing Windows x64 integration, NTSC-U Crash Bandicoot 2 and local BIOS. Exact local disc-set identity and bounded reproduction are in the [metadata record](../compatibility/upstream-limitations/crash2-replay.json); content and firmware are not supplied.

Two native cold loads under the same declared inputs differ in framebuffer observations. In the preserved scenario, 1,800 warmup frames precede input; comparison begins at 1,801, with a difference at 1,802. The checked native image pair differs only in 24 right-edge pixels. A direct native probe finds earlier raw startup memory/execution differences and a video difference at 1,546 with graphics capture both enabled and disabled. No ModernRetro3dRenderer scene, decoder or replacement is needed for this probe.

Questions for maintainers, if separately authorized to submit: does v148 promise identical observations across retail cold power-on with its native initialization, and is within-process unload/reload timing expected to reproduce exactly? The source inspection noted clock-seeded initial memory and a function-static CD clock remainder; neither is asserted here to prove a broken game. No local emulator modification is proposed or retained.

Important limits: the experiment used the integration's frame/video bridge and read-only CPU snapshots, not a reproduced run in the stock ares frontend. The official compatibility entry is Completable/Unverified (v134); linked issue 576 is closed and concerns graphical problems, so it does not confirm this observation. Stock-frontend verification would be needed before presenting this as a confirmed upstream defect. The November 20 [backend decision](PS1CoreReview.md) restores experimental ares PS1 integration and renderer work; core repairs remain prohibited and submission of this draft remains unauthorized.
