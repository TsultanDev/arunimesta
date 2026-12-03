find_package(Vulkan REQUIRED)

set(WINARU_SDL3_DLL "${CMAKE_CURRENT_SOURCE_DIR}/lib/bin/SDL3.dll")

add_library(winaru_sdl3 SHARED IMPORTED GLOBAL)
set_target_properties(winaru_sdl3 PROPERTIES
  IMPORTED_LOCATION "${WINARU_SDL3_DLL}"
  IMPORTED_IMPLIB "${WINARU_SDL3_DLL}"
  INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/lib/include"
  INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/lib/include"
)

set(WINARU_MODULES
  "src/lib.cppm"
  "src/error.cppm"
  "src/window.cppm"
)

add_library(winaru STATIC)
add_library(arunimesta::winaru ALIAS winaru)

target_compile_features(winaru PUBLIC cxx_std_26)

target_link_libraries(winaru
  PRIVATE
    arunimesta_compiler_options
    Vulkan::Headers
    winaru_sdl3
)

target_sources(winaru
  PRIVATE
    "src/window.cpp"
  PUBLIC
    FILE_SET CXX_MODULES
    BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/src"
    FILES ${WINARU_MODULES}
)
