add_executable(aru_core_base_tests
    "core_base_tests.cpp"
)

target_link_libraries(aru_core_base_tests PRIVATE aru)

add_test(NAME aru_core_base_tests COMMAND aru_core_base_tests)

add_executable(aru_core_windowing_tests
    "core_windowing_tests.cpp"
)

target_link_libraries(aru_core_windowing_tests PRIVATE aru)

add_test(NAME aru_core_windowing_tests COMMAND aru_core_windowing_tests)

add_executable(aru_core_graphics_tests
    "core_graphics_tests.cpp"
)

add_dependencies(aru_core_graphics_tests aru_shaders)
target_compile_definitions(aru_core_graphics_tests PRIVATE ARU_SHADERS_DIR="${CMAKE_BINARY_DIR}/shaders")
target_link_libraries(aru_core_graphics_tests PRIVATE aru)

add_test(NAME aru_core_graphics_tests COMMAND aru_core_graphics_tests)

add_executable(aru_core_math_tests
    "core_math_tests.cpp"
)

target_link_libraries(aru_core_math_tests PRIVATE aru)

add_test(NAME aru_core_math_tests COMMAND aru_core_math_tests)

add_executable(aru_core_audio_tests
    "core_audio_tests.cpp"
)

target_compile_definitions(aru_core_audio_tests PRIVATE
    ARU_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets"
)
target_link_libraries(aru_core_audio_tests PRIVATE aru)

add_test(NAME aru_core_audio_tests COMMAND aru_core_audio_tests)

add_executable(aru_renderer_tests
    "renderer_tests.cpp"
)

target_link_libraries(aru_renderer_tests PRIVATE aru)
add_dependencies(aru_renderer_tests aru_shaders)
target_compile_definitions(aru_renderer_tests PRIVATE
    ARU_SHADERS_DIR="${CMAKE_BINARY_DIR}/shaders"
    ARU_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets"
)

add_test(NAME aru_renderer_tests COMMAND aru_renderer_tests)

add_executable(aru_engine_tests
    "engine_tests.cpp"
)

target_link_libraries(aru_engine_tests PRIVATE aru)

add_test(NAME aru_engine_tests COMMAND aru_engine_tests)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ui_editor_tests.cmake")
