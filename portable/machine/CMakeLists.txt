# Native session and platform services.
target_sources(empires_core PRIVATE keyboard.c waits.c archive_files.c session.c cclib.c)
if(WIN32)
  target_sources(empires_core PRIVATE sync_win32.c)
else()
  find_package(Threads REQUIRED)
  target_sources(empires_core PRIVATE sync_posix.c)
  target_link_libraries(empires_core PUBLIC Threads::Threads)
endif()
