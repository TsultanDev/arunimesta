set(ARU_MODULES
  "src/lib.cppm"
  # "src/application.cppm"
)

add_executable(aru "src/main.cpp")

target_compile_features(aru PRIVATE cxx_std_26)

target_link_libraries(aru
  PRIVATE
    arunimesta_compiler_options
    arunimesta::winaru
    # arunimesta::renaru
)

target_sources(aru
  PRIVATE
    FILE_SET CXX_MODULES
    BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/src"
    FILES ${ARU_MODULES}
)

add_custom_command(TARGET aru POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_RUNTIME_DLLS:aru>
    $<TARGET_FILE_DIR:aru>
  COMMAND_EXPAND_LISTS
)
