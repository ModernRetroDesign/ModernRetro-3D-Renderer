# Art Direction workspace and visual profiles

Run `ModernRetro3dRenderer --art-demo`, `--art-n64-demo` or `--art-ps1-demo` for the
unchanged original owned games with art profiles. The console's Art Direction
panel also works with an already active compatible visual profile. Original native
display remains available. Production N64/retail PS1 save/load stays gated; none
of these commands restores an emulator state.

## Workspace

Textures selects an existing decoded profile asset, enhancement method, integer
factor or dimensions, color/data semantics, cleanup, sharpness and palette/dither.
Prepare preview runs CPU work on a worker; export additionally creates a private
immutable batch derivative. Processing all registered images is explicit. Data
maps require linear/normal semantics and cannot be treated as color sources for
heuristic material generation. Bitmap fonts reject destructive atlas processing.
The decoded original pixels, enhanced result, split and difference views and four
generated map views use actual uploaded textures. A difference is not a quality
score. Whole-scene comparisons use the same immutable presentation observation
and camera, without native state loading.

Materials provides authored category defaults, normal orientation/strength,
roughness/metallic, height parameters, AO estimate controls, emissive color,
intensity/pulse, explicit mask selection and neutral preview lighting. Palette
supports technical presets, frequency-based extraction, JSON editing, import and
protected Save As. Styles provides presets, structured grading controls, strict
JSON, validation/preview, a private style copy, private visual-profile revisions,
load, follow-profile and rollback. Invalid preparation retains the previous live
resources. UI callbacks queue GPU work; installation/release happens between
render calls. Cancellation/obsolete content cannot install a partial preview.

Consistency reports asset/scene/style/category, severity, confidence, evidence and
suggestion. Unknown category stays unknown. Findings are heuristics, not artistic
truth. An author can approve intentional differences with a reason, select an
asset, prepare a non-destructive suggested correction, or revert. Approval affects
analysis; it does not certify game semantics or asset rights. No automatic change
is applied merely because a finding exists.

See [analysis rules and evidence limits](ArtConsistency.md). Existing visual
profile rendering/light/shadow controls and M23 environment profiles remain the
authority for lighting treatment, weather, water and reflections. Art policies
compose material, sampler, palette and color treatment with those systems; they
do not introduce a second lighting database. Existing UI profiles retain font,
text color and contrast controls. Optional art UI treatment changes icon tint and
sampling while preserving text readability and authored pixel/display sizes.

Private copies live under ignored `profiles/generated/art`. A visual-profile
revision preserves original registered assets with `-source` IDs and adds derived
normal/ORM/height/emissive references. It uses existing package/revision validation
and a separate check-out, not an automatic public export or source overwrite.
Existing workbench tools can inspect that checkout. Sources with unknown rights
remain ineligible for portable public packaging.

## Embedded policy

Existing visual profile v2 accepts `artDirection` v1, validated by
`profiles/schemas/art-direction.schema.json` and the strict C++ loader. Existing
v1/v2 profiles remain valid without this optional policy. Assets/classifications
refer to the existing registry IDs; unknown asset references fail. Standalone
style files under `profiles/art` are reusable policy documents loaded explicitly
by the workspace, not a second asset registry.

```json
{
  "version": 1,
  "preset": "stylized-3d",
  "game": {"roughness": 0.65},
  "scenes": [{
    "id": "cave-grade", "scene": "verified-cave-id",
    "evidence": "Existing reviewed decoder scene contract",
    "confirmationFrames": 2, "transitionSeconds": 0.5,
    "override": {"grade": {"saturation": 0.5, "temperature": -0.2}}
  }],
  "assets": {
    "my-texture": {"processAuthored": true,
      "override": {"texture": {"scale": 4, "resample": 2}}},
    "my-authored-sprite": {"excluded": true}
  }
}
```

Precedence is explicit asset policy, matching scene policy, game settings, reusable
preset, compatible defaults. Grade, texture and map blocks replace as complete
blocks; individual material/sampling fields patch independently. Asset overrides
control material/sampling and local batch processing. Scene-wide grade, target pixel
grid and UI controls cannot target one asset; the parser rejects those combinations
and directs authors to local texture color controls. Asset exclusion preserves
its source processing/material/sampling values; global scene grading/palette
still treats the composited world as one picture. Per-asset post-grade masks are
not implemented. Analysis exceptions do not disable a global post effect.

Authored replacements are processed only with `processAuthored:true` or an explicit
workspace/batch command. Texture dimensions never replace logical visual sizes.
Prepared CPU derivatives and GPU reuse include processing configuration, decoded
identity and original dependencies. Changing settings cannot reuse a stale GPU
texture just because source paths stayed the same.

## Context and transitions

Rules reuse M23 observation contexts, confidence fields, authored regions and
source clocks. A rule may select a decoded scene, existing environment state,
cinematic state, reviewed scalar conditions or an authored region over available
positions. Unknown/unavailable inputs do not match. A region does not prove a
native water/interior/event identity. No new memory decoder or heuristic event
detector is introduced. Higher priority wins; equal-priority conflicts use game
defaults with a diagnostic. Distinct source frames confirm changes. Smooth
transitions use native frame time; repeated frames/pause do not advance them.
Generation/backward-frame changes reset transient transition state.

Global grading composes after existing environment presentation and before the
final existing UI/video composition. It supplies exposure, contrast, saturation,
white balance, tint, lift/gamma/gain and existing tone mapping. Neutral controls
retain the neutral result. There is no LUT loader. Cinematic rules can treat
reconstructed scenes/characters and explicitly set a separate `videoGrade` block.
That block applies exposure, contrast, saturation, temperature, tint,
lift/gamma/gain and tone mapping to the existing decoded movie texture on the GPU.
It defaults off, even for pixel-art styles; it never resizes, requantizes or
modifies decoded frames. Neutral controls retain the original composition path.
Existing movie fit/reframe/crop/compare, opacity, fades and final caption/UI
composition remain in use. Scene grading does not automatically grade HD movies.
Movie-only rules can use the public native frame/rate clock when no world decoder
is available. No native script, audio clock or emulator execution is changed.

Consistency findings distinguish policy targets from observations. Logical pixel
scale and texel density are checked only when the caller supplies measurements;
the workspace does not invent those measurements from requested policy values.
Texture-resolution and palette findings remain available from decoded images.

Classic Pixel, Enhanced Pixel, Hand-Painted 2D, Stylized 3D, Modern 3D and Retro 3D
are policy presets. They do not generate hand-painted/realistic detail. Pixel
styles combine existing low-resolution scene targets, point sampling, approved
scene output palettes and safe sprite placement. Original and final readable text
are preserved. A perspective scene cannot maintain identical apparent texel size
at all distances. There is no new affine UV/hardware-emulation effect.

## Qualification commands

```text
ModernRetro3dRenderer --art-gpu-smoke
ModernRetro3dRenderer --art-cinematic-smoke
ModernRetro3dRenderer --art-native-smoke ui
ModernRetro3dRenderer --art-native-smoke n64
ModernRetro3dRenderer --art-native-smoke ps1
ModernRetro3dRenderer --art-retail-case PRIVATE_CASE.json PRIVATE_SCALAR_REPORT.json
```

The retail command only uses existing local content and optional existing profile
roots/input recipes. A missing verified replacement mapping is an integration
limitation; it retains Original and cannot qualify enhanced reconstruction. No
commercial image, ROM, BIOS, save, raw RAM or generated profile is uploaded.
