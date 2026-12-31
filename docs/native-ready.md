# Ancient Empires native client handover

## Exact DOS route

The pinned AEPROG.EXE runs in DOSBox-X observation v3 with VGA selector 5, the PC speaker driver, fixed CPU cycles, and BIOS seed 0. Sign in as slot 9, choose Near East, dismiss the chamber prompts, walk, change tools, collect four artifacts, and choose Exit and Save. DOS saves at (196, 112) and relaunches into node 0 at (24, 29) with energy 3.

The clock-driven core matches 789 fresh and 627 resumed observations in order. This includes all 1,233 VGA box publications, their palettes and collision rows, 120 IRQ samples, 19 consumed keys, eight RNG returns, 29 cue requests, and both archive payloads. Publication 302 and both save calls agree. The first run's save and the relaunch pass with both file overlays and the save-byte interface.

| DOS evidence | Fresh | Relaunch |
|---|---|---|
| Event log SHA-256 | `713ba585b01c8e79d64049150ea7098ecf5dbe29f3806fcd44e35ebe08052737` | `ffcf6e3dca9a102ce4a1ffa6c7489c1d4c928ea749be3c294340379e67b7a417` |
| Timer writes SHA-256 | `71acc36ce83eb873b0a469fb0221b55f788fbd9eaeee51ec9adb25e28992f348` | `2934317dfdd2af8e46d37fe0c472c5e6b370d5ef8d56d8f1fd08f86e29afc181` |
| Clock and action boundaries SHA-256 | `95380d8b3a86f5aea2eec5a9e78b66ab45d9d74544d398ccaeea9621518c1503` | `5ef85efcabe4b9eb3ddbcfe7c2ee73907ec95dc5025ad901095e1a2f68491f61` |

| Saved payload | SHA-256 |
|---|---|
| AE000 record 61 | `42e6be046f3c946316e1d4c97f680e7b6e75c53caa5a86cb17d9d1041a8a697b` |
| AE000 record 62 | `57dcd041daaae3e0d9f6dc37b6fb4f1354f877b9ed0cfb60be2eb890c88ba280` |

## Clock and pace

The PIT runs while DOS loads, decodes, and draws. Clock replay supplies the elapsed ticks at the original service boundaries. The core still applies the IRQ scans, computes the deadlines, reads the FIFO, checks held actions, advances RNG, makes cues, and draws. Empty BIOS busy polls are coalesced. The recording includes blocking input entry and return, ready polls, held action reads in the chamber, and both ends of timer waits. The bridge checks the kind and order of each boundary, the loaded record and decoded size, the held action, and the intro target tick. The C17 VGA code is already available at boot. DOS's pre-palette overlay load is measured as boot work.

| Original work or wait | Measured pace on this profile |
|---|---|
| Boot and first drawing | Palette at tick 2. First box at tick 97. No programmed wait before that box. |
| Map preparation | Map begins at tick 5115. First map box at 5191. Archive I/O and drawing govern that interval. |
| Sign-in and chamber reveals | Each run has 80 nine-tick animation passes. Work consumes 0–3 ticks and the remaining wait is 6–9 ticks. |
| Sign-in idle animation | Each animation re-arms a 23-tick deadline. A ready key can break the wait. |
| Fresh chamber turns | 69 complete 24-tick waits. The work consumes 0–1 ticks and 23–24 ticks remain at the wait. The resumed chamber has 62 complete waits with 24 ticks remaining. |
| Fixed delays | The observed waits of 1, 14 and 237 ticks complete at their expected tick. |

Use the authored deadlines for pacing. Loading and unpaced draws put work on the critical path. Their measured DOS durations describe this reference machine and are replay inputs. The native client should let actual work take its own time.

Before aligning the clock, the core reached publication 302 at a different phase of sign-in. For the last walk, DOS processes Right release after the frame is armed and before reading Right. Sampling at publication made the release one decision too late and saved from x=200. The action boundary restores x=196. An Enter release during map record 26 loading also arrived before the DOS work surface changed. The archive completion boundary aligns that IRQ sample.

## Reproduce

Build the MinGW test target using the project's offline portable configuration. The original executable, archives, DOSBox-X build, schedules, and dumps stay local. The recorder writes into an ignored `build-portable*` directory. Its JSON Lines carry original time, ticks, event order and game values. The separate `pace.json` lists each measured wait and record load in emulated time. Pictures are hashed as 320 × 200 indices, the 320 × 200 region beginning at row 184, and a 768-byte RGB6 DAC. The two saves are 270-byte record payloads.

