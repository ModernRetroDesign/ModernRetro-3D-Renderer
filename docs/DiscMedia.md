# Ordered disc games

A CUE describes one disc and its required tracks. An ordered game set explicitly
associates two to sixteen exact discs of one game/revision. A matching filename
or title is insufficient. No automatic association or media conversion is used.

In **Compatibility → Game library**, select the CUE entries individually in
disc order. Open **Ordered multi-disc game**, confirm the exact revisions,
create a draft and review its order, starting disc, labels and declared region.
**Save new private game-set revision** saves local paths privately and refuses
an existing destination. **Load private game set** opens an existing record.
**Check and launch ordered game set** opens the normal launch review.

The ordered identity binds console/backend, exact member content hashes and
their order. Display labels, local paths and current selection do not change
the group identity. Content is rehashed before insertion. Cards remain in the
group namespace across disc changes. Existing per-disc card files remain
separate; migration is an explicit private export/import in Game Saves.

Open **Disc games and native tray** from the console panel. Pause at an original
game-supported change point after saving has finished, select an exact member
and confirm the tray action. Open the native tray, validate/insert the intended
member, then resume original execution. Cancel retains the actual tray state;
it does not automatically close an open tray. No restart, native state load,
emulator timing change or hidden game-memory write is used.

On insertion, source-disc-bound replacement/analysis/reconstruction is suspended.
Authoring drafts remain retained and original output stays available. Reopen
the appropriate source/project context explicitly before reusing source-bound
presentation work. A game set does not certify a decoder or remaster for every disc.

The current pinned integration accepts the existing PS1 NTSC-U CUE/BIOS path.
Other formats/regions and game-specific swap points require separate integration
and verification. Native disc data reads, unchanged card continuity and no-reset
continuation are measured in the owned fixture. Its native visuals are
inconsistent even before a swap; complete visual continuation and retail
multi-disc gameplay therefore remain **PARTIAL/unverified**. See
[the investigation](Milestone26DiscInvestigation.md). No emulator workaround is applied.

The [M26.5 comparison](Milestone26-5Investigation.md) independently reproduces
the native pre-swap symptom without project graphics hooks. At the measured
application stages, actual source callbacks, adapter pixels and the whole
Vulkan original-image viewport agree exactly. Native eject/insert, member
identity and sector access are qualified independently from usable visuals;
faithfully displaying an incorrect native image does not certify gameplay
continuation. The exact GPU mechanism remains unconfirmed and is not repaired
in this project.

The existing console entry point also accepts
`--game-set PRIVATE_JSON --firmware-root PRIVATE_DIR` with optional
`--save-root PRIVATE_DIR`. The private record's current member is used when no
separate ROM is supplied. PS1 production save-state restrictions remain in force.
