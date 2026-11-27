# Milestone 27 — source and emulator-authority review

November 24, 2026. Implementation review; final executed gates are recorded in
the verification ledger. Existing M23.7/M26.5 limitations and evidence remain.

## Classification and public interfaces

**A — renderer/authoring.** Scene capture codec, static dependency closure,
offline loader/viewer, camera/material/texture/glTF/grade controls, comparisons,
coverage, project-private blobs and PNG output are renderer/application data.
They accept no emulator object or native-state interface. The bounded worker
receives an immutable packet and performs CPU/file work only. Vulkan snapshots
copy immutable existing host vertex/index uploads and owned texture pixels;
streaming textures copy the existing accepted pending buffer only on capture.
Original native panels are protected from shared replacement edits. Resource
activation/retirement occurs between renderer calls and uses the existing
Vulkan upload/release/readback methods. The existing parametric box/crystal
definitions are shared verbatim by renderer upload and capture materialization;
they are renderer assets, not newly extracted game-world geometry.

**B — existing application integration containers.** `ConsoleSession.cpp/.hpp`
and `Main.cpp` add owner-queued capture/screenshot dispatch and explicit private
qualification. They read the current decoded observation, original VideoFrame
boundary, frontend timeline/texture frame, active profile identities and existing
project metadata. Native publication timestamps are unavailable and explicitly
not replaced by capture wall time. A pending capture is serviced before the
ordinary frontend update; it never requests a native step to manufacture data.
The explicit diagnostic uses normal startup/input through public interfaces and
compares exposed CPU RAM/WRAM, complete published video/PCM and frame/boundary
counters before and after presentation actions. It writes private evidence only.
It never calls native save/load or writes observed console memory.

`ProjectWorkspace.cpp/.hpp` retain their existing reviewed B integration role;
the new attachment operation itself is A host authoring: exact target check,
immutable capture import, shared Session edit and reserved private file reference.
It does not activate a game, native state or emulator device. The fresh-process
diagnostic script is B test orchestration: normal original-fixture startup,
child-specific evidence, process exit, then a renderer-only executable with no
ROM, BIOS, state or native core DLL copied into its isolated folder. It contains
no commercial data and runs existing retail cases only when explicitly supplied.

No C (hardware behavior change) or D (uncertain hardware modification) is part
of this milestone. There is no upstream source instrumentation patch. Public
frontend/renderer interfaces were sufficient; no core hook, CPU/GPU/GTE/RDP/CD-ROM
algorithm, serializer, timing, seed, memory initialization or original game was
changed. No comparison threshold or memory mask was relaxed. Independently
reopened resource sets use their validated content identities, not in-process
pointer addresses; actual image restoration remains byte-for-byte.

## Preserved identities and gates

Pinned ares v148: `0aafd85789215e84e1e43415c07d4c88461b7899`.
Pinned SameBoy 1.0.5: `ea667ad79aa28409f034b1fd6da7304e1844750d`.
The existing M26.5 SDK and its overlays are used unchanged. No dependency upgrade,
new runtime library, emulator integration or upstream submission is introduced.
The shared PNG encoder is the existing sprite-baker encoder with common bounds.

N64 and retail/disc PS1 production states stay disabled. The narrow owned PS1
exception is not broadened. Native persistent cartridge/card files and existing
disc/controller interfaces are unchanged. A scene capture has no ability to
restore hardware, continue gameplay or certify retail disc presentation. PS1
disc visual continuation remains PARTIAL; repeated native video is not relabeled
fresh. Native/emulator uncertainties are not converted into renderer fixes.

## Preservation and privacy

The M26.5 final source archive and 1,164-file manifest were hash-checked before
implementation. Full M27 Release/Debug baselines were taken before registering
new production sources. Earlier generated reports were archived. Every failed
build/fixture/qualification remains in private evidence; overlapping jobs are
identified and repeated sequentially. Source checkpoints do not contain ROMs,
firmware, saves/cards, game captures or experimental native binaries.

Project `private/offline/` files remain protected by the existing Vault/history,
autosave and Save As references. Package projection removes them and refuses a
public component that depends on them. Runtime staging/release packaging rejects
capture paths/extensions and capture magic even under a renamed public path.
An explicit reviewed standalone export is a separate rights claim, never an
automatic remaster-package inclusion or proof of ownership. No data is uploaded;
licenses and the permanent README AI/human-supervision attribution are retained.
