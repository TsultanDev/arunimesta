cmake_minimum_required(VERSION 3.28)

project(arunimesta VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES ON)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ARU_BUILD_SANDBOX "Build Arunimesta sandbox executable" ON)
option(ARU_BUILD_UI "Build Arunimesta UI library and tests" OFF)
option(ARU_BUILD_EDITOR "Build Arunimesta editor executable" OFF)
option(ARU_BUILD_TESTS "Build Arunimesta unit tests" ON)

if(ARU_BUILD_EDITOR)
    set(ARU_BUILD_UI ON)
endif()

add_library(arunimesta_compiler_options INTERFACE)
target_compile_features(arunimesta_compiler_options INTERFACE
    c_std_23
    cxx_std_26
)
target_compile_definitions(arunimesta_compiler_options INTERFACE
    $<$<CONFIG:Debug>:ARU_DEBUG=1>
    $<$<NOT:$<CONFIG:Debug>>:ARU_DEBUG=0>
)

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR "Arunimesta Engine currently targets GCC (C++26) only.")
endif()

target_compile_options(arunimesta_compiler_options INTERFACE
    $<$<COMPILE_LANGUAGE:CXX>:-finput-charset=UTF-8>
    $<$<COMPILE_LANGUAGE:CXX>:-fexec-charset=UTF-8>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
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

include(FetchContent)
FetchContent_Declare(
    stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG        master
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(stb)

add_subdirectory("engine")
add_subdirectory("shaders")

if(ARU_BUILD_SANDBOX)
    add_subdirectory("apps/sandbox")
endif()

if(ARU_BUILD_EDITOR)
    add_subdirectory("apps/editor")
endif()

if(ARU_BUILD_TESTS)
    enable_testing()
    add_subdirectory("tests")
endif()
