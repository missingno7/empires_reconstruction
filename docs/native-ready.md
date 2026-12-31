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

A run owns the campaign, slots, board records and actors, player, HUD, dialog layout, active menu, font sheets and metrics, random stream, puzzle, beam, cue driver, OPL bookkeeping, indexed surfaces and DAT cache. Each hosted session binds its own run to its worker. Static tables hold authored resources and instructions. The standalone observer uses the default run. The F4 fixture keeps its compatibility storage.

Horizontal and vertical probes OR bytes from the active room?s tile table. The historical `vram` name in `shadow_bitmap_hit_test` refers to that table. Ordinary VGA chambers build their beam material from animated tiles, mapping the authored indices `83`, `86` and `8A` to the three reflector effects. The special chapter ending builds the same material from its DAT backdrop and the sprites installed into its working layers. The resource test compares the 304 ? 144 starting plane against the classic draw. The nine DOS recordings never enter that chapter. The route observer compares each regular VGA beam read and scans the complete playfield during checked turns. Other selectors continue to derive hits from packed tile nibbles.

### Hosted sessions

The public C API is `portable/include/empires_session.h`. A session starts with the asset directory, BIOS seed and optional slot payloads. Its worker keeps the original blocking C call stack. A mutex and condition variable transfer control at named waits. The host supplies absolute PIT ticks and action batches. The worker parks again at the next handoff. The hosted run has no real-time clock, audio device or presentation thread. The standalone test observer supplies the original clock boundaries separately.

- A deadline waits for its target tick. The title animation can also wake on input. A modal poll wakes for a queued key or its deadline, including keys already buffered when the poll starts. The keyboard adapter translates host actions to the original play and menu decisions.
- A content request identifies a DAT record. The local decoder publishes readiness with its decoded length. The host can advance time while the request is pending.
- A cue request is published before the driver's priority check. A cue wait wakes when advancing the driver completes the active stream. The standalone PCM path sits downstream of these decisions.
- Each handoff exposes the latest 320 ? 200 indices, the 256 RGB6 palette entries and ordered text and cue events. Views expire on the next advance or destruction. Text runs carry the original glyph bytes, role, top left, width, height, ink, font and revealed prefix. The classic renderer still draws cursor and placeholder pixels. The glyph-to-Unicode mapping remains a client job.
- Both slot tables are original 270-byte payloads. Import them before boot and copy written payloads out while the worker is parked or finished. The DAT is opened read-only. The client persists separate `.rec` files.
- Destroying a session signals its parked worker. The worker releases run allocations, archive images, indexed work rows and input synchronization, then ends on its own thread. The original rule flow retains its own game re-entry jumps.

### Verification

The coordinator's `build/verify-empires.sh` uses the nine ignored `build-portable-round3` captures. Run those comparisons through `observe_core` on MinGW. The observer remains a separate build, with its DOS interrupt and off-screen capture probes outside the player's program. Use a clean build directory with local SDL3 and Nuked-OPL3 packages. Limit the coordinator's jobs to the machine budget when invoking its commands.

The headless client uses the public session API. Its tape starts with `seed last_tick`; subsequent rows contain `tick scan ascii`. Optional `TAPE.61` and `TAPE.62` supply original payloads. `--save-out PREFIX` exports written payloads to the same naming scheme. The comparison script converts the two original input logs, compares the full handoff digests singly and interleaved by tick, checks both exported bytes against DOS, and restarts in a new session from the exported bytes. The round tape exercises cancellation at a cue wait. Native pacing and exact DOS service-boundary replay are separate checks.

```powershell
python portable/tests/dos_route/compare_sessions.py `
    build-portable-mingw/portable/empires_headless.exe assets `
    build-portable-round3 build-portable-session-proof
```

## Client files and retained build

| Files | Destination and reason |
| --- | --- |
| `portable/game`, `portable/rules`, `portable/include/game_session.h` and the run state headers | Client rules and state. Preserve the nested control flow, the typed slot records, the original random order and the collision material. The built-in F4 debug commands can stay with standalone development. |
| `portable/content`, `portable/generated`, and their content headers | Client content. Retain the DAT record identities, classic decoding and authored tables. The generator and symbol inventory document the link to the historical storage. The raw DAT files stay in a local asset directory. |
| `portable/presentation`, `portable/include/game_text.h` | Client classic drawing and semantic text. The engine presents the indexed output. The text run metadata gives it logical bounds and reveal order. Tagged VGA draws provide classic sprite coverage and palette indices for the scene publisher. |
| `portable/include/empires_session.h`, `portable/machine/session.c`, `portable/machine/waits.c`, `portable/platform/headless/replay.c` | The client boundary and a working example. Preserve the worker handoff and original timing decisions. The shared engine can supply the thread primitives, tick budget, actions and persistence through this boundary. |
| `portable/machine/clock.c`, `sync_win32.c`, `sync_posix.c`, `keyboard.c`, `startup.c`, `archive_files.c`, `dosio.c`, `dos_compat.c` | Session threads, key semantics, archive access and headless proof adapters. The client supplies live time and pacing. The standalone proof keeps the old manual clock cadence. |
| `portable/audio`, `portable/tests/reference` | Rules keep cue priority, timing and completion. The engine renders PCM. The old mixer builds only as a comparison reference. |
| `src`, `asm`, `include`, `recipes`, `layout`, the historical build tools, and `portable/tests/dos_route` | Keep the historical build and differential tooling here. Commit formats and hashes. Keep original assets, pictures and raw captures in ignored storage. |