Round 3 used a fresh MinGW Release directory with `EMPIRES_FETCH_SDL3=OFF` and `FETCHCONTENT_FULLY_DISCONNECTED=ON`. CMake used the installed SDL3 package and a local `FETCHCONTENT_SOURCE_DIR_NUKED_OPL3`. The application linked the repository's `dbghelp` dependency and the build passed all 34 tests.

Round 4 used clean offline Release builds with MinGW GCC 12.2 and MSVC 19.44. The MSVC build used the local SDL3 3.4.16 headers and the cached x64 MSVC SDL3 import library and DLL. Both passed 34 tests with zero compiler warnings. The MinGW observer replayed the saved route suite, including both file and byte save providers, with zero differences.

```powershell
cmake --build build-portable-mingw --target observe_core --parallel 3
python portable/tests/dos_route/record_dos_route.py build-portable-reference --clock
$observer = 'build-portable-mingw/portable/tests/observe_core.exe'
python portable/tests/dos_route/compare_route.py build-portable-reference `
    $observer build-portable-comparison --clock
python portable/tests/dos_route/compare_route.py build-portable-reference `
    $observer build-portable-byte-comparison --clock --memory-saves
```

The comparator converts original BIOS words to the game's key code for blocking reads. For drained keys it compares the raw words. RNG state and return values come from the core. The first route has no consumed drain entries. The compared cue stream includes the driver's internal repeat requests. It covers request arguments and ticks.

## Additional routes

| Route | Matched observations | Completed VGA boxes |
|---|---:|---:|
| Near East puzzle, exhaustion and return to the map | 3,223 | 1,612 |
| Egypt first chamber, node 8 | 735 | 625 |
| Egypt reflector | 1,250 | 1,002 |
| Near East rejected round ending, node 1 back to node 0 | 2,400 | 1,287 |
| Near East winning round ending, node 1 to node 2, with board probes | 3,097 | 1,385 |

Near East places all twelve pieces in the solution and requests cue 27. The original reaches energy 0 in node 0 at (176, 112) and tick 19122. It returns to the map with energy 4 at tick 21302. Egypt starts node 8 at (20, 88). The beam samples index `0x86` at (270, 108) and (266, 100). Both yield reflector result 2. The comparison covers all 16 beam samples and results.

Both round routes solve the puzzle and take the exit from the first chamber. The rejected route makes two choices at (252, 112) in node 1. Cue 9 completes at ticks 18165 and 18945. The game returns to node 0 with energy 4. The winning route climbs to the top panel and selects it at (252, 16) at tick 18644. It reaches turn entry in node 2 at tick 19104 with energy 4. The round setup resets the two fields in the executable's store order at `9BB3`, `9BB6`, `9BB9`.

IRQ context gives the interrupted `CS:IP` and registers. Egypt IRQ 64 arrives at VGA `0417`, inside a copy to `A000:7547`. The observer builds the visible prefix from core pixels up to that address. Puzzle IRQ 153 arrives at `08B3` during the background bitmap decode into rows 16–159. The observer samples before the subsequent copy into the work rows. The energy and round routes also interrupt clipped sprite copies and a box at a completed row. The observer uses the recorded destination and the remaining dimensions. A wait entered after its deadline completes at its entry tick. Random calls get their own clock boundary and still compute the value in the core.

| DOS segment | Event log SHA-256 | Clock SHA-256 |
|---|---|---|
| Near East puzzle and exhaustion | `a921e75e2facd98db1d5828f4a81cdfeae71f2d6a07658820c813d4fee720dc6` | `8c69d0be9ee998aed552edb10244bf0d151a57d5672f6a94880d5eb75612c6ca` |
| Egypt first chamber | `1001eb2f92c797116d61a205ee76fbac2b9422630574552db569fef61a18feba` | `77e211cb939a4644c07e6d950f93a45c4feecb905e0534cc102700253e56d313` |
| Egypt reflector | `005517c8ce1ba9cd89fc3e41bd010656d700436967fb589d8fe3e35488f0aa2b` | `a882e5e94950d096b3128cd33ab7ae1fac7ebe3cea5b45f6b1b70ae88fef3b22` |
| Near East rejected round ending | `19217e3c08bd3de8f16d6a445ef88730ac483a8bfd3cf842214b90c8a2258b06` | `c66fa54f635c8b4e109b8b86504ad3e776d1087becfd388bec18f345e7218135` |

