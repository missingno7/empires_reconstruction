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

The original Near East run reaches the solved puzzle with all twelve pieces in the solution and cue 27. The core matches all 886 indexed publications, 283 reads, five drains, 12 RNG calls, and 49 cue requests through that checkpoint. The first strict difference is an IRQ sample of the work rows during the transition into the puzzle.

The original Egypt run reaches node 8 and starts its first chamber at (20, 88). The core matches all 625 indexed publications and the input reads and cue requests. The first strict difference is an IRQ sample of the visible buffer. Both segment comparisons report failures for these samples.

The longer Egypt reflector route matches all 1,002 completed VGA publications and all 16 sampled indices and collision results. The beam reads index 0x86 at (270, 108) and (266, 100). Both produce reflector result 2. This run retains the Egypt IRQ difference. The original IRQ sample has 59 pixels different from the preceding publication and 94 from the following publication.

| DOS segment | Event log SHA-256 | Clock SHA-256 |
|---|---|---|
| Near East puzzle solved | `ae5bc4007219212eb93bcf98865620fab63354e9b0300f088b4ee2508dda8e6e` | `a838b1a9b35b09480ec8d5e683d326c867d4a8064cc88643623a6f37a37066b7` |
| Egypt first chamber | `d67a663b5d711beabd3f9f8035657f72f51726ed61a832ac43c7b6a1858b9115` | `77e211cb939a4644c07e6d950f93a45c4feecb905e0534cc102700253e56d313` |
| Egypt reflector | `622f11b5a19721af47239a1473825836dd8eac058f9b9c2ad341ca80e95c29bc` | `a882e5e94950d096b3128cd33ab7ae1fac7ebe3cea5b45f6b1b70ae88fef3b22` |

Use `record_extra.py puzzle OUT`, `record_extra.py egypt OUT`, or `record_extra.py reflector OUT` and compare the reported segment with `compare_route.py SEGMENT OBSERVER OUTPUT --segment --clock`. The puzzle recorder derives the move list from its original DOS deal.

`record_extra.py energy OUT` follows that puzzle solution, crosses the hazard after each hit, and dismisses the low-energy hint. DOS reaches energy 0 in node 0 at tick 19122 and enters the map with energy 4 at tick 21302. This original-only probe records milestones. Its event log SHA-256 is `b134d70dc32dec2ddc5cecf4f1028e0796ed4eb5c71898e0a704dfffe6f94072` and its timer writes SHA-256 is `b53cd429aebb7dd16590ff167c1034ac76d5f203ac5e4603bb3578518f682595`. The core comparison of this energy route and progression through a round ending remain open.

## Rules and machine boundary

The game owns campaign and chamber progression, slot fields and encoding, movement and collision, energy, artifact pickup and puzzle dealing, random order, HUD and menu flow, and cue selection. Much of that state still lives in generated globals.

The turn loop now asks for held actions at its decision sites. A clock client can service the explicit wait deadline. Storage clients can supply and accept original record payloads through `resource_save_storage`. The client confirms storage before the archive's in-memory payload changes. The observer can use memory storage within the core and write the resulting capture files at shutdown. The cue observer sees both game and internal driver requests.

The engine boundary still needs game instances, contextual input throughout the menus and later chambers, cue completion, and one home for the remaining compatibility code. The VGA background rows, board records, and shadow bitmap still feed gameplay. The Egypt reflector gives an exact material-plane test for the observed playfield range. A game-owned material plane still needs equality checks at every covered read. Keep semantic text as resolved strings with role, layout, colour, and reveal before rasterization.
