set(DEF_ENGINE "" CACHE PATH "Local checkout of the pinned Definitive Engine")
set(DEF_BUILD_OPL3 ON)
if(DEF_ENGINE)
    add_subdirectory("${DEF_ENGINE}" engine EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    cmake_policy(SET CMP0135 NEW)
    FetchContent_Declare(definitive_engine
        URL https://codeload.github.com/missingno7/definitive_engine/tar.gz/9fe756ed712c805cc4d7923ba14dc104a2befa53
        URL_HASH SHA256=823c363ceaa77d865a5818b5b62490126b704f7b0c71187b99f0e1aae181813d
        TLS_VERIFY ON)
    FetchContent_MakeAvailable(definitive_engine)
    set(DEF_ENGINE "${definitive_engine_SOURCE_DIR}")
endif()