Use `record_extra.py puzzle OUT`, `record_extra.py egypt OUT`, `record_extra.py reflector OUT`, `record_extra.py energy OUT --clock`, `record_extra.py round OUT`, or `record_extra.py round-win OUT`. Compare the reported segment with `compare_route.py SEGMENT OBSERVER OUTPUT --segment --clock`. The puzzle, energy and round recorders derive their move list from an original DOS deal. `--deal PATH` reuses a saved original deal capture. To reproduce the IRQ matches, capture a new trace with the interrupted instruction metadata.

Add `--material` to a clock recording to record the horizontal and vertical board probes. The DOS hooks at `1F85` and `2001` capture the start address, byte count and pre-read data. Replay compares the tick, offset from the board record storage, stride and byte values in order. Tracing exposed an extra board probe the port performed to format a debug message. Removing it restores the original sequence of reads.

| DOS route with board probes | Matched observations | Board probes | Event log SHA-256 |
|---|---:|---:|---|
| Near East save | 953 | 164 | `da79cb656a04ddc6e313d30887ab63a23c87befa0b0e0c77c277eedfc273a811` |
| Near East relaunch | 753 | 126 | `6728b6585932fffe9012736e902a07061e0b22ed74525ffbdf286709d67b845b` |
| Near East puzzle checkpoint | 1,950 | 192 | `ea10ac73ffae96ea27fd8095375d716533bc6aa24151ea61645e7b4d101548d7` |
| Near East puzzle and exhaustion | 3,909 | 686 | `ec3752a9930c9a305406a2137530bb95b98785ffbffbe08e71822220e072101f` |
| Egypt first chamber | 873 | 138 | `3c3d724a43e94dd6aa269bd0090f4ef6c37a994d313c76fa294fc8b880d66552` |
| Egypt reflector | 1,549 | 299 | `a353a8b4dd99971cbb392fd9b0fc7187ac65fe3858b2d40c209bbe5a1ea81f1b` |
| Near East rejected round ending | 2,908 | 508 | `dfa439de81b52f06d75ddd89193557d931b9b7c37267b3edcc18b34ece743652` |
| Near East winning round ending | 3,097 | 551 | `50754c7ddf73d960a8373f309d9b34e2a5c18dfa7ec1093fd1f283811d4edae0` |

The winning round's clock SHA-256 is `f3fdaf9867c9a64582c32601a46098d00aa62c2a2b6e6ba6344edce0cca3b897`.

## Rules and machine boundary

The game owns campaign and chamber progression, slot fields and encoding, movement and collision, energy, artifact pickup and puzzle dealing, random order, HUD and menu flow, and cue selection. `game_main` owns a `game_session` and passes it through the current blocking game flow. The RNG, puzzle grid and resources, round trial, and beam material are members. The round's artwork instructions are named, read-only records. Score panel coordinates travel as values. Campaign and slots, board records and actors, player, HUD, dialogs, menus, font metrics, sound, surfaces and DAT caches still have process-wide storage. The RNG test interleaves two streams. A test of two complete games still needs a resumable game loop and the remaining state migration.

The turn loop requests held actions at its decision sites. Many menus still request BIOS-shaped key codes. Save storage accepts and returns original record payloads through `resource_save_storage`. The archive updates the in-memory payload after the client confirms storage. The rules ask the audio driver to play a cue. The rejected-round rule waits on the active stream's completion. The driver owns priority, stream timing and backend events. Rules still call other historical sound services directly, including music selection and reset. The DOS test probes build into `empires_route_core`. The application's `empires_core` builds without them.

`game_wait_request` reports a deadline tick, a blocking action, an active cue, or a DAT record key before the standalone host services that operation. Content readiness carries the record key and decoded byte count. The DOS replay drives deadlines, cue completion and load timing through these host events. A host callback can pump the request synchronously. The current game loop still uses the C call stack to resume, and record decoding remains synchronous. Held actions enter through `input_action_held`. The FIFO and platform clock wait loops live under `portable/machine`.

