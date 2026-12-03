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
