set(WINARU_MODULES
  "modules/lib.cppm"
  "modules/error.cppm"
  "modules/window.cppm"
)
SET(WINARU_SOURCES
   "sources/window.cpp"
)
find_package(SDL3 CONFIG REQUIRED)

add_library(winaru ${WINARU_SOURCES})

target_compile_features(winaru PRIVATE cxx_std_23)

target_link_libraries(winaru
  PRIVATE
    arunimesta_compiler_options 
    SDL3::SDL3
)

target_sources(winaru
  PUBLIC FILE_SET CXX_MODULES FILES ${WINARU_MODULES}
)
