# Unit tests.  Each subsystem registers its tests in its own
# portable/tests/<subsystem>.cmake file (globbed below) to avoid edit
# conflicts.  Tests that need assets/AE000.DAT or AE001.DAT must exit with
# code 77 (treated as SKIP) when the files are absent.
set(EMPIRES_ASSET_DIR "${CMAKE_SOURCE_DIR}/assets" CACHE PATH "Directory holding the original AE000.DAT/AE001.DAT")
set(EMPIRES_FIXTURE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

function(empires_add_test name)
  add_executable(${name} ${ARGN})
  target_link_libraries(${name} PRIVATE empires_core)
  target_compile_definitions(${name} PRIVATE
    EMPIRES_ASSET_DIR="${EMPIRES_ASSET_DIR}"
    EMPIRES_FIXTURE_DIR="${EMPIRES_FIXTURE_DIR}")
  add_test(NAME ${name} COMMAND ${name})
  set_tests_properties(${name} PROPERTIES SKIP_RETURN_CODE 77)
endfunction()

file(GLOB EMPIRES_TEST_MANIFESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cmake")
foreach(manifest ${EMPIRES_TEST_MANIFESTS})
  include(${manifest})
endforeach()

set(opl_reference "${DEF_ENGINE}/third_party/nuked-opl3")
add_library(empires_reference_audio STATIC reference/audio_mixer.c reference/speaker_synth.c
  reference/opl_backend.c "${opl_reference}/opl3.c")
target_include_directories(empires_reference_audio PRIVATE "${opl_reference}")
target_include_directories(test_opl_backend PRIVATE reference)
target_link_libraries(empires_reference_audio PUBLIC empires_core)
foreach(test IN ITEMS test_audio test_opl_backend probe_empires_client)
  if(TARGET ${test})
    target_link_libraries(${test} PRIVATE empires_reference_audio)
  endif()
endforeach()
add_library(empires_reference_settings STATIC reference/config.c ../machine/port_settings.c ../game/port_options.c)
target_link_libraries(empires_reference_settings PUBLIC empires_reference_audio)
foreach(test IN ITEMS test_config test_port_settings test_port_options test_port_debug)
  target_link_libraries(${test} PRIVATE empires_reference_settings)
endforeach()
target_sources(test_port_debug PRIVATE ../game/port_debug.c ../game/font.c ../game/dialog.c)
target_compile_definitions(test_port_debug PRIVATE EMPIRES_DEBUG_FIXTURE)
target_sources(test_gfx_tween PRIVATE ../presentation/gfx_tween.c ../presentation/gfx_vga.c)
target_compile_definitions(test_gfx_tween PRIVATE EMPIRES_INTERPOLATION_FIXTURE)
