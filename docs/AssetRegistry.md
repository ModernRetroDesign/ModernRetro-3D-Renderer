# Reconstruction asset registry

AssetLibrary complements the existing runtime registry with ID, kind, confined file/actor, author/license/source/hash, dimensions/world scale, clips, material slots, tags, modes, directions, optional verified category and signature. Kinds cover sprites, atlases, meshes, animated-mesh metadata, textures, materials, modules and particles.

Indexing validates static mesh JSON/glTF, native atlas actor/clips, raw RGBA dimensions and simple material data. Paths must stay within an explicit root; absolute/traversing/linked paths, excessive files and invalid dimensions fail. Missing files are unavailable. File-free primitives require explicit builtin box/crystal provenance; demo atlases require their builtin provenance. Supported atlas direction counts are 1/4/8/16.

Versioned library JSON restores metadata and rechecks local resources. Projects omit asset payloads. Skeletal glTF evaluation and per-object particle replacement remain unavailable despite searchable metadata kinds. Attribution is preserved; imported rights remain the owner's. [Licensing](Licensing.md) / [matching](AssetMatching.md).
