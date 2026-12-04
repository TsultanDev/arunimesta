if(NOT DEFINED RENARU_VERSION OR RENARU_VERSION STREQUAL "")
  set(RENARU_VERSION "0.1.0")
endif()

project(renaru VERSION ${RENARU_VERSION} LANGUAGES C CXX)

set(RENARU_SOURCES
        "src/instance.cxx"
        "src/surface.cxx"
        "src/adapter.cxx"
        "src/device.cxx"
        "src/queue.cxx"
)

set(RENARU_MODULES
        "modules/lib.mxx"
        "modules/error.mxx"
        "modules/instance.mxx"
        "modules/surface.mxx"
        "modules/adapter.mxx"
        "modules/device.mxx"
        "modules/queue.mxx"
)

set_source_files_properties(
  ${RENARU_MODULES}
  PROPERTIES LANGUAGE CXX
)

find_package(Vulkan REQUIRED)

add_library(renaru STATIC)
add_library(arunimesta::renaru ALIAS renaru)

target_compile_features(renaru PUBLIC cxx_std_26)

target_compile_definitions(renaru PUBLIC
  VK_USE_PLATFORM_WIN32_KHR=1
  VULKAN_HPP_DISPATCH_LOADER_DYNAMIC=1
  VULKAN_HPP_NO_EXCEPTIONS=1
  ARUNIMESTA_NAME="${CMAKE_PROJECT_NAME}"
  RENARU_NAME="${PROJECT_NAME}"
  ARUNIMESTA_VERSION_MAJOR=${CMAKE_PROJECT_VERSION_MAJOR}
  ARUNIMESTA_VERSION_MINOR=${CMAKE_PROJECT_VERSION_MINOR}
  ARUNIMESTA_VERSION_PATCH=${CMAKE_PROJECT_VERSION_PATCH}
  RENARU_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
  RENARU_VERSION_MINOR=${PROJECT_VERSION_MINOR}
  RENARU_VERSION_PATCH=${PROJECT_VERSION_PATCH}
)

target_link_libraries(renaru
  PUBLIC
    Vulkan::Headers
    arunimesta::winaru
  PRIVATE
    arunimesta_compiler_options
)

target_sources(renaru
  PRIVATE
    ${RENARU_SOURCES}
  PUBLIC
    FILE_SET CXX_MODULES
    BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/modules"
    FILES ${RENARU_MODULES}
)
