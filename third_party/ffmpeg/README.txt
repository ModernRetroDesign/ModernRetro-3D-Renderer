Optional FFmpeg decoder used by ModernRetro3dRenderer

Version: 8.0.3
Commit: 8ae0b34901ba60a802f183ee75a250a9fc3e09a5
Official source: https://ffmpeg.org/releases/ffmpeg-8.0.3.tar.xz
Source SHA-256: 6136812ea6d4e68bdba27e33c2a94382711cdf4f8602ffef056ff792bd6f9818
Upstream: https://ffmpeg.org
Runtime license: LGPL version 2.1 or later. See COPYING.LGPLv2.1 and LICENSE.md.

Decoder-enabled release packages place five dynamically linked libraries in the
application directory. This folder contains their exact corresponding unmodified
source archive, identity, configure flags, build script and changes record. Other
upstream per-file MIT/BSD notices and copyright attributions are preserved in full
inside the accompanying original source archive. No FFmpeg source patch was used.
Project-authored integration/build scripts use the repository MIT license.

You may replace these shared libraries with ABI-compatible modified versions and
debug those changes. ModernRetro3dRenderer imposes no reverse-engineering restriction.
The source/build verification gate qualifies our release candidate; it is not a
runtime restriction on your library replacement. No proprietary video middleware,
encoder program or installed fixture-encoding tool is included in the package.

To rebuild the corresponding SDK on Windows, use an x64 MSVC developer environment,
Git's shell, GNU make 4.4.1 and Python. From this folder, for example:

python source/build_ffmpeg_sdk.py --archive source/ffmpeg-8.0.3.tar.xz --out <new-empty-build-directory> --bash <git-bash.exe> --make <make.exe> --jobs 4
python tools/verify_ffmpeg_sdk.py --sdk <new-empty-build-directory>/sdk

The script accepts only the exact source archive, uses a clean build and disables
GPL, nonfree, version-3-only features, networking, external codecs and encoders.
Native Windows make dependency-file quoting is bypassed with the recorded
CCDEP/CXXDEP/ASDEP/HOSTCCDEP=true overrides; no runtime or source patch is involved.
The rebuilt SDK contains all corresponding materials and SHA-256 identities.

The narrow supported media set is local Matroska/WebM VP8/VP9 with optional
Vorbis/FLAC/PCM-S16LE audio. Unsupported media preserves original presentation.
Software license compliance is not a jurisdiction-specific patent-clearance claim.
