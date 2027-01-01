add_library(aru_editor_lib STATIC)
target_link_libraries(aru_editor_lib PUBLIC aru_core aru_renderer aru_engine aru_ui)

target_sources(aru_editor_lib
    PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/modules"
        FILES
            "modules/editor/lib.cppm"
            "modules/editor/types.cppm"
            "modules/editor/sprite_micro_editor.cppm"
            "modules/editor/viewport_interaction.cppm"
            "modules/editor/workspace.cppm"
            "modules/editor/panels.cppm"
    PRIVATE
        "sources/editor/sprite_micro_editor.cpp"
        "sources/editor/viewport_interaction.cpp"
        "sources/editor/workspace.cpp"
        "sources/editor/workspace_commands.cpp"
        "sources/editor/panels.cpp"
)
