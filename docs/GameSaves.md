# Game Saves and Memory Cards

Game progress, remaster projects and emulator machine states are separate.
Use the original game's saving mechanism first. **Save Game Progress Now**
copies completed native save-memory to private files; it does not make the game
reach a save point. **Save Remaster Project** saves presentation authoring.
Quick States remain available only for separately qualified configurations.
N64 and retail/disc PS1 production machine states remain disabled.

Open **Game Saves and Memory Cards** from the console panel. The manager shows
the selected device's game/backend identity, native format, expected byte count,
profile, private path, known checkpoint timestamp, validation warnings and
backups. **Refresh Game Saves** updates this cached view. **Check private
storage** performs a directory write/flush probe and reports a read-only primary
file and available space separately. A passing probe cannot guarantee future IO.

The normal root is the application's user-data `saves` directory, outside source
and remaster packages. `--save-root PRIVATE_DIR` chooses another location;
`--no-saves` explicitly disables persistence. Existing SNES/N64 default paths
are preserved. Device declarations next to native files record the exact
game/backend/device and the native-provided expected size. They contain no game
memory. This permits inspection of unmounted files after a failed normal load, without
guessing the correct size from a damaged file. Missing declarations on older
saves are created by the shared store during normal configuration/loading.

**Back up selected progress** uses the owning backend's completed checkpoint
when mounted. Unload a cartridge game, or safely detach the selected PS1 card,
before import or restore. Replacement while unmounted preserves previous bytes as a
backup, including a bounded damaged primary. Normal loading never substitutes
a backup or reformats a corrupt card automatically.

**Export progress to new folder** creates an unchanged native save file and
`progress.json` with exact identity, byte count and payload checksum. The folder
is staged and published as a new directory; existing destinations are refused.
**Import verified progress folder** checks that record and payload before
acquiring the same device lease. An unlabelled raw import additionally requires
independent exact-game/device confirmation. Raw files generally have no embedded
game identity: size or checksum alone cannot establish gameplay compatibility.
Only the pinned raw PS1 card format is supported; arbitrary third-party formats
are not converted.

For PS1, pause after the game finishes saving, choose the card port and a private
profile, then explicitly create/attach or detach a card. `default` preserves the
per-game location. Other lowercase profile IDs keep separate private files.
Create refuses an existing profile; detach retains the file. The normal pinned
upstream constructor formats new cards. Active native card transfers are refused,
but an idle bus alone does not prove a game's entire save operation has finished.
The manager never resets the game or injects save contents into live memory.

Successful explicit PS1 card selections are stored privately for the exact game
or ordered game set. The next normal launch restores the selected card profiles
and attachments before the original game runs. A missing named card is reported;
it is not silently replaced with a blank one. Damaged or externally changed
selection settings are retained and refused. Controller assignments remain in
their separate private preference store. Use the library's launch report to
review these choices and their current limits.

Ordinary fixed cartridge progress is connected for the current bounded NES,
SMS, MD, SNES, GBA and N64 frontends, and SameBoy battery files. Support varies
by actual board/device. Dynamic GBA EEPROM persistence, GBA RTC connection and
mixed/character NES 2.0 nonvolatile layouts remain integration limits; the
emulator's native behavior is not repaired or replaced. Fixed Flash tests do not
certify every chip/protocol. See [the measured matrix](GameProgressCapabilities.md).

Private device files, backups, export records and controller preferences are
excluded from remaster packages and runtime releases, including recognized
private JSON renamed under a public path. Explicit exports remain private user
data; nothing is uploaded automatically. Namespace and transaction checks do
not authenticate a third party's claimed game identity or prove game-level
integrity. Original-game acceptance is recorded separately in the milestone
verification report and per-system capability matrix.
