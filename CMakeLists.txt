cmake_minimum_required(VERSION 3.28)

project(arunimesta VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES ON)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(arunimesta_compiler_options INTERFACE)
target_compile_features(arunimesta_compiler_options INTERFACE
  c_std_23
  cxx_std_23
)

if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  target_compile_options(arunimesta_compiler_options INTERFACE
    $<$<COMPILE_LANGUAGE:CXX>:/std:c++latest>
  )
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  target_compile_options(arunimesta_compiler_options INTERFACE
    $<$<COMPILE_LANGUAGE:CXX>:-finput-charset=UTF-8>
    $<$<COMPILE_LANGUAGE:CXX>:-fexec-charset=UTF-8>
    -Wall
    -Wextra
    $<$<CONFIG:Debug>:-O0>
  )

  if(MINGW)
    target_link_libraries(arunimesta_compiler_options INTERFACE stdc++exp)
    target_link_options(arunimesta_compiler_options INTERFACE
      $<$<CONFIG:Debug>:-Wl,--allow-multiple-definition>
    )
  endif()
endif()

add_subdirectory("winaru")
add_subdirectory("renaru")   
add_subdirectory("aru")