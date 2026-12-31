set(DEF_ENGINE "" CACHE PATH "Local checkout of the pinned Definitive Engine")
set(DEF_BUILD_OPL3 ON)
if(DEF_ENGINE)
    add_subdirectory("${DEF_ENGINE}" engine EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    cmake_policy(SET CMP0135 NEW)
    FetchContent_Declare(definitive_engine
        URL https://codeload.github.com/missingno7/definitive_engine/tar.gz/85dc1cb8172197f7a5b942daeb25826d3adde54b
        URL_HASH SHA256=0736df0775130bf8aefd5667dd566f28c9efa0718cfdfa8627a4d9d5c2645c86
        TLS_VERIFY ON)
    FetchContent_MakeAvailable(definitive_engine)
    set(DEF_ENGINE "${definitive_engine_SOURCE_DIR}")
endif()
