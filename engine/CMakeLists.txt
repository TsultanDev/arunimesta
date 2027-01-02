include(FetchContent)

find_package(Vulkan REQUIRED)

set(VMA_BUILD_DOCUMENTATION OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    VulkanMemoryAllocator
    GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git
    GIT_TAG        v3.5.0
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(VulkanMemoryAllocator)

FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG        0.11.26
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(miniaudio)

add_library(aru_core STATIC)
target_include_directories(aru_core
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/headers"
        "${CMAKE_CURRENT_SOURCE_DIR}/headers/core/graphics/vulkan"
        "${CMAKE_CURRENT_SOURCE_DIR}/headers/core/windowing/win32"
    SYSTEM PRIVATE
        "${vulkanmemoryallocator_SOURCE_DIR}/include"
        "${miniaudio_SOURCE_DIR}"
)
target_link_libraries(aru_core
    PUBLIC
        arunimesta_compiler_options
    PRIVATE
        Vulkan::Headers
)

target_sources(aru_core
    PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/modules"
        FILES
            "modules/core/lib.cppm"
            "modules/core/base/types.cppm"
            "modules/core/base/handle.cppm"
            "modules/core/base/error.cppm"
            "modules/core/base/flags.cppm"
            "modules/core/base/log.cppm"
            "modules/core/base/pool.cppm"
            "modules/core/math/types.cppm"
            "modules/core/math/vec.cppm"
            "modules/core/math/rect.cppm"
            "modules/core/math/mat.cppm"
            "modules/core/math/quat.cppm"
            "modules/core/windowing/event.cppm"
            "modules/core/windowing/input.cppm"
            "modules/core/windowing/dynlib.cppm"
            "modules/core/windowing/window.cppm"
            "modules/core/windowing/context.cppm"
            "modules/core/graphics/types.cppm"
            "modules/core/graphics/loader.cppm"
            "modules/core/graphics/surface.cppm"
            "modules/core/graphics/adapter.cppm"
            "modules/core/graphics/sync.cppm"
            "modules/core/graphics/swapchain.cppm"
            "modules/core/graphics/buffer.cppm"
            "modules/core/graphics/image.cppm"
            "modules/core/graphics/shader.cppm"
            "modules/core/graphics/pipeline.cppm"
            "modules/core/graphics/query.cppm"
            "modules/core/graphics/command.cppm"
            "modules/core/graphics/queue.cppm"
            "modules/core/graphics/device.cppm"
            "modules/core/graphics/instance.cppm"
            "modules/core/audio/types.cppm"
            "modules/core/audio/engine.cppm"
    PRIVATE
        "sources/core/base/error.cpp"
        "sources/core/base/log.cpp"
        "sources/core/windowing/input.cpp"
        "sources/core/audio/miniaudio_impl.cpp"
        "sources/core/audio/audio_miniaudio.cpp"
        "sources/core/graphics/vulkan/loader_vulkan.cpp"
        "sources/core/graphics/vulkan/surface_vulkan.cpp"
        "sources/core/graphics/vulkan/adapter_vulkan.cpp"
        "sources/core/graphics/vulkan/sync_vulkan.cpp"
        "sources/core/graphics/vulkan/swapchain_vulkan.cpp"
        "sources/core/graphics/vulkan/vma_impl.cpp"
        "sources/core/graphics/vulkan/buffer_vulkan.cpp"
        "sources/core/graphics/vulkan/image_vulkan.cpp"
        "sources/core/graphics/vulkan/shader_vulkan.cpp"
        "sources/core/graphics/vulkan/pipeline_vulkan.cpp"
        "sources/core/graphics/vulkan/query_vulkan.cpp"
        "sources/core/graphics/vulkan/command_vulkan.cpp"
        "sources/core/graphics/vulkan/queue_vulkan.cpp"
        "sources/core/graphics/vulkan/device_vulkan.cpp"
        "sources/core/graphics/vulkan/instance_vulkan.cpp"
)

set_source_files_properties("sources/core/graphics/vulkan/vma_impl.cpp" PROPERTIES COMPILE_OPTIONS "-w")
set_source_files_properties("sources/core/audio/miniaudio_impl.cpp" PROPERTIES COMPILE_OPTIONS "-w")

if(WIN32)
    target_sources(aru_core
        PRIVATE
            "sources/core/windowing/win32/dynlib_win32.cpp"
            "sources/core/windowing/win32/window_win32.cpp"
            "sources/core/windowing/win32/context_win32.cpp"
    )
    target_link_libraries(aru_core PRIVATE user32 gdi32 ole32 winmm)
endif()

add_library(aru_renderer STATIC)
target_include_directories(aru_renderer
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/headers"
        "${CMAKE_CURRENT_SOURCE_DIR}/headers/renderer"
    SYSTEM PRIVATE
        "${stb_SOURCE_DIR}"
)
target_link_libraries(aru_renderer PUBLIC aru_core)

target_sources(aru_renderer
    PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/modules"
        FILES
            "modules/renderer/lib.cppm"
            "modules/renderer/graph/render_graph.cppm"
            "modules/renderer/graph/frame_profiler.cppm"
            "modules/renderer/particles/particle_system.cppm"
            "modules/renderer/postfx/post_processor.cppm"
            "modules/renderer/render2d/camera2d.cppm"
            "modules/renderer/render2d/texture2d.cppm"
            "modules/renderer/render2d/sprite_batch.cppm"
            "modules/renderer/render2d/sprite_anim.cppm"
            "modules/renderer/render2d/tilemap.cppm"
            "modules/renderer/render3d/camera3d.cppm"
            "modules/renderer/render3d/mesh.cppm"
            "modules/renderer/render3d/animation.cppm"
            "modules/renderer/render3d/gltf.cppm"
            "modules/renderer/render3d/renderer3d.cppm"
    PRIVATE
        "sources/renderer/graph/render_graph.cpp"
        "sources/renderer/graph/frame_profiler.cpp"
        "sources/renderer/particles/particle_system.cpp"
        "sources/renderer/postfx/post_processor.cpp"
        "sources/renderer/stb_image_impl.cpp"
        "sources/renderer/render2d/texture2d.cpp"
        "sources/renderer/render2d/sprite_batch.cpp"
        "sources/renderer/render2d/sprite_anim.cpp"
        "sources/renderer/render2d/tilemap.cpp"
        "sources/renderer/render3d/mesh.cpp"
        "sources/renderer/render3d/animation.cpp"
        "sources/renderer/render3d/gltf.cpp"
        "sources/renderer/render3d/renderer3d.cpp"
)

set_source_files_properties("sources/renderer/stb_image_impl.cpp" PROPERTIES COMPILE_OPTIONS "-w")

add_library(aru_engine STATIC)
target_link_libraries(aru_engine PUBLIC aru_core aru_renderer)

target_sources(aru_engine
    PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/modules"
        FILES
            "modules/engine/lib.cppm"
            "modules/engine/app.cppm"
            "modules/engine/behavior.cppm"
            "modules/engine/components.cppm"
            "modules/engine/scene.cppm"
            "modules/engine/collision.cppm"
            "modules/engine/camera_rig.cppm"
            "modules/engine/event_bus.cppm"
            "modules/engine/prefab.cppm"
            "modules/engine/serializer.cppm"
            "modules/engine/pak.cppm"
            "modules/engine/asset.cppm"
            "modules/engine/runtime.cppm"
    PRIVATE
        "sources/engine/app.cpp"
        "sources/engine/behavior.cpp"
        "sources/engine/components.cpp"
        "sources/engine/scene.cpp"
        "sources/engine/collision.cpp"
        "sources/engine/camera_rig.cpp"
        "sources/engine/event_bus.cpp"
        "sources/engine/prefab.cpp"
        "sources/engine/serializer.cpp"
        "sources/engine/pak.cpp"
        "sources/engine/asset.cpp"
        "sources/engine/runtime.cpp"
)

add_library(aru STATIC)
target_link_libraries(aru PUBLIC aru_core aru_renderer aru_engine)

target_sources(aru
    PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/modules"
        FILES
            "modules/aru.cppm"
)

if(ARU_BUILD_UI)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ui.cmake")
endif()

if(ARU_BUILD_EDITOR)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/editor.cmake")
endif()
