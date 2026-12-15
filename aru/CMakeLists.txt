set(ARU_MODULES
  "modules/lib.cppm"
)
SET(ARU_SOURCES
   "sources/main.cpp"
)

add_executable(aru ${ARU_SOURCES})

target_compile_features(aru PRIVATE cxx_std_23)

target_link_libraries(aru
  PRIVATE
    arunimesta_compiler_options
    winaru
    renaru
)

target_sources(aru
  PRIVATE FILE_SET CXX_MODULES FILES ${ARU_MODULES}
)
