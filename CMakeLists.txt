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

option(ARU_BUILD_SANDBOX "Build Arunimesta sandbox executable" ON)
option(ARU_BUILD_EDITOR "Build Arunimesta editor executable" ON)
option(ARU_BUILD_TESTS "Build Arunimesta unit tests" ON)

add_library(arunimesta_compiler_options INTERFACE)
target_compile_features(arunimesta_compiler_options INTERFACE
    c_std_23
    cxx_std_23
)
target_compile_definitions(arunimesta_compiler_options INTERFACE
    $<$<CONFIG:Debug>:ARU_DEBUG=1>
    $<$<NOT:$<CONFIG:Debug>>:ARU_DEBUG=0>
)

if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    target_compile_options(arunimesta_compiler_options INTERFACE
        $<$<COMPILE_LANGUAGE:CXX>:/std:c++latest>
        $<$<COMPILE_LANGUAGE:CXX>:/utf-8>
        $<$<COMPILE_LANGUAGE:CXX>:/W4>
        $<$<COMPILE_LANGUAGE:CXX>:/EHs-c->
        $<$<COMPILE_LANGUAGE:CXX>:/GR->
    )
    target_compile_definitions(arunimesta_compiler_options INTERFACE
        $<$<COMPILE_LANGUAGE:CXX>:_HAS_EXCEPTIONS=0>
    )
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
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
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(arunimesta_compiler_options INTERFACE
        $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
        $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
        -Wall
        -Wextra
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
