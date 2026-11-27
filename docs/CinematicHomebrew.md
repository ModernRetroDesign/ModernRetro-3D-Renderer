# Original cinematic source contracts

These are separate project-authored MIT fixtures. Previous NES/N64 programs and
their hashes/evidence remain unchanged. No ROM/BIOS/commercial movie is distributed.

## Signal cinematic NES

`homebrew/cinematic-nes` builds `cinematic.nes`, SHA-256
`fa5cfe289fcb5e94e54aaba7b753f0611111dd96ac797b74e074b872185eec4e`.
The original NROM program draws a pre-rendered tile movie (128×48, 30 owned frames,
15 fps over 120 native active frames), runs native APU audio, publishes two dialogue
IDs and returns to its source-owned player scene. This is **not** a compressed
native movie codec or proof of retail PS1 FMV extraction. Independent 1280×720,
30 fps VP8/Vorbis media replaces that verified source sequence through Vulkan.

Start begins identity 1; B increments the original skip counter and exits the
sequence. Native game progress increments on natural end/skip. Ordinary controls
are held long enough for the game's own polling loop; no renderer consumes them.
The game's CPU-RAM packet starts at 1024 with guard `[67,77,50,50,1,64]` (`CM22`).
Relative fields are identity 6, active 7, source position 8–9 (little-endian, 60 Hz),
skip 10, scene 11, dialogue 12, tile-movie index 13, game progress 15, native NMI
counter 16–17, original buttons 18, end reason 19, player X 20 and commit byte 63.
The guard's length is cleared while updating the packet; incomplete publication
falls back. This contract is in the **owned game**, not an emulator-source hook.

`profiles/cinematics/signal-cinematic.json` binds that exact content/core. Original
is default. Replacement explicitly uses full-bus audio replacement, two verified
dialogue IDs, owned portraits, a two-second source-clock mapping and short whole
frame dissolves. A longer replacement never extends native progression.

## Cinematic Signal 64

`homebrew/cinematic-n64` and `homebrew/build_cinematic_n64.py` build
`ModernRetro3dRendererN64Cinematic.z64`, SHA-256
`2d8621a350371b7215571856c964791c318b14a33b3024770e89136446ecd088`.
The existing MRR9 owned world protocol and unchanged RSP microcode are retained;
microcode SHA-256 is
`5cb67061e8e1021c671f35f0d085aa61911ee14046f57b83e81728db79de9776`.
The separate source script moves its actual player, publishes native camera,
dialogue and object transforms, and owns the end/skip/game progress. Start begins;
B skips. No renderer-written source transforms or synthetic game initialization
are used.

The packet is at RDRAM 4096. Additional words 26–31 contain cinematic identity,
game-loop tick, skip count, dialogue ID, completed count and CM22 magic. Original
text lives at packet byte 768. The existing read-only N64 decoder accepts one
additional **exact owned cartridge hash**; arbitrary retail/unknown hashes remain
incompatible with that owned protocol. No adapter, native core or instrumentation
source changes are introduced by this extension.

The native game-loop counter is not a verified fixed-rate clock. Initial 240-step
observation reached tick 119; the natural 180-tick script occupied 387 active native
frames in qualification. The profile therefore uses rational emulator frames since
an observed inactive→active transition, source dialogue IDs and source end. Its
six-second camera track holds the final authored key until actual end. Expected
duration is unknown (zero), with no assumed fade-out boundary. This is an observed
integration fact, not a confirmed emulator defect or permission to change timing.

`profiles/games/n64-cinematic.json`, two new visual profiles and
`profiles/cinematics/n64-cinematic.json` reuse verified submitted geometry,
replacement skeletal/directional-sprite characters, current source player tracking,
existing lighting and M20 captions/portraits. The external owned 440/880 Hz WAV bed
loops through M21's mixer in explicit Overlay mode. Native bones, retail animation
semantics and native audio stem separation are not claimed.

## Scope review

| Change | Class | Reason / reads / writes / validation |
|---|---|---|
| Independent decoder/controller/camera/UI/Vulkan/audio integration | A | Reads prepared assets and immutable observations; writes only renderer/mixer resources. Native frozen RAM/RGBA/PCM/frame checks and existing regression suite apply. |
| Owned hash extension in `src/emulation/N64Graphics.cpp` and declaration | B | Existing public memory/graphics observations already suffice. Reads the unchanged owned protocol for one exact new original ROM. Writes decoded presentation state only; no native memory, core scheduling or capture hook changes. Old owned and unknown-hash gate tests remain in the N64 regression suite. |
| New NES/N64 owned source programs | A | New fixtures implementing their own gameplay/scripts, separate from previous protected fixtures. Both are built and hashed; normal native controls exercise them. |
| Native state/rewind restoration | D / unavailable | No public native API. Only renderer notification policy is implemented/tested; no hook, serialization or emulation substitute is added. |

Existing public interfaces are sufficient for all implemented work. Consequently no
necessary emulator instrumentation change exists and no new patch is justified.
Pinned ares v148 `0aafd85789215e84e1e43415c07d4c88461b7899` and SameBoy 1.0.5
`ea667ad79aa28409f034b1fd6da7304e1844750d` remain authoritative and unmodified.
Native comparisons specify selected RAM and complete **published** RGBA/PCM/frame
count at the same held native frame. They do not establish all CPU registers,
unpublished hardware state, independent replay or native save-state equivalence.

## Reproduce media

`tools/build_cinematic_assets.py` creates mathematical imagery, tones, portraits
and original subtitle text. It uses the separate installed FFmpeg 8.0 encoder only
as a local build tool, never as a linked/shipped binary. Explicit matrix conversion
and a metadata remux preserve the intended limited-range BT.709 matrix, sRGB transfer
and BT.709 primaries. The first prototype encoder omitted transfer/primaries; initial
assets/evidence remain in ignored `out/` and are not final color qualification.

`tools/build_cinematic_fixtures.py` creates tiny VP8/PCM, VP9/FLAC, unsupported H.264
and explicitly tagged HDR rejection fixtures. `--long` adds a 125-second 720p test
stream in a local output directory. `tests/CinematicBenchmark.cpp` checks actual
timestamps, tones, queue/memory bounds and cancellation; this measures software
presentation, not hardware display/acoustic latency. Public test media licenses and
hash inventories accompany owned fixtures.
