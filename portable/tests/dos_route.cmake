# Explicit build target for the DOS comparison. Recording the original
# requires local game data and an instrumented DOSBox-X.
if(MINGW)
  get_target_property(route_sources empires_core SOURCES)
  get_target_property(route_includes empires_core INCLUDE_DIRECTORIES)
  add_library(empires_route_core STATIC EXCLUDE_FROM_ALL ${route_sources} ${legacy_machine})
  target_include_directories(empires_route_core PUBLIC ${route_includes})
  target_include_directories(empires_route_core PRIVATE dos_route)
  target_compile_definitions(empires_route_core PUBLIC EMPIRES_ROUTE_OBSERVERS EMPIRES_CLASSIC_PROOF)
  target_link_libraries(empires_route_core PUBLIC def::hash)
  add_executable(observe_core EXCLUDE_FROM_ALL dos_route/observe_core.c)
  target_link_libraries(observe_core PRIVATE empires_route_core)
  target_include_directories(observe_core PRIVATE ../presentation)
  foreach(entry IN ITEMS gfx_box gfx_blit_bitmap gfx_copy_rect video_load_palette
                        keyboard_read_blocking_hotkeys keyboard_poll_nonblocking
                        dosio_bios_ticks game_random_seed game_random_next slot_table_save
                        timer_deadline_arm timer_deadline_wait timer_deadline_reached
                        timer_wait_ticks timer_poll_until input_action_held)
    target_link_options(observe_core PRIVATE "-Wl,--wrap=${entry}")
  endforeach()
endif()
