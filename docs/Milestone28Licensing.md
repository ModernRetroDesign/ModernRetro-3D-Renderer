# Milestone 28 licensing and release boundary

November 24, 2026. ModernRetro3dRenderer remains free and open source. Existing
license texts, dependency versions and emulator integrations are retained.

New cache/startup/CRT/photo/output/AVI/recording code is project-owned MIT source.
Raw BGR24 and PCM16 use this implementation: **no mandatory codec library,
proprietary encoder, external runtime process or new runtime dependency**.

An optional same-source FFmpeg encoder variant was attempted privately. Git Bash
could not create its MSYS object (access denied); no SDK was produced. The
unverified helper variant is archived privately. Production build/audit helpers
are restored byte-for-byte to M27. No permission/security/toolchain workaround.

Existing FFmpeg **8.0.3**, revision
`8ae0b34901ba60a802f183ee75a250a9fc3e09a5`, remains the shared narrow
LGPL-2.1-or-later decoder-only build. Actual audit: 145 files checked, matching
corresponding source, VP8/VP9/FLAC/Vorbis/PCM16 decoders, Matroska/WebM demuxing,
file protocol, **no encoder/muxer**, no external codec libraries. Its existing
corresponding-source/notices gate remains mandatory when packaging those DLLs.
Installed FFmpeg used for independent test decoding is a local diagnostic only;
it is not linked, copied or distributed.

Pinned ares v148 and SameBoy 1.0.5, upstream source, 24 observation overlays and
existing dependency notices/licenses are unchanged. Full source verification
checks 3,633 ares and 637 SameBoy files. New host output observation is read-only.

Public packaging uses an explicit allowlist: the new user guide, original public
fixtures, required source/notices and runtime tools. Generated profiles, projects,
saves/cards, game/BIOS data, private captures/photos, recordings, startup reports,
caches and preferences remain excluded. Recognized private cache/AVI contents
are refused even after renaming. Portable remaster packages strip private
authoring. Formats are mirrored in CMake, Python and project validation.

README's three required AI-development/human-supervision paragraphs remain
verbatim. Actual local package verification and its manifest/hash are retained
with M28 evidence. No archive or private data is uploaded automatically.
