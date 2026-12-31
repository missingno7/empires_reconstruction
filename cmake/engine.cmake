set(DEF_ENGINE "" CACHE PATH "Local checkout of the pinned Definitive Engine")
set(DEF_BUILD_OPL3 ON)
if(DEF_ENGINE)
    add_subdirectory("${DEF_ENGINE}" engine EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    cmake_policy(SET CMP0135 NEW)
    FetchContent_Declare(definitive_engine
        URL https://codeload.github.com/missingno7/definitive_engine/tar.gz/1c9f4b4491e6a94d41d415de7c96f83c41e5fa1d
        URL_HASH SHA256=15680bf0243acc502e25db3798e4d9dd9602a20b0b4bc4d8c933442537ce5f88
        TLS_VERIFY ON)
    FetchContent_MakeAvailable(definitive_engine)
    set(DEF_ENGINE "${definitive_engine_SOURCE_DIR}")
endif()
