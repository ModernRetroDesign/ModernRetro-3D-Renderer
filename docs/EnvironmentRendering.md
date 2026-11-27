# Environment rendering techniques and limits

The M23 implementation extends the existing advanced Vulkan pipeline, PBR lights,
shadow atlas, HDR/post pass, material/mesh/sprite instancing and particle textures.
It adds no runtime dependency, emulator patch or new hardware-emulation path.

| Feature | Implemented technique | Important limit |
|---|---|---|
| Water surface | Authored subdivided plane, source-time analytic waves and analytic normals | Presentation geometry, no native swimming/collision change |
| Reflection | Existing environment panorama or procedural sky, Fresnel/PBR response | Environment-only reflection, not a scene mirror, planar reflection or ray tracing |
| Refraction | Main color/opaque-depth post sampling with special transparent surface normal/depth metadata, bounds/foreground rejection | Screen-space distortion of already composited color; not opaque-only physical transmission; layered transparent surfaces remain approximate |
| Shoreline | Available opaque/background versus surface-depth thickness estimate | Screen-space approximation only; no recovered coast or collision boundary |
| Underwater | Source-associated camera/authored state, color attenuation, distortion, optional analytic caustics and bubble sprites | No physical scattering, volumetrics or recovered underwater gameplay semantics |
| Sky | Procedural gradient, configurable sun/moon/star terms; panorama sampler | No physical atmospheric scattering |
| Cubemap asset | Six ordered faces converted during preparation into the existing panorama sampler | Environment-map conversion; no additional cube-map rendering engine |
| Clouds/haze | Source-time procedural cloud pattern advected by shared wind settings and sky haze | Simple analytic cloud layer, not volumetric clouds |
| Fog | Existing distance fog plus optional height-dependent approximation | Neither implementation is volumetric fog |
| Rain/snow/dust | Bounded deterministic screen/world particle field, wind and authored shelter rejection | No precipitation collision solver, precipitation-driven gameplay or universal indoor detection |
| Foliage | Seed-approved billboard instances, shared wind field, distance/count/player-visibility limits | No new collision, native growth semantics or automatic retail terrain population |
| Decals | Existing alpha sprite path on observed horizontal terrain tops, lifetime/fade/bias | No arbitrary surface projection, wall normal recovery, impact inference or animation-end trigger |
| Wetness/snow | Explicit material selection, PBR roughness/darkening and top-facing snow tint | Visual treatment only; no native material or surface-friction changes |
| Glass/ice | Existing transparent PBR/environment reflection plus supported screen distortion | Sorted transparency and multi-layer/volume limitations; no physical IOR transport |
| Mirror | Existing environment reflection with authored metallic/roughness values | Does not reflect arbitrary live scene objects |
| Material animation | Existing UV transform plus source-time scrolling; supported wave/wind deformation | No simulation or source-memory writes |

Refraction needs independent color-attachment blending in addition to the existing
HDR/sampled-depth support. The device enables that feature only when reported by
Vulkan. The new optically tagged draw uses a separate pipeline: visible color
blends normally and the auxiliary target writes surface metadata. Existing draws
keep their original pipeline choices. Low quality or unsupported hardware uses
the simpler fallback. No extra scene-color copy or render target is allocated for
this approximation.

Sky renders before geometry and transparent particles so a later post-sky fill
cannot erase alpha effects or replace the background behind water. World UI still
uses the existing final UI composition. Screen-only data is never promoted into a
free-camera world. Explicit enhanced-2D selection may use the native frame as an
unlit background and add an authored screen treatment; Original remains separate.

The owned showroom's images are renderer fixtures. The unchanged owned N64 game
provides exact-hash native world/player/camera observations and authoritative
movement/collision; its environment regions remain authored. Retail unknowns must
fall back or use explicitly labeled authored screen treatment. None of these
techniques establishes arbitrary retail geometry, water semantics, weather,
day/night clocks or room membership.

`environment-performance.json` contains per-feature/preset source-frozen showroom
measurements, sample counts, CPU preparation, GPU query values, draw/instance
counts and resource bytes. Tiny feature deltas near measurement noise must not be
reported as a guaranteed speedup. Debug validation timings are diagnostic only;
shipping performance claims require the configured Release run and its hardware,
resolution, source initialization and sample scope.
