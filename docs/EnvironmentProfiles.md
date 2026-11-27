# Contextual environment profiles

Milestone 23 uses `profiles/schemas/environment-profile.schema.json` and the strict
C++ environment loader. Profiles affect presentation only. The pinned emulator
still owns controls, execution, memory, collision, physics, scripts and native
video/audio. No profile can import a ROM, BIOS or native save state.

## Choosing a presentation

`--environment-demo` opens the original renderer showroom. It contains no native
game and uses authored scene geometry. `--environment-n64-demo` runs the existing,
unchanged owned N64 game with its exact-hash world decoder and an explicitly
authored environment profile. Its pool and climate regions do not establish
native swimming or native weather semantics. Original display remains available.

The console's **Environment presentation** panel supports loading/preparing a
profile, following context rules, choosing an authored state, adding biome
templates, editing draft controls/JSON, previewing a private draft, saving a new
private copy, and reverting. Editing a draft does not change the active profile.
Preparation validates the binding and assets before publishing GPU resources.
Failed preparation keeps the active profile. A new source observation is needed
after activation/reset; step or resume a paused game to obtain it.

Copies and previews live under ignored `profiles/generated/environment`. They are
excluded from the explicit release allowlist. Public packs are examples, not
automatically compatible retail mappings. The zero content hash in renderer-only
templates denotes no native ROM; it must never be treated as a retail binding.

## Identity, confidence and rules

Each active profile binds system, backend, pinned revision and exact content
SHA-256. Optional byte guards reject an unqualified source packet. Fields read
only existing public memory views, with explicit offsets, widths, byte order,
verification flags and evidence. Failed reads remain unknown.

Rule precedence is verified game rules, explicit user choices, authored user
rules, compatible packs, enabled reviewed inference, then the declared safe state.
Higher integer priority wins within a tier. Equal-priority rules selecting
different states conflict and return the safe state. Same-state ties select a
stable rule ID. Verified-game rules require verified fields and cannot be
manufactured from authored region bounds. Inference is disabled by default.

Field confidence and authored presentation confidence are separate. A verified
player position inside a profile-authored pool remains an **authored pool**.
Raw blue pixels, motion, a selected model or an animation's end do not identify
native water, weather, impacts, an interior, or a usable game-world camera.
World effects additionally require qualified coordinates. Captured source-order
geometry cannot authorize world-depth effects. Unsupported world requests retain
the source presentation.

The `original` state in the supplied profiles has `enabled:false`. It provides an
explicit safe fallback. A pack can instead declare a gentle authored fallback;
that choice must remain visible in the profile.

## Transitions and recovery

Rules support immediate, linear and smooth transitions, durations and confirmation
counts. Confirmation uses distinct source frames, not display refreshes. The
controller evaluates interrupted transitions at the current source time before
starting the next one. Scalar lighting, fog, sky, wind, grading, wetness and audio
settings interpolate. Discrete resource selections change at the rule boundary;
this does not claim a blended cubemap or simultaneous physical rain/snow model.

Time comes from the source's rational frame rate. Repeated frames and pauses do
not advance it. Wind/weather use bounded deterministic presentation seeds; native
RNG is never readjusted. Scene/generation changes and backward frames reset the
presentation epoch and transients, then resolve the current context. Unload drops
profile resources. Level/profile transitions reuse prepared resources within a
profile and do not upload a new texture for each particle or plant.

Native save/load-state and rewind interfaces are currently unavailable. Generation
and backward-frame tests qualify renderer recovery notifications only. They do
not qualify an actual emulator save/restore/rewind cycle, source-state equivalence,
or exact restoration of every stochastic transient.

## Configurable content

States declare a coordinate space, atmosphere, lights/fog/grade, weather/wind,
emission bounds and shelters, water planes, approved seeded vegetation regions,
selected source materials, source-event decals, audio, and budgets. Templates
cover forest, desert, snow, cavern, underwater, industrial and urban presentation.
Their bounds and object selections must be reviewed for the target scene.

World vegetation is visual-only. Count/distance budgets and a player exclusion
radius limit unnecessary obstruction; no new collision is introduced. Decals
currently use source events and observed horizontal terrain tops, bounded count,
fade/lifetime and a small depth bias. A ground mark authored for a verified melee
event is not a recovered weapon impact or a verified footprint. Arbitrary wall
impacts, skeletal attachment and unobserved surface normals are unavailable.

Material overrides explicitly select source object IDs. They can set PBR values,
opacity, tint, emissive strength, UV scrolling and supported special surfaces.
Wetness and top-facing snow affect selected surfaces, not authoritative game
material/collision data. Vegetation/water deformation is applied consistently in
the supported scene/shadow paths. World debug outlines display authored volumes;
they are not native collision geometry.

## Audio, cinematics and UI

Environment clips use the existing M21 mixer and a separate ambience group.
Group fades do not stop unrelated ambience. Native PCM is never suppressed by an
environment profile. Original audio policy remains available; select the existing
Overlay policy to add environment ambience. Existing explicitly selected full
replacement policy remains under the audio workspace's authority. Selective
native separation cannot be enabled by this profile format.

Underwater filtering/reverb combine with the existing audio treatment; leaving
the environment restores the prior filter settings. Storm sound schedules use
the source presentation clock. Fast-forward/recovery must not replay obsolete
one-shots. Cinematic presentation and audio retain priority. M20 UI composition
remains last when independently described UI exists. An unknown fused native HUD
cannot be isolated from its framebuffer without a reviewed mask/profile.

## Validation and resource limits

Six-face sky assets are ordered +X, -X, +Y, -Y, +Z, -Z. Preparation converts them
to the existing panorama sampler; this does not enable live scene reflections.

Unknown properties, duplicate object keys, unsupported policies, invalid bounds,
unresolved references, fractional integer fields, excessive nesting/complexity,
unsafe paths and incompatible bindings are rejected. Documents and normalized
editor text are bounded at 256 KiB. Assets remain confined to the profile root;
preparation uses one worker, at most 32 MiB of decoded media per prepared profile
and a bounded cubemap conversion workspace. Audio clips reuse the existing decoder
budget. Profile publication is a staged atomic no-replace operation.

Quality levels bound foliage/particles; per-state budgets can reduce them further.
Existing renderer draw/material/texture counters and timing reports remain the
measurement source. Hardware without the required advanced targets retains
Original. Low quality disables depth-aware refraction; water still has the
documented transparency/environment-reflection fallback. Actual measured limits,
native/retail qualifications and exceptions belong in the implementation report.
