# Milestone 24 — Completion audit

The [machine-readable matrix](../compatibility/art-direction-m24-acceptance.json)
maps all 30 primary objectives, 79 success criteria and 72 critical acceptance
steps to actual evidence. [Measured results](../compatibility/art-direction-m24.json)
record build/test configurations, fixture/media identities, source initialization,
frame counts, comparison scope, performance samples and resource limits.

The implemented supported texture, material, profile, analysis, batch and
workspace features are qualified by those tests. The declaration does not extend
to every optional format/effect or every commercial game's scene semantics.

| Critical test | Evidence and qualification |
|---|---|
| A: Enhanced 2D | Owned native NES interface, copied source pattern atlas, 4x derivative, preserved sizing/anchors, ordinary movement and unchanged frozen source observations; existing scrolling regressions retained |
| B: Oversized consistency | Existing oversized and directional UI actors, explicit authored exclusion, palette styles, independent visual/logical sizes and frame/pivot/timing checks |
| C: Material generation | Original authored masks, normal/ORM/height/emissive candidates, actual PBR rendering, private export/check-out/reload and byte-identical captured rendering |
| D: Live styles | Seven policies on copied observations in owned NES/N64/PS1 games, actual material changes, preserved geometry/sprite metadata and native Original availability |
| E: Batch | Multiple owned assets, manifests/hashes, exact cache reuse, dependent invalidation, safe failure/cancellation and unchanged inputs |
| F: Consistency | Intentional mismatches, evidence/severity, approved exception surviving reanalysis, actual correction/preview and exact rollback |
| G: N64/PS1 retail | Existing Ridge title-model profile on fresh native execution; explicit original checker replacement enhanced to 64x64 on verified geometry; production state gates remain closed |

Six owned rendering arrangements cover Enhanced 2D, 2.5D, 2D-to-owned-3D,
directional sprites in 3D, retro 3D and enhanced 3D. Existing HUD, audio, movie,
environment, native backend and state-rejection/restoration tests remain part of
the regression suite. Parametric movie grading has an independent decoded-frame
immutability/neutral/oracle check and a source-driven native movie test.

The retail campaign separately records unchanged Original fallback for seven
prefixes without verified enhancement mappings. It does not label those games
blocked or promote absent reconstruction to verified. Ridge qualification covers
the existing selected title model; it does not establish a complete retail world,
character, camera or gameplay reconstruction. Existing M16 source/profile evidence
and its historical SDK remain preserved; the new frozen-render experiment uses
the unchanged current pinned SDK without relaxing old replay identity checks.

## Explicit exclusions

Conditional options are marked `NOT_APPLICABLE` in the matrix: learned enhancement,
LUTs, geometry-derived AO, freehand painting, xBR/affine effects, compressed/float
image decoding and arbitrary atlas/font processing. Supported parameter/mask
authoring, authored/local-height AO, deterministic Scale2x and RGBA8 paths have
their own verified entries. Rejected format/mipmap combinations are documented
restrictions rather than silent conversions.

Production N64 and retail/disc PS1 native save/load remain unavailable under the
existing M23.7 gates. Existing limited owned-executable PS1 support is unchanged.
No new serialization experiment, core modification, forced initialization,
game patch, dependency upgrade, commercial-data publication or beta packaging
is part of this milestone. RAM equality is not used to qualify continuation or
hidden hardware correctness.

Findings do not establish universal artistic quality. Material candidates need
review; luminance is not recovered geometry, gray is not proof of metal, and a
color/style difference is not automatically an improvement. Measurements cover
the recorded local machine/workloads, not universal performance or leak freedom.

See the [implementation report](Milestone24ImplementationReport.md),
[scope/preservation record](../compatibility/art-direction-m24.json),
[licensing audit](ArtDirectionLicensing.md) and
[file inventory](Milestone24Files.md).
