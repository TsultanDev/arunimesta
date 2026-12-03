cmake_minimum_required(VERSION 3.28)

if(NOT DEFINED ARUNIMESTA_VERSION OR ARUNIMESTA_VERSION STREQUAL "")
  set(ARUNIMESTA_VERSION "0.1.0")
endif()

project(arunimesta VERSION ${ARUNIMESTA_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES ON)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(arunimesta_compiler_options INTERFACE)
target_compile_features(arunimesta_compiler_options INTERFACE cxx_std_26)

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  target_compile_options(arunimesta_compiler_options INTERFACE
    $<$<COMPILE_LANGUAGE:CXX>:-finput-charset=UTF-8>
    $<$<COMPILE_LANGUAGE:CXX>:-fexec-charset=UTF-8>
    -Wall
    -Wextra
    $<$<CONFIG:Debug>:-O0>
  )

  # MinGW GCC requires libstdc++exp for C++23/26 <print> (std::print / std::println).
  if(MINGW)
    target_link_libraries(arunimesta_compiler_options INTERFACE stdc++exp)
    # Work around MinGW GCC 15 C++26 modules emitting non-COMDAT <format> template-local constexpr data in Debug (-O0).
    target_link_options(arunimesta_compiler_options INTERFACE
      $<$<CONFIG:Debug>:-Wl,--allow-multiple-definition>
    )
  endif()
endif()

add_subdirectory("winaru")
add_subdirectory("renaru")
add_subdirectory("aru")

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test/CMakeLists.txt")
  enable_testing()
  add_subdirectory("test")
endif()
