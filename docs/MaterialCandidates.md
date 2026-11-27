# Material candidates and authoring

The existing Vulkan metallic-roughness pipeline consumes normal, ORM and emissive
textures. Milestone 24 produces these inputs through the existing asset registry;
it does not add a parallel material database or alter native console graphics.

`generateMaps` accepts a color image, authored parameters and optional independent
height, roughness, metallic, AO and emissive sources. Maps must match source
dimensions. The workspace selects registered linear masks; the batch tool also
accepts explicit confined mask files. Their identities are recorded. Missing
required height data fails if luminance estimation was not explicitly permitted.

| Output | Method and interpretation |
|---|---|
| Height | Authored linear red-channel height or explicitly permitted linear-luminance estimate; amplitude, inversion, bias, blur, clamp/wrap |
| Normal | Central differences of that height, normalized tangent-space RGB, configurable strength and Y orientation; not recovered original surface geometry |
| ORM red | Authored AO, full unoccluded constant, or an explicitly permitted local height-concavity estimate |
| ORM green | Authored roughness mask or authored constant/category preset; not guessed physical roughness from brightness |
| ORM blue | Authored metallic mask or authored constant/category preset; gray pixels never imply metal |
| Emissive | Explicit mask times authored color; no mask produces black, not guessed light emission |

Normal/ORM/height use linear GPU data uploads. Base and emissive use sRGB color
uploads. ORM channels are occlusion, roughness and metallic. Generated ORM is
normally applied with material multipliers of one. Emissive intensity stays a
separate scalar, retaining values above one instead of clipping them into RGBA8.
An optional bounded emission pulse uses the scene's existing presentation source
clock in the advanced Vulkan path. Holding source time holds emission. The pulse
does not establish a gameplay event, change native timing or animate emulator RAM.

Stone, wood, metal, fabric, ceramic, glass, plastic, painted and wet presets are
editable authoring defaults. A glass preset alone does not establish transparency,
refraction or physically correct glass: existing alpha/environment properties
still control those features. Candidate outputs carry their exact methods and
`reviewRequired:true`. Authored mask provenance remains separate from heuristic
height/normal/AO estimation. There is no claim of physically accurate material
recovery, geometry ray-traced AO or reliable material classification from color.

Height is available for inspection/export and normal derivation. It does not
displace geometry in this renderer. Normal mip/format handling uses existing
renderer support; generated maps default to level zero. Generated normals are
length-validated, scalar channels bounded, references/dimensions checked, and
color-space mismatches rejected before activation. Normal generation strength
can reach 16; the existing live material normal multiplier remains capped at 4.

The neutral showroom displays six original texture categories under identical
lighting. Compare camera and lighting conditions before judging differences.
The workspace offers data-map inspection and optional neutral scene lighting;
the standalone GPU acceptance additionally checks actual PBR shading, color
grading rollback, emission timing and output-palette enforcement.

Private visual-profile revisions contain original assets alongside derivative
assets and material references. They use the established revision/check-out format,
are validated by `ProfileManager`, and retain unknown/private rights. Generating a
map does not grant permission to distribute its source or derivative. Existing
portable-package licensing gates remain authoritative.
