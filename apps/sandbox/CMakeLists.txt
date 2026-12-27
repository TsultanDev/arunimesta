add_executable(aru_sandbox
    "main.cpp"
)

add_dependencies(aru_sandbox aru_shaders)
target_compile_definitions(aru_sandbox PRIVATE ARU_SHADERS_DIR="${CMAKE_BINARY_DIR}/shaders")
target_link_libraries(aru_sandbox PRIVATE aru)
