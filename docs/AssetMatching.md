# Explainable asset matching

Matching ranks alternatives deterministically using identifiers, verified category, tags, exact/shape descriptors, dimensions, clips and directions. Rows explain support, contradictions, missing resources/clips/directions and similar-score alternatives. Unavailable assets remain visible as unsupported; suggestions never activate themselves.

F10 filters indexed assets by kind, tag, license, animation, mode and directions. The API also accepts target size. Validated profile assets and exported atlases receive reusable descriptors. Unspecified attribution stays explicitly unverified; a license string cannot certify redistribution rights.

Mappings require reviewer/evidence and can be accepted, rejected, locked or restored. Priority is verified user, verified game, pack, suggestion, fallback. Ordinary automation cannot overwrite locked/rejected decisions. Graphics candidates need an explicit decoded-object binding for runtime instance export. Mesh/builtin primitive, sprite atlas, texture and simple material mappings work; skeletal animated meshes and per-object particles remain catalogued unsupported capabilities. No ML/cloud dependency is required. [Profile generation](ProfileGeneration.md).