## Definitive Engine client

`portable/client` builds `empires_definitive` by default. Use `-DDEF_ENGINE=PATH` with a local checkout at `80a1ab61580cfb6b0a69a80738216b5f578c14f7`. The fallback uses the pinned codeload archive. Point `--assets` at the local DAT directory. The MinGW DOS observer is a separate target.

- The client includes `empires_session.h` for game access. The engine converts elapsed time to absolute PIT ticks. The session runs through its next handoffs, returns indexed pixels and RGB6, and publishes waits, text and cue events. The client presents the classic 320 × 200 picture with nearest filtering.
- F10, gamepad Start and touch Settings on the title open the engine menu. Android Back opens it at the title and sends Esc during play. The game's F3 menu controls original gameplay options. The overlay holds volume, fullscreen, integer scaling, touch and Smooth motion. The engine pauses the tick budget for loss of focus, suspension, the overlay and the Pause key.
- The run publishes its screen and active targets. Tap menu tabs, entries, map caverns, slots, dialog buttons and puzzle cells on the picture. The mouse uses the same targets. Single-action dialogs accept a tap anywhere. Yes and No have expanded hit areas. The 320 × 200 picture uses one scale across contexts except name entry, which makes room below for QWERTY. The chamber puts circular Jump and Use in the right gutter or above the HUD. The stick plants at contact. The HUD tool box changes tools. The puzzle accepts taps and drags and offers Rotate while holding a piece in games that rotate pieces.
- Requests, priority, streams and completion stay in the session. The client translates ordered OPL writes, PIT divisors and gate changes into 48 kHz mono PCM through `def::SoundStream`. Playback uses the engine output queue. The original host's sample positions, OPL channel and quantization carry over. Tandy and PC-speaker output retain the previous host's shared square-wave approximation.
- Text publishes `def::SceneText` with UTF-8, role, the font's glyph IDs, palette index, logical bounds and revealed UTF-8 byte count. Two-glyph keycaps become one label. Unidentified special glyphs use the Unicode replacement character. The picture keeps its classic glyphs.
- New settings live in the engine's user preferences directory. On first run the client imports the old host's volume, fullscreen, scaling and path settings. `--config` identifies an old settings file elsewhere. Old `.rec` saves are copied into the user `saves` directory or the directory supplied by `--saves`. Each 270-byte record is replaced atomically. The DAT stays read-only.

The nine older manifests use `probe_empires_manifest` with their original scripts, manual-clock cadence and expected PPM hashes. That probe is headless. The session runner uses the engine SHA-256 implementation with a bounded digest chain for its diagnostic digest. DOS snapshot and save hashes still use one-shot SHA-256 on the original byte ranges.

`portable/rules/game_scene.c` publishes native scene records at the existing frame boundaries. Authored actor slots, board platform slots, puzzle piece kinds and board hit-table IDs supply identities. The scene epoch changes across chamber and title resets. The game records painter order, asset keys, frame phases and sprite masks. The client converts the records into a `def::SceneSnapshot`. A placed cue supplies a slot, and `def::SoundEmitter` resolves a position from the current or prior publication. The original PCM mix stays centered.

Smooth motion defaults to On, as it did in the old SDL host. The engine samples the explorer, intro sprite, actors and platforms between published positions. The flashlight reveals eight points of its trail in game order. The client composites sampled classic coverage into a separate picture. Disabling Smooth motion presents the session indices directly. `client_scene` checks motion, coverage, cue identity, beam reveal and cuts. `client_touch` checks that the sampled picture changes while playing the chamber. `test_port_debug` still checks the F4 commands, catalog and layout in its fixture.

`android/package.json` describes the `org.ancientempires.definitive.debug` test APK. The engine picker accepts a ZIP or folder containing the two matching DAT files. The package contains the client, engine libraries and notices. Build with the engine's `tools/package.py apk android/package.json` and local `--sdk` and `--sdl` paths. Leave installation to the coordinator.

Overkill locks the importer to landscape, which this client now does. Dave avoids requesting the Android keyboard, and Overkill never starts text input. Ancient Empires had started SDL text input even though the game draws its own keyboard. The Android client now skips that request on devices with a system keyboard. On Android 8.1 the shared activity also sets `LAYOUT_STABLE`, which retains system-bar insets across visibility changes. The client reapplies immersive flags without it after start, resume and focus, and sets the window background and bars to black. The original Samsung import transition still needs a device check.

To compare engine-client pictures and PCM, run the following against the unchanged DOS captures. The seven named pairs in `gallery` put DOS on the left. The picture check compares all 64,000 indices and all 768 DAC bytes. The PCM check feeds the same ordered writes to the SDL host's mixer and `def::SoundStream` and checks each sample. `client_touch` drives the same SDL finger-event path used on a touchscreen and captures its stages in the build tree. `client_storage` checks import, replacement and rereading of both payloads.

```powershell
python portable/tests/dos_route/compare_client.py `
    build-portable-round7-proof-mingw/portable/tests/probe_empires_client.exe assets `
    build-portable-round3 build-portable-client-proof
```

`client_touch` captures title, sign-in, name entry, map, tutorial dialog, chamber, game menu, Settings and Exit and Save at 1920 × 1200 and 2400 × 1080. Run `probe_empires_touch ASSETS CAPTURE_DIR build-portable-client-proof/puzzle/actions.txt` to capture both puzzle views and check drag pickup and placement through SDL finger events.
