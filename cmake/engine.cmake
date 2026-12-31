set(DEF_ENGINE "" CACHE PATH "Local checkout of the pinned Definitive Engine")
set(DEF_BUILD_OPL3 ON)
if(DEF_ENGINE)
    add_subdirectory("${DEF_ENGINE}" engine EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    cmake_policy(SET CMP0135 NEW)
    FetchContent_Declare(definitive_engine
        URL https://codeload.github.com/missingno7/definitive_engine/tar.gz/8b8cc3856a026e09dd6a3e4aa21919dbcd7b22a5
        URL_HASH SHA256=8c999d6afa6143574f34c9412b621b0b98224289bf88541b6229feb45edb63d6
        TLS_VERIFY ON)
    FetchContent_MakeAvailable(definitive_engine)
    set(DEF_ENGINE "${definitive_engine_SOURCE_DIR}")
endif()
