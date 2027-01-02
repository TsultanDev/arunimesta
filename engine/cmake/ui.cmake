add_library(aru_ui STATIC)
target_link_libraries(aru_ui PUBLIC aru_core)

target_sources(aru_ui
    PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/modules"
        FILES
            "modules/ui/lib.cppm"
            "modules/ui/types.cppm"
            "modules/ui/animation.cppm"
            "modules/ui/theme.cppm"
            "modules/ui/layout.cppm"
            "modules/ui/command.cppm"
            "modules/ui/context.cppm"
            "modules/ui/widgets.cppm"
    PRIVATE
        "sources/ui/animation.cpp"
        "sources/ui/layout.cpp"
        "sources/ui/command.cpp"
        "sources/ui/context.cpp"
        "sources/ui/widgets.cpp"
)
