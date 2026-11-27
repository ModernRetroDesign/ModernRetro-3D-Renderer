# Signal Audio: original AU21 source contract

This isolated NES game derives from the project's original Signal Interface
source. Existing UI20, Signal Yard, Relay, N64, PS1 and Sky Dock sources and
fixture identities are unchanged. The AU21 cartridge SHA-256 is
`eb9fde6702c30e0f213d62343cd44e977e3e21df6f68478e5b7d88bc82c9f39b`.
Build with the existing pinned cc65 toolchain using `mrr_audio_homebrew`.

The game itself owns controller processing, movement, jump acceptance, attacks,
ammo, boss damage, inventory, menus and its native NES APU driver. Changes to
this project-authored game's APU code are game content, not changes to emulator
hardware implementation. No commercial game or emulator source is modified.

At native vblank the game copies its committed 64-byte packet to CPU RAM $0400.
The adapter already exposes this as read-only `cpu-ram` offset 1024. The magic
is AU21, version 1, packet size 64; the existing source frame is bytes 6–7 and
commit bytes 62–63. Renderer observations never write the packet or game memory.

| Packet offset | Source-owned meaning |
|---|---|
| 8, 9 | Player source-pixel X and feet Y |
| 15 | Original menu-open flag |
| 19 | Horizontal source scroll in pixels |
| 23 | Boss health |
| 28 | Accepted damage counter, unsigned 8-bit wrap |
| 31 | Music ID: 1 title/menu; 2 level; 3 boss area; 4 victory |
| 32 | Accepted attack counter; ammo consumed, original attack started |
| 33 | Accepted jump counter; requires original grounded state |
| 34 | Start-button menu-toggle counter |
| 35 | Inventory acquisition counter; removal does not increment |
| 36–38 | Original APU driver's private state and music/effect clocks |

The original `UpdateAudio` routine selects title/menu while the menu is open,
victory when boss health is zero, boss-area music when player X is at least 128,
and level music otherwise. These exact source conditions establish the music
identity for this fixture only. Pulse 1 supplies original music; pulse 2 supplies
original effects. The emulator exposes their final mixed PCM, so these known
IDs/counters still do **not** enable native selective suppression.

Press Start or choose a menu item to enter the level. Move right into the boss
area, press A to jump and B to attack. The original game handles collisions and
victory. Open the inventory menu and acquire the authored signal key for pickup.
Replacement assets are original mathematical recordings under the project MIT
license. The bundled audio profile defaults to original audio; choose explicit
full replacement or overlay in the Audio remastering panel.
Run `ModernRetro3dRenderer --audio-demo`. Its authored ambience mappings follow
the verified music states and crossfade between original synthetic textures.
Texture names describe presentation choices, not physical acoustic simulation.

Attack, jump and damage positions use `(playerX - scrollX) / 128 - 1`
for screen pan and the source feet Y for vertical position. These are verified
packet fields; the presentation mapping never moves the original player or camera.
