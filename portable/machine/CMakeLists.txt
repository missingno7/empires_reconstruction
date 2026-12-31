# Standalone host and historical compatibility adapters.
target_sources(empires_core PRIVATE dos_compat.c sync_win32.c sha256.c clock.c
               keyboard.c keyboard_stubs.c startup.c present_barrier.c waits.c archive_files.c
               session.c)

# cclib.c (Turbo C 2.0 CC.LIB semantics: movmem/setmem,
# itoa/ltoa/ultoa) and dosio.c (save-slot file I/O + BIOS tick clock over
# stdio) -- see portable/include/cclib.h / dosio.h.
target_sources(empires_core PRIVATE cclib.c dosio.c)

# config.c: empires.json host configuration store (portable/include/config.h);
# platform-independent so tests and future in-game settings share it.
target_sources(empires_core PRIVATE config.c port_settings.c)
