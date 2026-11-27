# PS1 replacement review and ares fallback

Reviewed November 20, 2026, following the user's request: check for a suitable PS1 replacement within the project's license; otherwise re-enable ares PS1.

**Decision:** retain pinned ares v148 as the active experimental PS1 backend and lift the blanket deferral pending another emulator. The review found permissively licensed candidates, but no qualified replacement for this integration. This is a bounded license/source assessment, not a claim that no compatible PS1 emulator exists. No candidate was built, run against the local games, or integrated during this review. In particular, no replacement has been shown here to resolve Crash 2 replay divergence.

## Selection requirements

The project source is MIT. [Licensing](Licensing.md) currently describes permissive runtime components and treats a GPL combined application as a future decision requiring a complete dependency/packaging review. This request is interpreted as preserving that distribution arrangement, rather than silently changing it.

A replacement should allow redistribution and modification, support native Windows x64 embedding, expose bounded input/frame/video/audio and read-only observations, and preserve the upstream emulator's execution authority. It should offer a credible compatibility improvement over the existing experimental backend. A license match alone does not demonstrate that improvement. Missing hardware functionality cannot become renderer-side emulator development.

MIT and GPL are **not inherently incompatible**. MIT code can form part of a GPL combination, with the combination distributed under applicable GPL terms and the original notices retained. That would change the combined distribution obligations; loading a GPL DLL does not automatically avoid them. Exact component versions, source obligations and transitive licenses would need review before selection. [GNU compatibility guidance](https://www.gnu.org/licenses/license-compatibility.html), [GNU MIT/Expat entry](https://www.gnu.org/licenses/license-list.html#Expat).

## Candidates reviewed

| Candidate | Primary license evidence | Assessment for this project |
| --- | --- | --- |
| DuckStation, current master | [LICENSE](https://github.com/stenzek/duckstation/blob/master/LICENSE): CC BY-NC-ND 4.0 | Does not fit the project's free/open modification and redistribution requirements. An old GPL revision would be a separate pinned legacy candidate, not permission to use current code under GPL. |
| Beetle PSX / Mednafen-derived libretro core | [COPYING](https://github.com/libretro/beetle-psx-libretro/blob/master/COPYING): GPL v2 text; [upstream repository](https://github.com/libretro/beetle-psx-libretro) identifies the libretro port | A credible future technical candidate through an existing core API, but not a permissive-runtime replacement. Requires the combined-distribution decision and exact per-file/transitive license audit. Not rejected as non-free. |
| SwanStation | [LICENSE](https://github.com/libretro/swanstation/blob/master/LICENSE): GPL v3 | Another future libretro candidate if GPL distribution is chosen. Does not preserve the present permissive combined-runtime arrangement. No local game or observation qualification performed. |
| PCSX-Redux | [Emulator LICENSE](https://github.com/pcsx-redux/pcsx-redux/blob/main/LICENSE): GPL v2; [project](https://github.com/pcsx-redux/pcsx-redux) | Useful development/debugging interfaces, with the same combined-distribution review requirement. Its separately MIT-licensed OpenBIOS/tooling does not make the emulator core MIT. |
| Avocado | [LICENSE](https://github.com/JaCzekanski/Avocado/blob/master/LICENSE): GPL v2; [README](https://github.com/JaCzekanski/Avocado#readme) | Both a GPL-distribution decision and technical qualification would be required. Upstream documents timer problems, failed boots/crashes and early development; it is not selected as an immediate reliability upgrade. |
| ProjectPSX | [LICENSE](https://github.com/BluestormDNA/ProjectPSX/blob/master/LICENSE): MIT; [README](https://github.com/BluestormDNA/ProjectPSX#readme) | License-compatible candidate. Headless C# core would need a managed/native integration boundary. Upstream calls it experimental, lists incomplete CD timing/resumable DMA/reverb and warns of game problems. Crash 2 appearing in its tested-game list is not replay qualification. No demonstrated reliability improvement for this workload. |
| psxe | [Pinned LICENSE](https://github.com/allkern/psxe/blob/8459c63ed78c703f46e3c51daa65a2fdf96d02e6/LICENSE): MIT; [public API](https://github.com/allkern/psxe/blob/8459c63ed78c703f46e3c51daa65a2fdf96d02e6/psx/psx.h) | The strongest permissive candidate for a future isolated trial: C library, frame stepping, RAM/VRAM/video getters and GPU event callbacks. Its alpha status and incomplete public lifecycle operations prevent treating it as a ready replacement. This is technical uncertainty, not a license rejection. |

## Closer psxe source check

The official repository API resolved master to `8459c63ed78c703f46e3c51daa65a2fdf96d02e6` (commit date July 13, 2026). The official source archive was downloaded to ignored local review artifacts, SHA-256 `156f79ef8d85863900b13cf13f6b4cb8789473b2933afe8055bc2d47a7b351d4`. No source was copied into application targets or public fixtures.

At that revision, [psx.c](https://github.com/allkern/psxe/blob/8459c63ed78c703f46e3c51daa65a2fdf96d02e6/psx/psx.c) implements RAM/VRAM and display access, but hard reset and save/load-state entry points log unsupported and terminate the process. The frame helper advances a fixed update budget; it is not evidence of a completed native-display-boundary contract. The GPU API offers event callbacks that could support an adapter trial without hardware changes. [README](https://github.com/allkern/psxe/blob/8459c63ed78c703f46e3c51daa65a2fdf96d02e6/README.md) says memory cards are temporarily disabled; [releases](https://github.com/allkern/psxe/releases) identify the latest release as alpha. Unsupported save states alone are not disqualifying, since the current backend does not promise them either. Together these leave lifecycle, content compatibility and frame/observation semantics to qualify before replacement.

The source names separately licensed argparse, log.c and tomlc99 components; selecting it would still require an exact compiled-source/notice audit. A root MIT notice is not a completed transitive audit. No emulator repair is proposed. A future trial should use unchanged upstream execution and report failed games as limitations; it should not implement the missing hardware or force initialization.

## Restored ares scope

The active dependency remains ares **v148 / `0aafd85789215e84e1e43415c07d4c88461b7899`**, with the already audited ISC/bundled notices. The [official compatibility page](https://ares-emu.net/compatibility) still labels PlayStation experimental. The existing [PS1 integration](PS1Integration.md), CMake native targets and library scanner already enable PS1; the deferral was in project instructions and documentation, not a disabled runtime flag.

The user's conditional fallback supersedes the earlier blanket wait for another backend. PS1 integration, read-only extraction, renderer/reconstruction work and local compatibility qualification may continue with ares. The current NTSC-U CUE/BIN and explicit local BIOS restrictions remain. No new retail region/format, semantic mapping or verified game result is asserted by this decision.

[Crash 2's failure record](../compatibility/upstream-limitations/crash2-replay.json) retains its suspected status, native evidence and unavailable renderer verification after divergence. Emulator hardware fixes, forced initial memory/RNG, timing changes and relaxed comparisons remain prohibited. Historical milestone audits retain their original results with the superseding decision linked. No core revision, adapter source, observation overlay, game content or license was changed.

## Verification

The existing Debug binaries passed **7/7** focused CTest entries: `emulator_scope`, `game_library`, `compatibility_ps1`, `ps1_native`, `reconstruction_ps1`, `vulkan_reconstruction_ps1` and `vulkan_ps1` (65.25 seconds). Both application Vulkan tests reported validation enabled. Local log: `out/ps1-core-review-debug-tests.log`.

Compatibility validation passed six schemas, 50 public documents and 12 negative mutations. The observation gate verified 24 integration files and 24 generated overlays and rejected four negative cases; local report: `out/ps1-core-review/scope-verification.json`. `git diff --check` passed. No application or core rebuild was required for these policy/documentation changes. These controlled-fixture checks do not certify arbitrary retail games or repair Crash 2.
