# Milestone 24 algorithm and dependency audit

No new runtime/build dependency or dependency revision is introduced. Existing MIT
project code, Vulkan, SDL, Dear ImGui, nlohmann/json, the established image/mip paths,
ares v148, SameBoy and optional existing FFmpeg remain under their existing notices
and license boundaries. Existing license files/notices are not rewritten.

Scale2x was investigated through its author's [algorithm description](https://www.scale2x.it/algorithm)
and [download/permission page](https://www.scale2x.it/download). The reference
distribution is GPL; no reference implementation, optimized code, headers or
binary was imported. This project independently implements the published local
neighborhood rule in scalar C++, credits Scale2x by name, and tests edge/palette
behavior. The author's permission page explicitly permits use of the algorithm
with that name. xBR and other implementations are not integrated or claimed.

Nearest/linear interpolation, Catmull–Rom weights, exact area integration,
histogram ranking, nearest-palette mapping, Bayer dithering, Floyd–Steinberg error
diffusion and finite height differences are implemented locally. No trained model,
paid SDK, proprietary asset pack or cloud enhancement service is required.

The six public color textures and height/emission masks are original procedural
project artwork, reproduced by `tools/generate_art_fixtures.py` with MIT provenance.
New public example profiles reuse existing project-owned assets and known fixtures.
Commercial-derived assets and experimental private checkouts remain local. A
processing manifest records available author/license/source/history and explicit
redistribution status; a source hash is not a rights determination. Unknown rights
remain unknown and existing community-package export gates still reject them.

The explicit runtime allowlist includes only these original example assets and
policies. Generated styles/revisions/cache files remain excluded. Updating the
development runtime's owned resource list does not initiate beta/release packaging.
