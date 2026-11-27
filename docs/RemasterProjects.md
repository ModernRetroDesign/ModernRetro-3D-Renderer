# Remaster projects and complete packages

Open **Project and Packages** from the profile workspace, or press
**Ctrl+Shift+P** in a console session. Load the exact game before creating a
project or applying its presentation. F12 continues to open the profiler.

## Private authoring

Choose a new directory, project ID, name and creator, then **New project**.
**Open project** opens a directory containing a saved `head.json`. Existing
directories are never overwritten by New or Save As. Save As creates an
independent vault and changes the editing destination.

The project coordinates existing profile, wizard, reconstruction, asset and
media formats. Its version-1 document records the exact console, backend,
backend version/commit and content hashes; component IDs, kinds, relative
documents, dependencies and claims; immutable asset hashes/sizes; provenance;
and private editor drafts. The saved revision is the digest referenced by
`head.json`, rather than a mutable field inside the hashed document.

**Capture active components and dependencies** imports active supported
profiles and their validated resources. The component importer also accepts an
existing document relative to the application's profile root. Required and
enabled flags can be changed per component. Revision major/minor/patch controls
set the version used for upgrades. Preflight reports missing or incompatible
references; opening a project does not automatically activate its presentation.

The shared Undo/Redo history restores actual visual/UI/sprite, decoder wizard,
reconstruction/character, art/material, audio, cinematic and environment editor
drafts. It also records project metadata, references and rights changes. History
contains document revisions and asset references, not copies of binary assets.
The default limit is 64 edits; editing after Undo discards the redo branch.
Authoring history never saves, loads or rewinds native gameplay.

Private editor drafts and validated distributable profiles are distinct. Use
each workspace's existing validate/save or derivative-export operation before
capturing a revised distributable component. Unsaved draft text is preserved by
project Save/recovery; it is not silently promoted into a valid runtime profile.
Capture the revised component to replace its project reference before export.
Project-local reconstruction assets are prepared from the private vault during
Open, Save As and recovery; restoring a draft does not rely on their original
installation paths. Cached asset views are separate from native saves.

## Autosave and recovery

Autosave defaults to enabled, 60 seconds and 3 seconds idle. Its controls are
stored per project. Eight recovery generations are retained by default. An
unchanged checkpoint does not hash large assets again. The saved project HEAD
is independent of the autosave index. Recovery Compare, Recover, keep-saved and
cancel controls are shown when checkpoints/interrupted-session records exist.
Recover restores persisted authoring data as an unsaved working revision;
**Save** explicitly publishes it.

Storage uses immutable `blobs/` and `revisions/`, an OS writer lease, durable
atomic HEAD publication and private transaction/session records. Multi-file
publication means readers see the previous or next complete manifest and its
already staged assets; it is not a filesystem-wide transaction. Process-death
tests cover the publication boundaries. Hardware power loss, failing storage
firmware and hostile concurrent mutation are not certified by those tests.
Unknown, changed or unowned files are preserved during cleanup. Failed staging
can leave private diagnostic data; it never replaces a valid saved HEAD.

## Complete packages

The complete package is a directory with `package.json` and validated payloads,
format `mrr-complete-remaster`, version 1. It is separate from legacy
ProfileExchange, whose 128-file, 4 MiB/file and 16 MiB total limits are unchanged.
Default complete-package bounds are 4,096 files, 512 MiB/file, 2 GiB total and
4 MiB for the coordinating document. Streaming copies/hashes bound transient
memory. Hard limits remain enforced even when callers choose higher budgets.

Dependency closure uses the existing visual, rig/mesh/glTF, atlas, material,
audio, cinematic/subtitle/dialogue, environment, art, wizard, reconstruction and
rule validators. Every declared file has a SHA-256 and size. Unexpected files,
links/hardlinks, case aliases, traversal, protected/private directories and
executable formats are rejected. Opaque BIN files require a validated glTF
owner. Packages do not contain ROMs, BIOS, native states, cartridge saves,
memory cards or private editor drafts.

Review each file's creator, license, source/permission, attribution and derivative
history, and explicitly declare redistribution permission. Provide the full
required license/copyright notice. Original project MIT text is available as a
default; other notices must be supplied. Checks do not establish legal ownership
or authenticity. **Package dependencies and conflicts** records exact required
versions, optional dependencies and incompatible package IDs in reversible
private project metadata. Import/reexport preserves these declarations and
custom notices. Export blocks incomplete closure, integrity and rights failures.

## Installed presentation

Inspect and review a complete package before installing it. Installation starts
disabled. The installed registry defaults to the private application preferences
directory outside the repository. Its list provides enable/disable, explicit
load order, newer-version upgrades, rollback to up to eight retained versions,
and dependency-aware uninstall. Original source projects are independent.

Higher order wins; equal order resolves by package ID. Review displays both
versions, the winner and fallback. Visual and media overrides select whole
profiles rather than inventing merged decoder or hardware behavior. There is
one active complete visual, audio, cinematic, environment and art profile per
consumer. Overlapping consumers are reported even if package authors omit
claims. Different decoder/game/rule contracts block activation.

A package change first stages and validates every enabled target view. For the
loaded game, separate visual/media consumers prepare resources while the
previous set remains live. Only successful preparation permits registry HEAD
publication, followed by an allocation-free visual/media handoff between render
calls. Cancellation is safe before publication; committed changes finish their
acknowledgement and cleanup. Failure before commit retains both previous
settings and presentation. Interrupted records remain diagnosable against the
authoritative registry HEAD. Enabled packages are reapplied when their exact
game identity is loaded; **Original presentation** restores original output.

Asset ownership records and retained/shared references protect uninstall and
cache cleanup. Added user files and preexisting unowned blobs are preserved.
Progress, cancellation, preflight and local errors appear in the workspace.
The optional exported operation report includes operation names, success and
time, not assets, game media, paths, editor text or exception details. Nothing
is uploaded automatically.

Preflight distinguishes configuration/resource validation from playability and
semantic coverage. Valid files do not establish verified game reconstruction.
Unverified cinematic/audio mappings retain their existing Original defaults.
N64 and retail/disc PS1 production save states remain disabled. Pinned emulator
revisions and hardware-emulation behavior are unchanged.