Horizontal and vertical movement probes both OR bytes from the active `board_records` tile table. `vram` in the historical `shadow_bitmap_hit_test` is its alias. The board updates those bytes as terrain and moving platforms change.

Regular VGA chambers build the beam plane from animated tile placements and frame bytes. The authored palette entries `83`, `86` and `8A` specify the three reflector effects. Initial tiles preserve the material under their transparent nibbles. Frame updates restore the tile-sized area before stamping the new frame. VGA chamber rules now query this plane. The replay observer still samples logical work row `y + 184` at x and compares all 304 × 144 playfield positions per checked turn. The plane matched all 16 beam reads and all 1,089 whole-playfield probes across the distinct saved runs and route segments. The chapter-ending board at node 42 still uses the legacy VGA source. Other display modes already derive hits from packed tile nibbles in `gc0c4`.

`record_extra.py reflector OUT --material --beam-writers` captures the physical write address, last writer, caller and source coordinates for each beam sample. All 16 sources trace to the animated tile's final copy with return address `616F` and store at `056D`. The provenance log SHA-256 is `ace4a72215cae32d2d42f985a2b86e0cf7220be29088ad0e3465d8a47235fa1f`. The plane keeps authored material values separate from the picture used for presentation. Replacements still need separate acceptance checks.

Text runs are published before drawing through `game_text_set_sink`. They carry a role, game-space top left, width, line height, font, ink and a revealed glyph count. The bytes use the source font's glyph order. Slot entry publishes the typed prefix. The classic renderer also draws its underscore placeholders. Rasterized prompt panels remain images. Character mapping to UTF-8 needs separate verification.

## Engine client contract

- Publish indexed pictures and RGB6 palettes in order. Collect text runs with each publication and copy their borrowed bytes in the callback. Use logical pixel coordinates and the original font metrics for classic drawing.
- Ask for held actions at rule decisions and text or menu actions at blocking input requests. Advance actual clock time during loading and drawing. Wake on authored deadlines and completed input or sound requests.
- Publish cue requests in order. Report completion for the active stream, including when sound output is disabled. Preserve the driver's acceptance and replacement rules for overlapping cues.
- Ask the client to load or store the original two 270-byte slot payloads. Treat client confirmation as the write boundary. Keep each game's save client, RNG, surfaces and mutable rules state instance-local when the instance migration is complete.

## Client files and retained build

| Files | Destination and reason |
| --- | --- |
| `portable/rules/random.c`, `portable/rules/beam_material.c`, `portable/include/game_session.h` and the matching rule headers | Client rules and state. These implement the original random stream and the original tile material classes with explicit owners. |
| `portable/game` | Client rules after the remaining state and blocking flow move. Keep the rules, dialog flow, save-slot format and authored animation order. The OPL service calls and standalone options use the host's interfaces when the client replaces the old services. |
| `portable/content/decode.c`, the record indexing and decode logic in `portable/content/archive.c`, and the authored tables in `portable/generated` | Client content. Retain the DAT record identities and classic decoding. The archive cache, staging buffer and original-layout mutable state need instance owners. `portable/generated/symbols.json` remains an original layout reference. Preserve the explicit state fields and signatures when updating the historical generators. |
| `portable/presentation` and `portable/include/game_text.h` | Client's classic drawing and text publications for parity. The engine supplies the device, interpolation and pack selection. The game supplies its palette, indexed layers and text metrics. The legacy glyph mapping still needs a checked Unicode map. |
| `portable/machine` | Standalone host artifacts. `clock.c`, `sync_win32.c` and `present_barrier.c` pace and synchronize the current host. `waits.c`, `keyboard.c`, `keyboard_stubs.c` and `startup.c` bridge the blocking loop, BIOS input and boot selectors. `archive_files.c`, `dosio.c`, `dos_compat.c`, `config.c` and `port_settings.c` supply local filesystem and settings services. Formatting and hash helpers remain with the compatibility build while it uses them. |
| `portable/platform/sdl3` and the PCM, speaker and OPL output in `portable/audio` | Standalone application and reference audio output. Preserve acceptance, stream timing and completion in client-facing sound logic as the host takes over output. |
| `src`, `asm`, `include`, `recipes`, `layout`, the historical build tools, and `portable/tests/dos_route` | Keep here to build and verify the history. The DOS replay bridge and archived test fixtures are evidence for the classic output. Original DAT archives and raw captures stay in local ignored storage. |
