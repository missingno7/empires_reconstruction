empires_add_test(test_session test_session.c)
if(MINGW)
  target_compile_definitions(test_session PRIVATE EMPIRES_TEST_HEAP)
  target_link_options(test_session PRIVATE
    "-Wl,--wrap=malloc" "-Wl,--wrap=calloc" "-Wl,--wrap=realloc" "-Wl,--wrap=free")
endif()
