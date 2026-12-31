# Explicit build target for the DOS comparison. Recording the original
# requires local game data and an instrumented DOSBox-X.
if(MINGW)
  add_executable(observe_core EXCLUDE_FROM_ALL dos_route/observe_core.c)
  target_link_libraries(observe_core PRIVATE empires_core)
  foreach(entry IN ITEMS gfx_box video_load_palette
                        keyboard_read_blocking_hotkeys keyboard_poll_nonblocking
                        dosio_bios_ticks cc_srand cc_rand slot_table_save
                        timer_deadline_arm timer_deadline_wait timer_deadline_reached
                        timer_wait_ticks timer_poll_until input_action_held)
    target_link_options(observe_core PRIVATE "-Wl,--wrap=${entry}")
  endforeach()
endif()
