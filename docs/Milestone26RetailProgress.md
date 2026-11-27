# Milestone 26 retail progress qualification

Only the existing locally authorized Super Metroid, Super Mario 64 and Ocarina
of Time revisions were retested. Exact media hashes, firmware identities,
recipes, raw saves, native captures and process logs remain private. No ROM,
firmware, game memory, emulator implementation or dependency revision was changed.
No emulator state was saved or loaded.

`retail-progress-01.private.json` records six configurations (three titles,
observation enabled/disabled), twelve cold processes and no native file/transaction
test failure. The original input recipes were preserved. Each second process
imports the first process's native save bytes before CPU execution and continues
the original game normally. Matching file digests are file integrity evidence,
not by themselves gameplay acceptance.

| Existing case | File evidence | Actual private native image inspection | Qualification |
|---|---|---|---|
| Super Metroid, ordinary 8-KiB SRAM | Original game changes file; next process imports exact bytes; save/checkpoint/reopen checks pass | A later bounded normal-Start menu inspection shows all three SAMUS DATA slots as NO DATA. The write recipe is still in introductory story and never reaches a real game save point | File integration verified; meaningful retail saved-game acceptance unverified. No loader/core failure established |
| Super Mario 64, 512-byte EEPROM | Original game initializes/changes file; next process imports exact bytes; checkpoints pass | Fresh file menu shows all NEW. The write recipe reaches the introductory Lakitu scene, not a star/progress save | EEPROM file integration verified; meaningful star/progress acceptance unverified. No loader/core failure established |
| Ocarina of Time, 32-KiB SRAM | Original game changes file; next process imports exact bytes; checkpoints pass | Fresh file menu displays File 1 named AAA, with observation enabled and disabled | Bounded name/file creation accepted by the original game after restart. Quest progression and complete game save semantics remain unverified |

The Super Metroid menu follow-up used a new private copy of the validated save,
preserving the original evidence. Native images at normal steps 2,200, 2,340 and
2,540 distinguish a title-screen observation from the actual file menu. Nothing
was injected into the game or used to fabricate progress.

Separate original homebrew provides stronger protocol acceptance within its
claimed scope: `snes-progress-01.private.json` passes four processes for an
ordinary LoROM/8-KiB SRAM cartridge, normal local SPC IPL, three native
button-generated saves, fresh-game readback and visible progress. The six fixed
NES/SMS/MD/GBA fixtures pass 24 processes. These tests do not qualify every retail
board, mapper, chip or accessory. N64 Flash remains host-IO/metadata coverage,
without genuine game-generated Flash progress qualification.

N64 production machine states remain disabled. Cartridge SRAM/EEPROM persistence
does not relax that restriction. Retail PS1 states remain disabled as well.
Next qualification should reach an ordinary real save point in each existing
unqualified case, using original controls and separately retained evidence;
adding titles or changing emulator behavior is not necessary to make these
limits explicit.
