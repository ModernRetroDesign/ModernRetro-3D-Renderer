# Visual consistency analysis

The Art Direction panel analyzes decoded assets in the active profile registry.
It reports evidence, scene, asset, category, style, severity, inferred confidence
and a suggested action. JSON uses `mrr-art-consistency` v1 with `heuristic:true`.
Findings aid review; they do not score artistic quality or establish game semantics.

| Finding | Evidence used |
|---|---|
| Unknown classification | No reviewed/manual presentation category |
| Texture resolution | More than 4x from the observed category median |
| Texel density | More than one octave from an explicit target, with supplied measured density |
| Logical pixel size | Supplied measured logical scale differs from an explicit target |
| Filter mismatch | Authored sampler differs from selected style |
| Palette limit / mismatch | Visible RGB counts or colors outside the approved palette |
| Roughness / metallic conflict | Authored values differ from explicit style references |
| Normal strength / emission | Authored scalar exceeds a configured reference |
| Missing material map | Existing constant fallback active without ORM |
| Data color space | Declared data map marked sRGB |
| Alpha edge risk | Transparent RGB combined with smooth sampling |
| Brightness / saturation | Extreme encoded averages; intentional highlights remain possible |
| Outline policy | Supplied authored outline width conflicts with policy |

The workspace knows image dimensions, colors and registered material values. It
does not derive measured world scale, outline width or logical sprite pixel size
from policy targets. Those checks need supplied observations. Category medians
are simple statistics, not automatic artistic judgments.

Approve intentional differences with a reason, select assets for manual override,
or prepare supported sampler/palette corrections. Physical material conflicts
require review. Corrections prepare immutable derivatives on a worker; preview
can be disabled or the previous style restored before saving a private revision.
Approval changes analysis, not a global post effect or asset rights.

Owned GPU acceptance exercises analysis, approval, repeated analysis, correction,
rendered before/after and byte-identical rollback. Core tests separately cover
resolution conflicts, unknown classifications, evidence, severity and exceptions.
See the [measured report](Milestone24ImplementationReport.md) and
[acceptance matrix](../compatibility/art-direction-m24-acceptance.json).
