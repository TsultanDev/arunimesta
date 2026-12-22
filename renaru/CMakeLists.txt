set(RENARU_MODULES
        "modules/lib.cppm"
        "modules/error.cppm"
        "modules/instance.cppm"
        "modules/adapter.cppm"
        "modules/surface.cppm"
        "modules/device.cppm"
        "modules/queue.cppm"
)
set(RENARU_SOURCES
        "sources/instance.cpp"
        "sources/surface.cpp"
        "sources/adapter.cpp"
        "sources/device.cpp"
        "sources/queue.cpp"
)
find_package(Vulkan REQUIRED)

add_library(renaru ${RENARU_SOURCES})

target_compile_features(renaru PRIVATE cxx_std_23)

target_link_libraries(renaru
  PRIVATE
    arunimesta_compiler_options
    Vulkan::Headers
    winaru
)
target_compile_definitions(renaru
        PUBLIC
        VULKAN_HPP_NO_EXCEPTIONS
        VULKAN_HPP_DISPATCH_LOADER_DYNAMIC
        $<$<PLATFORM_ID:Windows>:VK_USE_PLATFORM_WIN32_KHR>
)

target_sources(renaru
  PUBLIC FILE_SET CXX_MODULES FILES ${RENARU_MODULES}
)
