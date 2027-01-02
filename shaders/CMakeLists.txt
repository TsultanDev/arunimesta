find_program(ARU_SLANGC_EXECUTABLE
    NAMES slangc
    HINTS
        "$ENV{VULKAN_SDK}/Bin"
        "$ENV{VULKAN_SDK}/bin"
    REQUIRED
)

set(ARU_SHADERS_OUTPUT_DIR "${CMAKE_BINARY_DIR}/shaders")
set(ARU_TRIANGLE_SPV "${ARU_SHADERS_OUTPUT_DIR}/triangle.spv")
set(ARU_UI_SPV "${ARU_SHADERS_OUTPUT_DIR}/ui.spv")
set(ARU_SPRITE2D_SPV "${ARU_SHADERS_OUTPUT_DIR}/sprite2d.spv")
set(ARU_MESH3D_SPV "${ARU_SHADERS_OUTPUT_DIR}/mesh3d.spv")
set(ARU_SHADOW3D_SPV "${ARU_SHADERS_OUTPUT_DIR}/shadow3d.spv")
set(ARU_GRID3D_SPV "${ARU_SHADERS_OUTPUT_DIR}/grid3d.spv")
set(ARU_GIZMO3D_SPV "${ARU_SHADERS_OUTPUT_DIR}/gizmo3d.spv")
set(ARU_PARTICLE_SPV "${ARU_SHADERS_OUTPUT_DIR}/particle.spv")
set(ARU_POSTFX_SPV "${ARU_SHADERS_OUTPUT_DIR}/postfx.spv")

add_custom_command(
    OUTPUT "${ARU_TRIANGLE_SPV}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ARU_SHADERS_OUTPUT_DIR}"
    COMMAND "${ARU_SLANGC_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/triangle.slang"
        -target spirv
        -profile spirv_1_6
        -emit-spirv-directly
        -fvk-use-entrypoint-name
        -o "${ARU_TRIANGLE_SPV}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/triangle.slang"
    COMMENT "Compiling Slang shader triangle.slang -> triangle.spv"
    VERBATIM
)

add_custom_command(
    OUTPUT "${ARU_UI_SPV}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ARU_SHADERS_OUTPUT_DIR}"
    COMMAND "${ARU_SLANGC_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/ui.slang"
        -target spirv
        -profile spirv_1_6
        # NonUniformResourceIndex triggers slangc E41012 implicit capability union warning; emitted SPIR-V only uses core Vulkan 1.3 caps.
        -capability spirv_1_6+spvDerivativeControl+spvImageQuery+spvImageGatherExtended+spvSparseResidency+spvMinLod+spvFragmentFullyCoveredEXT+SPV_GOOGLE_user_type
        -emit-spirv-directly
        -fvk-use-entrypoint-name
        -o "${ARU_UI_SPV}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ui.slang"
    COMMENT "Compiling Slang shader ui.slang -> ui.spv"
    VERBATIM
)

add_custom_command(
    OUTPUT "${ARU_SPRITE2D_SPV}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ARU_SHADERS_OUTPUT_DIR}"
    COMMAND "${ARU_SLANGC_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/sprite2d.slang"
        -target spirv
        -profile spirv_1_6
        # NonUniformResourceIndex triggers slangc E41012 implicit capability union warning; emitted SPIR-V only uses core Vulkan 1.3 caps.
        -capability spirv_1_6+spvDerivativeControl+spvImageQuery+spvImageGatherExtended+spvSparseResidency+spvMinLod+spvFragmentFullyCoveredEXT+SPV_GOOGLE_user_type
        -emit-spirv-directly
        -fvk-use-entrypoint-name
        -o "${ARU_SPRITE2D_SPV}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/sprite2d.slang"
    COMMENT "Compiling Slang shader sprite2d.slang -> sprite2d.spv"
    VERBATIM
)

add_custom_command(
    OUTPUT "${ARU_MESH3D_SPV}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ARU_SHADERS_OUTPUT_DIR}"
    COMMAND "${ARU_SLANGC_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/mesh3d.slang"
        -target spirv
        -profile spirv_1_6
        # NonUniformResourceIndex triggers slangc E41012 implicit capability union warning; emitted SPIR-V only uses core Vulkan 1.3 caps.
        -capability spirv_1_6+spvDerivativeControl+spvImageQuery+spvImageGatherExtended+spvSparseResidency+spvMinLod+spvFragmentFullyCoveredEXT+SPV_GOOGLE_user_type
        -emit-spirv-directly
        -fvk-use-entrypoint-name
        -o "${ARU_MESH3D_SPV}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/mesh3d.slang"
    COMMENT "Compiling Slang shader mesh3d.slang -> mesh3d.spv"
    VERBATIM
)

