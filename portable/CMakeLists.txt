# Portable game core: everything except the SDL3 platform layer.
add_library(empires_core STATIC)
target_include_directories(empires_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Each subsystem adds its own sources with target_sources(empires_core ...).
add_subdirectory(machine)
add_subdirectory(content)
add_subdirectory(presentation)
add_subdirectory(audio)
add_subdirectory(generated)
add_subdirectory(rules)
add_subdirectory(game)

add_executable(empires_headless platform/headless/replay.c)
target_link_libraries(empires_headless PRIVATE empires_core)

if(EMPIRES_BUILD_APP)
  add_subdirectory(platform/sdl3)
endif()

if(EMPIRES_BUILD_CLIENT)
  add_subdirectory(client)
endif()

if(EMPIRES_BUILD_TESTS)
  add_subdirectory(tests)
endif()
