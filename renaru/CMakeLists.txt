set(RENARU_MODULES
  "modules/lib.cppm"
  "modules/error.cppm"
  "modules/instance.cppm"
)
SET(RENARU_SOURCES
   "sources/instance.cpp"
)
find_package(VulkanHeaders CONFIG REQUIRED)

add_library(renaru ${RENARU_SOURCES})

target_compile_features(renaru PRIVATE cxx_std_23)

target_link_libraries(renaru
  PRIVATE
    arunimesta_compiler_options 
    Vulkan::Headers
)

target_sources(renaru
  PUBLIC FILE_SET CXX_MODULES FILES ${RENARU_MODULES}
)
