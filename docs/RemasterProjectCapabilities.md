# Remaster project capability boundaries

This matrix concerns M25 project/package qualification. It does not replace the
existing game/core matrices or infer playability from valid configuration.

| System | Project/package qualification | Native state policy |
|---|---|---|
| Owned NES UI fixture | `IMPLEMENTED_AND_VERIFIED`: complete original nine-component package, real editor history, private recovery, installed visual/media consumers, conflicting sprite/audio precedence and frozen native observations | Unchanged existing per-content policy; project recovery invokes no native state API |
| Other NES games | `IMPLEMENTED_UNVERIFIED` for the complete M25 workflow; existing compatibility evidence remains separate | Unchanged |
| Game Boy / Game Boy Color | Shared authoring/storage formats implemented; full M25 consumer workflow `IMPLEMENTED_UNVERIFIED`; existing SameBoy regressions are separate | Unchanged qualified interfaces and gates |
| Master System / Genesis / SNES / GBA | Shared authoring/storage formats implemented; full M25 consumer workflow `IMPLEMENTED_UNVERIFIED`; existing ares regressions are separate | Unchanged qualified interfaces and gates |
| N64 | M25 full consumer workflow `IMPLEMENTED_UNVERIFIED`; Original output and prior reconstruction qualifications remain available | Production save/load **disabled** under M23.7 |
| PlayStation | M25 full consumer workflow `IMPLEMENTED_UNVERIFIED`; pinned experimental ares and existing scoped qualifications remain available | Retail/disc production save/load **disabled**; the existing exact owned-EXE exception is unchanged |
| Other backend identities | `UNSUPPORTED_INTEGRATION` in preflight; no core is added or upgraded | No new capability |

The verified original NES content is
`d7c2c2813c3a4f6f3dc60bfee017e9687d3df8d0e567736c419d13571ad7c24b`,
using ares v148 `0aafd85789215e84e1e43415c07d4c88461b7899`.
SameBoy remains 1.0.5 `ea667ad79aa28409f034b1fd6da7304e1844750d`.

The complete workflow qualifies the exact tested target and assets. Live
activation requires an exact loaded identity and preserves its loaded decoder
contract. Different decoder/game/rule semantics are not merged. Multi-revision
metadata is not evidence of successful continuation across those revisions;
separate exact-target qualification is required. No additional commercial games
were added to M25 coverage.

Audio and cinematic resources in the M25 composition use explicit authored
previews and retain unverified UI-game semantic bindings. Resource validation,
mixing and installation do not qualify automatic retail music, dialogue or FMV
replacement. Original fallback is retained.

Private project-only reconstruction assets are tested through independent
reopening. Unsupported or missing references remain unavailable rather than
being promoted to verified reconstruction. Standalone workspace validation/save
operations and project capture remain explicit steps; unsaved draft text is
preserved privately and is not automatically exported as a valid runtime profile.

See [the project guide](RemasterProjects.md),
[implementation report](Milestone25ImplementationReport.md) and
[measured verification](Milestone25Verification.md).
