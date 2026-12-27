include(FetchContent)
FetchContent_Declare(
    stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG        master
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(stb)

add_executable(aru_editor
    "main.cpp"
    "stb_truetype_impl.cpp"
)

add_dependencies(aru_editor aru_shaders)
target_compile_definitions(aru_editor PRIVATE ARU_SHADERS_DIR="${CMAKE_BINARY_DIR}/shaders")
target_include_directories(aru_editor SYSTEM PRIVATE "${stb_SOURCE_DIR}")
target_link_libraries(aru_editor PRIVATE aru_editor_lib aru_ui aru_core)

if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set_source_files_properties("stb_truetype_impl.cpp" PROPERTIES COMPILE_OPTIONS "/w")
else()
    set_source_files_properties("stb_truetype_impl.cpp" PROPERTIES COMPILE_OPTIONS "-w")
endif()