add_custom_command(
    OUTPUT "${ARU_SHADOW3D_SPV}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ARU_SHADERS_OUTPUT_DIR}"
    COMMAND "${ARU_SLANGC_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/shadow3d.slang"
        -target spirv
        -profile spirv_1_6
        -emit-spirv-directly
        -fvk-use-entrypoint-name
        -o "${ARU_SHADOW3D_SPV}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shadow3d.slang"
    COMMENT "Compiling Slang shader shadow3d.slang -> shadow3d.spv"
    VERBATIM
)

add_custom_command(
    OUTPUT "${ARU_GRID3D_SPV}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ARU_SHADERS_OUTPUT_DIR}"
    COMMAND "${ARU_SLANGC_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/grid3d.slang"
        -target spirv
        -profile spirv_1_6
        -emit-spirv-directly
        -fvk-use-entrypoint-name
        -o "${ARU_GRID3D_SPV}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/grid3d.slang"
    COMMENT "Compiling Slang shader grid3d.slang -> grid3d.spv"
    VERBATIM
)

add_custom_command(
    OUTPUT "${ARU_GIZMO3D_SPV}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ARU_SHADERS_OUTPUT_DIR}"
    COMMAND "${ARU_SLANGC_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/gizmo3d.slang"
        -target spirv
        -profile spirv_1_6
        -emit-spirv-directly
        -fvk-use-entrypoint-name
        -o "${ARU_GIZMO3D_SPV}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/gizmo3d.slang"
    COMMENT "Compiling Slang shader gizmo3d.slang -> gizmo3d.spv"
    VERBATIM
)

add_custom_command(
    OUTPUT "${ARU_PARTICLE_SPV}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ARU_SHADERS_OUTPUT_DIR}"
    COMMAND "${ARU_SLANGC_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/particle.slang"
        -target spirv
        -profile spirv_1_6
        # NonUniformResourceIndex triggers slangc E41012 implicit capability union warning; emitted SPIR-V only uses core Vulkan 1.3 caps.
        -capability spirv_1_6+spvDerivativeControl+spvImageQuery+spvImageGatherExtended+spvSparseResidency+spvMinLod+spvFragmentFullyCoveredEXT+SPV_GOOGLE_user_type
        -emit-spirv-directly
        -fvk-use-entrypoint-name
        -o "${ARU_PARTICLE_SPV}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/particle.slang"
    COMMENT "Compiling Slang shader particle.slang -> particle.spv"
    VERBATIM
)

add_custom_command(
    OUTPUT "${ARU_POSTFX_SPV}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ARU_SHADERS_OUTPUT_DIR}"
    COMMAND "${ARU_SLANGC_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/postfx.slang"
        -target spirv
        -profile spirv_1_6
        # NonUniformResourceIndex triggers slangc E41012 implicit capability union warning; emitted SPIR-V only uses core Vulkan 1.3 caps.
        -capability spirv_1_6+spvDerivativeControl+spvImageQuery+spvImageGatherExtended+spvSparseResidency+spvMinLod+spvFragmentFullyCoveredEXT+SPV_GOOGLE_user_type
        -emit-spirv-directly
        -fvk-use-entrypoint-name
        -o "${ARU_POSTFX_SPV}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/postfx.slang"
    COMMENT "Compiling Slang shader postfx.slang -> postfx.spv"
    VERBATIM
)

add_custom_target(aru_shaders ALL
    DEPENDS
        "${ARU_TRIANGLE_SPV}"
        "${ARU_UI_SPV}"
        "${ARU_SPRITE2D_SPV}"
        "${ARU_MESH3D_SPV}"
        "${ARU_SHADOW3D_SPV}"
        "${ARU_GRID3D_SPV}"
        "${ARU_GIZMO3D_SPV}"
        "${ARU_PARTICLE_SPV}"
        "${ARU_POSTFX_SPV}"
)
