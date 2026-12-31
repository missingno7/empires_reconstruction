add_library(empires_client STATIC audio.cpp scene.cpp session.cpp storage.cpp text.cpp options.cpp packs.cpp)
target_link_libraries(empires_client PUBLIC empires_core def::engine def::opl3 SDL3::SDL3)
target_compile_features(empires_client PUBLIC cxx_std_20)
set_target_properties(empires_client PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(empires_client PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

set(EMPIRES_HOST_SOURCES host.cpp host_menu.cpp startup.cpp targets.cpp touch_layout.cpp)
if(ANDROID)
  add_library(empires_definitive SHARED main.cpp ${EMPIRES_HOST_SOURCES})
  set_target_properties(empires_definitive PROPERTIES OUTPUT_NAME main
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
else()
  add_executable(empires_definitive main.cpp ${EMPIRES_HOST_SOURCES})
endif()
target_link_libraries(empires_definitive PRIVATE empires_client SDL3::SDL3)
if(MINGW)
  target_link_options(empires_definitive PRIVATE -static -static-libgcc -static-libstdc++)
endif()
set_target_properties(empires_definitive PROPERTIES CXX_EXTENSIONS OFF)
def_audio(empires_definitive)
if(WIN32)
  add_custom_command(TARGET empires_definitive POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3::SDL3>"
      "$<TARGET_FILE:definitive_nuked_opl3>" "$<TARGET_FILE_DIR:empires_definitive>"
    VERBATIM)
endif()
