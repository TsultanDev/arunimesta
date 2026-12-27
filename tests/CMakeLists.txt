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

add_executable(aru_ui_tests
    "ui_tests.cpp"
)

target_link_libraries(aru_ui_tests PRIVATE aru_ui)

add_test(NAME aru_ui_tests COMMAND aru_ui_tests)
