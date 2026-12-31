add_executable(aru_editor
    "sources/main.cpp"
    "sources/stb_truetype_impl.cpp"
    "sources/stb_image_write_impl.cpp"
)

if(ARU_SLANGC_EXECUTABLE)
    set(ARU_EDITOR_SLANGC_EXE "${ARU_SLANGC_EXECUTABLE}")
else()
    find_program(ARU_EDITOR_SLANGC_EXE
        NAMES slangc
        HINTS
            "$ENV{VULKAN_SDK}/Bin"
            "$ENV{VULKAN_SDK}/bin"
        REQUIRED
    )
endif()

add_dependencies(aru_editor aru_shaders aru_sandbox)
target_compile_definitions(aru_editor PRIVATE
    ARU_SHADERS_DIR="${CMAKE_BINARY_DIR}/shaders"
    ARU_SHADERS_SOURCE_DIR="${CMAKE_SOURCE_DIR}/shaders"
    ARU_SLANGC_EXECUTABLE="${ARU_EDITOR_SLANGC_EXE}"
    ARU_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets"
    ARU_RUNTIME_EXECUTABLE="$<TARGET_FILE:aru_sandbox>"
)
target_include_directories(aru_editor PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/headers")
target_include_directories(aru_editor SYSTEM PRIVATE "${stb_SOURCE_DIR}")
target_link_libraries(aru_editor PRIVATE aru_editor_lib aru_ui aru_core)

if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set_source_files_properties("sources/stb_truetype_impl.cpp" "sources/stb_image_write_impl.cpp" PROPERTIES COMPILE_OPTIONS "/w")
else()
    set_source_files_properties("sources/stb_truetype_impl.cpp" "sources/stb_image_write_impl.cpp" PROPERTIES COMPILE_OPTIONS "-w")
endif()
