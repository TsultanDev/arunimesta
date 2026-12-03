include(FetchContent)

set(_winaru_saved_c_standard "${CMAKE_C_STANDARD}")
set(_winaru_saved_c_standard_required "${CMAKE_C_STANDARD_REQUIRED}")
set(_winaru_saved_c_extensions "${CMAKE_C_EXTENSIONS}")

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED OFF)
set(CMAKE_C_EXTENSIONS ON)

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_DISABLE_INSTALL ON CACHE BOOL "" FORCE)

FetchContent_Declare(
  SDL3
  URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(SDL3)

set(CMAKE_C_STANDARD "${_winaru_saved_c_standard}")
set(CMAKE_C_STANDARD_REQUIRED "${_winaru_saved_c_standard_required}")
set(CMAKE_C_EXTENSIONS "${_winaru_saved_c_extensions}")

set(WINARU_MODULES
  "modules/lib.cppm"
  "modules/error.mxx"
  "src/window.mxx"
)

set_source_files_properties(
  "modules/error.mxx"
  "src/window.mxx"
  PROPERTIES LANGUAGE CXX
)

add_library(winaru STATIC)
add_library(arunimesta::winaru ALIAS winaru)

target_compile_features(winaru PUBLIC cxx_std_26)

target_link_libraries(winaru
  PRIVATE
    arunimesta_compiler_options
    SDL3::SDL3-static
)

target_sources(winaru
  PRIVATE
    "src/window.cxx"
  PUBLIC
    FILE_SET CXX_MODULES
    BASE_DIRS
      "${CMAKE_CURRENT_SOURCE_DIR}/modules"
      "${CMAKE_CURRENT_SOURCE_DIR}/src"
    FILES ${WINARU_MODULES}
)
