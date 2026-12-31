# Ancient Empires native client handover

## Route evidence

The DOS reference runs the supplied AEPROG.EXE in DOSBox-X observation v3. It uses VGA selector 5, the PC speaker driver, a fixed cycle rate, a fixed BIOS clock, and seed 0. Start with the unmodified slot archive. Sign in as slot 9, choose Near East, dismiss the chamber prompts, walk, change tools, collect four artifacts, and choose Exit and Save. Start a new DOS process with the resulting archive. It enters node 0 at (24, 29) with energy 3.

Three DOS recordings produced the same event logs, timer writes and save payloads.

| Output | Fresh | Relaunch |
|---|---|---|
| Event count | 799 | 631 |
| Event log SHA-256 | `713ba585b01c8e79d64049150ea7098ecf5dbe29f3806fcd44e35ebe08052737` | `ffcf6e3dca9a102ce4a1ffa6c7489c1d4c928ea749be3c294340379e67b7a417` |
| Timer writes SHA-256 | `71acc36ce83eb873b0a469fb0221b55f788fbd9eaeee51ec9adb25e28992f348` | `2934317dfdd2af8e46d37fe0c472c5e6b370d5ef8d56d8f1fd08f86e29afc181` |

| Original save payload | SHA-256 |
|---|---|
| AE000 record 61 | `42e6be046f3c946316e1d4c97f680e7b6e75c53caa5a86cb17d9d1041a8a697b` |
| AE000 record 62 | `57dcd041daaae3e0d9f6dc37b6fb4f1354f877b9ed0cfb60be2eb890c88ba280` |

On the core, the 12 fresh and seven resumed consumed key codes agree in order. All eight RNG return values agree after the same seed. The first 301 VGA box publications agree in visible indices, palette, and rows 184â€“383. Both saved record payloads agree byte for byte. The portable relaunch used those DOS payloads as its overlays.

The strict gate fails at the first palette publication. DOS reports tick 2 and the manual core reports tick 0. DOS IRQ0 runs through boot I/O and drawing. The manual clock advances only at waits and polls. The first VGA box is at tick 97 in DOS and tick 0 in the core. Publication 302 diverges during the sign-in loop after the DOS input arrives on a different animation phase. At Exit and Save, the DOS cursor is at (196, 112) and the core cursor is at (200, 112). Equal save bytes reflect node-level persistence.

The nine legacy RGB manifests pass with the replay-idle fix. The intro shortcut now peeks at the FIFO without incrementing the empty-read counter. The scripted input harness uses that counter to tell when the game is asking for a key. The nine expected hash lists retain their previous contents.

The flashlight experiment fired the beam without reaching a reflector. The picture-dependent collision result remains open. The puzzle, energy exhaustion, later chambers, and the round ending still need original recordings.

## Evidence format and commands

The recorder writes its assets, schedule, DOSBox-X dumps, timer writes and normalized JSON Lines to a new ignored `build-portable*` directory. Each row has an event kind, per-kind ordinal, emulated time, DOS tick, and rule values. Image references are SHA-256 digests of row-major 320 Ă— 200 indices, the 320 Ă— 200 region that starts at row 184, and a 768-byte RGB6 DAC block. The archive comparison uses the 270-byte payloads of records 61 and 62. Record headers remain in the original archive. DOS source and code sites include `src/VIDEO.C:38`, `src/KEYBOARD.C:70`, `src/TIMER.C:62`, `src/GAME.C:579`, `src/HITTEST.C:230`, and `src/SLOTS.C:32`.

The headless comparator links the existing C17 archive with MinGW link wrappers. It uses the DOS scan transitions and their ticks, and accepts a fixed BIOS seed. It compares all instrumented common events in order and reports the first exact field difference. The portable RNG state in this projection is derived from the supplied seed and call count. The returned RNG values come from the core. Cue capture covers wrapped request call sites. Remaining coverage includes drain consumption on the core and internal sound-driver calls.

```powershell
python portable/tests/dos_route/record_dos_route.py build-portable-reference

# These are the libraries from an offline MinGW CMake build.
$build = 'build-portable-minGW'
$wrap = @('gfx_box', 'video_load_palette', 'keyboard_read_blocking_hotkeys',
          'dosio_bios_ticks', 'cc_srand', 'cc_rand', 'stream_control_block_arm',
          'slot_table_save') | ForEach-Object { '-Wl,--wrap=' + $_ }
gcc -std=c17 -O2 -Iportable/include -Iportable/generated `
    portable/tests/dos_route/observe_core.c @wrap `
    "$build/portable/libempires_core.a" "$build/libnuked_opl3.a" `
    -o "$build/observe_core.exe"
python portable/tests/dos_route/compare_route.py build-portable-reference `
    "$build/observe_core.exe" build-portable-comparison
```

Compare returns 1 for the current route differences and retains both traces and a JSON report.

## Rules and machine boundary

The game owns campaign and chamber progression, slot fields and encoding, movement, collision classifications, energy, artifact pickup and puzzle dealing, Turbo C random order, the HUD and menu flow, and logical sound requests. The slot table is in `portable/game/slots.c`, the archive transport is in `portable/resource/archive.c`, and the random compatibility path is in `portable/compat/cclib.c`. Much of this state remains in generated globals.

The machine supplies elapsed ticks, actions when the game asks, file operations, indexed presentation, and audio output. The current core still contains manual and threaded clock service, a BIOS-shaped FIFO, Win32 synchronization, DOS I/O compatibility, a draw surface, and the sound driver. The host can already publish an indexed frame and DAC. The VGA background rows are also gameplay inputs for the beam, and the board record and shadow bitmap feed movement collision.

The next client boundary needs an instance, explicit waits with logical deadlines, contextual action requests, cue requests with completion, and original slot bytes with storage results. It also needs completed indexed publications. Later semantic text should carry the resolved string, role, position, layout, colour, and reveal before rasterization. Keep the beamâ€™s collision surface authoritative until a game-owned material plane gives equal indexed samples and outcomes. Run the exact route comparison after each extraction.
