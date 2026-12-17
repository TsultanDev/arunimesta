set(RENARU_MODULES
  "modules/lib.cppm"
  "modules/error.cppm"
  "modules/instance.cppm"
  "modules/adapter.cppm"
  "modules/surface.cppm"
)
set(RENARU_SOURCES
   "sources/instance.cpp"
   "sources/surface.cpp"
)
find_package(SDL3 CONFIG REQUIRED)
find_package(VulkanHeaders CONFIG REQUIRED)

add_library(renaru ${RENARU_SOURCES})

target_compile_features(renaru PRIVATE cxx_std_23)

target_link_libraries(renaru
  PRIVATE
    arunimesta_compiler_options
    Vulkan::Headers
    winaru
    SDL3::SDL3
)

target_sources(renaru
  PUBLIC FILE_SET CXX_MODULES FILES ${RENARU_MODULES}
)
