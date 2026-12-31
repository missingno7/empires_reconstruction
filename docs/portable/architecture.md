# Native architecture

The Windows and Android client uses Definitive Engine for the devices and presentation. The historical DOS build and independent DOS recordings are the reference. The portable game stays in this repository.

## Session boundary

The public C API lives in `portable/include/empires_session.h`. An instance owns its campaign, slots, actors, player, puzzle, random numbers, sound sequencer, archives and indexed surfaces. The original blocking loops run on its worker. Named waits transfer control to the client and the client supplies ticks and actions. The worker and client take turns. Closing a session releases its waits and storage.

The rules keep original ordering, timing and collision. The chamber probes read the room table. Beam collision reads the game-owned material derived from the animated tiles. Save imports and exports use the two original 270-byte payloads. Audio cues and completion belong to the game sequencer. The host turns its ordered writes into PCM.

Each publication carries the 320 ? 200 indices, a 256-entry RGB6 palette, a screen context and target rectangles. Tagged sprite draws carry object identities, animation phases and a chamber epoch. Text runs carry the original glyph IDs, role, origin, ink, bounds and revealed prefix. Positions, effects and replacement art live downstream of the rules.

## Client

| File | Work |
| --- | --- |
| `main.cpp` | Starts the shared runtime and dispatches play or pack commands. |
| `options.cpp`, `startup.cpp`, `storage.cpp` | Engine argument parsing, original archive admission, folder choice, preferences and save migration. |
| `host.cpp`, `host_menu.cpp` | Turns the engine clock and lifecycle into advances. Supplies the game settings rows. Android uses the device's fullscreen and touch policy. |
| `targets.cpp`, `touch_layout.cpp` | Maps native targets to player input. Places the stick, buttons, keyboard and drawing rectangle using the shared geometry helpers. |
| `session.cpp`, `scene.cpp`, `text.cpp` | Converts native publications into an engine picture, `SceneSnapshot`, `SceneText` and positioned cue information. |
| `audio.cpp`, `packs.cpp` | Uses the shared stream mixer and pack catalog, checker and exporter. |

Dave and Overkill use the same SDL runtime, pacing, lifecycle and device helpers. Across the games, the shared pieces also cover frame projection, input edges, pad discovery, touch geometry, virtual grids, the settings menu, settings files, atomic writes, PCM streams, PNG readback, pack validation and packaging. Ancient Empires keeps its archive candidates, save payloads, touch targets, original menus and cue priority. The comparative inventory is in the engine's `docs/duplicates.md`.

## Packs

The catalog decodes the original DAT records through the same loader used in play. It includes bitmap sheets, sprite poses, chamber and puzzle art, both fonts, and PCM from the original cue and music driver. Exporting is for a private local reference. The engine's generated test packs use generated art and tones.

Pack input is presentation-only. When requested, the indexed VGA presenter tracks which asset and texel last wrote each published pixel. Copies and mirrored copies carry that identity. Unsupported raster operations fall back to classic pixels. The pack client samples a matching image from the shared layer stack and keeps the authored coverage. The classic renderer owns transparent cutouts, palette effects and the collision surfaces. The packed raster uses the original 320 ? 200 positions. With replacement pixels on a frame, Smooth motion uses the authored frame position for that publication.

The host selects replacement sounds from the active driver request and track on a handoff. The original sequencer keeps timing and priority. Its synth continues advancing while a replacement occupies the music or effect stream. A longer sample ends when the request ends. A shorter one goes quiet. The export captures one authored pass with a duration below the shared WAV limit.

Use `DEF_PACK_USAGE` to write the engine's declaration and submission counts. The replay probe supports `EMPIRES_PACK_PROBE` and checks faithful playback or generated replacements when `EMPIRES_PACK_CHANGED` is set. Visual and audio replacement are compared while the raw DOS picture, input tape and save protocol remain unchanged.

## Platform and proof

`portable/machine/session.c` owns the native worker handoff. `waits.c` publishes waits and `keyboard.c` delivers actions at the original read points. `archive_files.c` opens local archives and save payloads. `sync_win32.c` and `sync_posix.c` implement the required platform synchronization. `cclib.c` supplies the memory and number conversions the rules still call.

The client supplies platform setting values and ranges at session creation. The game builds F3 and publishes preview, keep and revert events at the original input waits. The client applies the events and stores committed values. A session with no host settings uses the original three rows. F4 is opt-in and its commands belong to the run.

The standalone clock, BIOS seed, video defaults and trace markers live in `portable/tests/reference` and build only for the DOS observer and historical replay fixtures. F4 commands are fixture-only. The separate historical DOS build uses its original sources and tools.

Use separate clean MinGW and MSVC folders. Run CTest, the nine MinGW DOS comparisons and the interleaved Near East and Egypt sessions. The graphics test samples the actual SDL touch path. Local assets, exported reference packs, DOS captures and screenshots belong in ignored build directories. The desktop ZIP and APK come from the engine packager and carry no original DAT files. See [native readiness](../native-ready.md) for proof commands and the archive and session boundaries.
