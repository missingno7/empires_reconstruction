# Standalone host and historical compatibility adapters.
target_sources(empires_core PRIVATE dos_compat.c clock.c
               keyboard.c startup.c waits.c archive_files.c
               session.c)
if(WIN32)
  target_sources(empires_core PRIVATE sync_win32.c)
else()
  find_package(Threads REQUIRED)
  target_sources(empires_core PRIVATE sync_posix.c)
  target_link_libraries(empires_core PUBLIC Threads::Threads)
endif()

# cclib.c (Turbo C 2.0 CC.LIB semantics: movmem/setmem,
# itoa/ltoa/ultoa) and dosio.c (save-slot file I/O + BIOS tick clock over
# stdio) -- see portable/include/cclib.h / dosio.h.
target_sources(empires_core PRIVATE cclib.c dosio.c)
