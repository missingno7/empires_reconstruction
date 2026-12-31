if(TARGET empires_client)
  add_executable(probe_empires_client dos_route/probe_client.cpp)
  target_link_libraries(probe_empires_client PRIVATE empires_client)
  add_executable(probe_empires_scene dos_route/probe_scene.cpp)
  target_link_libraries(probe_empires_scene PRIVATE empires_client)
  if(WIN32)
    foreach(probe IN ITEMS probe_empires_client probe_empires_scene)
      add_custom_command(TARGET ${probe} POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3::SDL3>"
          "$<TARGET_FILE:definitive_nuked_opl3>" "$<TARGET_FILE_DIR:${probe}>"
        VERBATIM)
    endforeach()
  endif()
  add_test(NAME client_storage COMMAND probe_empires_client --storage
    "${CMAKE_CURRENT_BINARY_DIR}/client-storage")
  add_test(NAME test_config COMMAND probe_empires_client --storage
    "${CMAKE_CURRENT_BINARY_DIR}/test-config")
  add_test(NAME client_text COMMAND probe_empires_client --text)
  add_test(NAME client_scene COMMAND probe_empires_scene)
  if(EXISTS "${EMPIRES_ASSET_DIR}/AE000.DAT" AND EXISTS "${EMPIRES_ASSET_DIR}/AE001.DAT")
    add_test(NAME client_window COMMAND empires_definitive --assets "${EMPIRES_ASSET_DIR}"
      --windowed --touch --frames 45)
    set_tests_properties(client_window PROPERTIES
      ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy;DEFINITIVE_PREFS_DIR=${CMAKE_CURRENT_BINARY_DIR}/client-window"
      TIMEOUT 20)
    add_executable(probe_empires_touch dos_route/touch_client.cpp
      ../client/host.cpp ../client/targets.cpp ../client/touch_layout.cpp)
    target_compile_definitions(probe_empires_touch PRIVATE EMPIRES_TOUCH_PROOF)
    target_include_directories(probe_empires_touch PRIVATE dos_route)
    target_link_libraries(probe_empires_touch PRIVATE empires_client SDL3::SDL3)
    def_audio(probe_empires_touch)
    if(WIN32)
      add_custom_command(TARGET probe_empires_touch POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE:definitive_nuked_opl3>"
          "$<TARGET_FILE_DIR:probe_empires_touch>"
        VERBATIM)
    endif()
    add_test(NAME client_touch COMMAND probe_empires_touch "${EMPIRES_ASSET_DIR}"
      "${CMAKE_CURRENT_BINARY_DIR}/client-touch")
    set_tests_properties(client_touch PROPERTIES
      ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy"
      TIMEOUT 40)
    foreach(mode IN ITEMS options settings debug)
      add_test(NAME test_port_${mode} COMMAND probe_empires_touch "${EMPIRES_ASSET_DIR}"
        "${CMAKE_CURRENT_BINARY_DIR}/test-port-${mode}" --${mode})
      set_tests_properties(test_port_${mode} PROPERTIES
        ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy" TIMEOUT 40)
    endforeach()
  endif()
endif()
