# Ancient Empires

Play The Learning Company's Ancient Empires on Windows or Android. This native edition keeps the DOS game's rules, artwork and sound. Bring your own copy of the game.

## Start playing

1. Unzip the Windows package and run `empires_definitive.exe`. Choose the folder that contains `AE000.DAT` and `AE001.DAT`.
2. On Android, open the app and choose a ZIP or folder containing those two files.
3. Sign in or start a new player, then pick a cavern on the map.

Both archives are required. The package contains neither archive. The game stores your progress in its user data directory and keeps the original files read-only. On Windows, `--assets DIR` selects the files directly and `--saves DIR` selects a save folder.

## Controls

| Action | Keyboard | Touch |
| --- | --- | --- |
| Move or choose | Arrow keys | Floating stick or tap an entry |
| Jump | Up | Jump |
| Use the selected tool | Space | Use |
| Change tool | Enter in a chamber | Tap the HUD tool box |
| Pick up or place a puzzle piece | Enter | Tap or drag the piece |
| Rotate a held piece where allowed | F | Rotate |
| Go back | Esc | Android Back or the visible game action |
| Help, File, Options | F1, F2, F3 | Tap the menu bar |
| Options during play | F3, F10 or gamepad Start | Tap Options on the menu bar |
| Exit | File (F2), Exit and Save | Tap File, then Exit and Save |

Use the QWERTY keyboard on the name screen. Tap anywhere to continue a one-action message. Tap Yes or No when the game presents a choice. On Windows, the mouse uses the same targets.

Options has New User Messages, Music, Music Volume, Sound Effects, Sound Effects Volume, Interpolation and Integer Scaling. On Windows it also has Fullscreen and Touch Controls. In the volume dialogs, use Left and Right or tap the corresponding side of the percentage line. Enter keeps the value and Esc restores it.

To enable the F4 Debug menu for one launch, use `--debug`. Set `"debug": true` in the game's `settings.json` to enable it on subsequent launches.

## Optional packs

`--pack DIR` adds a presentation pack. Repeat it to apply layers in order. With no pack, the game uses the indexed artwork and the original sound stream. Interpolation starts enabled. Turn it off under F3 Options to see the original frame steps.

Use `--export-pack DIR` for a private reference export, `--check-pack DIR` to check a pack, and `--test-pack DIR` to generate independent test art and tones. Exported classic media comes from your original archives. Keep that export private.

## Source and verification

The native client uses Definitive Engine and SDL3. [Build instructions](docs/portable/build.md) and [architecture](docs/portable/architecture.md) describe the source. The historical Turbo C and TASM sources remain under `src`, `asm` and `include`. [Historical build notes](docs/current/grinder-instructions.md) describe the matching DOS build.

The repository also holds the byte-identical reconstruction of `AEPROG.EXE` that the native game grew from. [Its page](docs/reconstruction.md) explains the sources, the historical tools and the exact build.
