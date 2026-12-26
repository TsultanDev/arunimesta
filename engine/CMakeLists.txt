add_library(aru_core STATIC)
target_link_libraries(aru_core PUBLIC arunimesta_compiler_options)

target_sources(aru_core
    PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/modules"
        FILES
            "modules/core/lib.cppm"
            "modules/core/base/types.cppm"
            "modules/core/base/owner.cppm"
            "modules/core/base/error.cppm"
            "modules/core/base/flags.cppm"
            "modules/core/base/log.cppm"
            "modules/core/base/pool.cppm"
            "modules/core/windowing/event.cppm"
            "modules/core/windowing/input.cppm"
            "modules/core/windowing/dynlib.cppm"
            "modules/core/windowing/window.cppm"
            "modules/core/windowing/context.cppm"
    PRIVATE
        "sources/core/base/error.cpp"
        "sources/core/base/log.cpp"
        "sources/core/windowing/input.cpp"
)

if(WIN32)
    target_sources(aru_core
        PRIVATE
            "sources/core/windowing/win32/dynlib_win32.cpp"
            "sources/core/windowing/win32/window_win32.cpp"
            "sources/core/windowing/win32/context_win32.cpp"
    )
    target_link_libraries(aru_core PRIVATE user32)
endif()

add_library(aru STATIC)
target_link_libraries(aru PUBLIC aru_core)

target_sources(aru
    PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/modules"
        FILES
            "modules/aru.cppm"
)
