module;
#include <array>
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

export module aru.renderer:render3d.Renderer3D;

import aru.core;
import :render3d.Camera3D;
import :render3d.Mesh;

namespace aru::render3d {
    struct alignas(16) GpuPointLight3D {
        aru::math::Vec4 position_and_radius{};
        aru::math::Vec4 color_and_intensity{};
    };

    static_assert(sizeof(GpuPointLight3D) == 32u);
    static_assert(std::is_trivially_copyable_v<GpuPointLight3D>);

    struct alignas(16) GpuFrame3D {
        aru::math::Vec4                  vp_col0{};
        aru::math::Vec4                  vp_col1{};
        aru::math::Vec4                  vp_col2{};
        aru::math::Vec4                  vp_col3{};
        aru::math::Vec4                  view_col0{};
        aru::math::Vec4                  view_col1{};
        aru::math::Vec4                  view_col2{};
        aru::math::Vec4                  view_col3{};
        aru::math::Vec4                  camera_pos_and_aspect{};
        aru::math::Vec4                  light_dir_and_intensity{};
        aru::math::Vec4                  sky_color{};
        aru::math::Vec4                  ground_color{};
        aru::math::Vec4                  light_vp_col0{};
        aru::math::Vec4                  light_vp_col1{};
        aru::math::Vec4                  light_vp_col2{};
        aru::math::Vec4                  light_vp_col3{};
        aru::math::Vec4                  shadow_params{};
        uint32_t                         shadow_bindless_index{0u};
        uint32_t                         point_light_count{0u};
        uint32_t                         pad0{0u};
        uint32_t                         pad1{0u};
        std::array<GpuPointLight3D, 2u>  point_lights{};
    };

    static_assert(sizeof(GpuFrame3D) == 352u);
    static_assert(std::is_trivially_copyable_v<GpuFrame3D>);

    struct alignas(16) GpuMeshDrawItem {
        aru::math::Vec4 model_col0{};
        aru::math::Vec4 model_col1{};
        aru::math::Vec4 model_col2{};
        aru::math::Vec4 model_col3{};
        aru::math::Vec4 normal_col0{};
        aru::math::Vec4 normal_col1{};
        aru::math::Vec4 normal_col2{};
        aru::math::Vec4 base_color{};
        aru::math::Vec4 rim_color_and_power{};
        uint32_t        albedo_texture_index{0u};
        uint32_t        normal_texture_index{0u};
        uint32_t        roughness_texture_index{0u};
        uint32_t        material_flags{0u};
        aru::math::Vec4 material_params{0.65f, 0.0f, 1.0f, 1.0f};
    };

    static_assert(sizeof(GpuMeshDrawItem) == 176u);
    static_assert(std::is_trivially_copyable_v<GpuMeshDrawItem>);

    struct alignas(16) GizmoVertex {
        aru::math::Vec4 pos_and_pad{};
        aru::math::Vec4 color{};
    };

    static_assert(sizeof(GizmoVertex) == 32u);
    static_assert(std::is_trivially_copyable_v<GizmoVertex>);

    struct FrameBufferSlot {
        aru::graphics::BufferHandle buffer{};
        uint64_t                    device_address{0u};
    };

    struct DrawBufferSlot {
        aru::graphics::BufferHandle buffer{};
        uint64_t                    device_address{0u};
        uint32_t                    capacity_draws{0u};
    };

    struct QueuedMeshDraw {
        aru::graphics::BufferHandle index_buffer{};
        uint64_t                    vertex_buffer_address{0u};
        uint32_t                    index_count{0u};
        uint32_t                    draw_item_index{0u};
    };
}

export namespace aru::render3d {
    inline constexpr auto max_point_lights = uint32_t{2u};

    struct PointLight3D {
        aru::math::Vec3 position{0.0f, 2.0f, 0.0f};
        float           radius{8.0f};
        aru::math::Vec3 color{1.0f, 0.85f, 0.65f};
        float           intensity{2.0f};
    };

    struct ShadowConfig3D {
        bool            enabled{true};
        float           ortho_half_extent{10.0f};
        float           near_plane{0.5f};
        float           far_plane{40.0f};
        float           depth_bias{0.0015f};
        float           shadow_strength{0.68f};
        aru::math::Vec3 focus_center{0.0f, 0.0f, 0.0f};
    };

    struct SceneLighting3D {
        aru::math::Vec3                            light_direction{-0.45f, -0.82f, -0.35f};
        float                                      light_intensity{1.15f};
        aru::math::Vec4                            sky_color{0.34f, 0.44f, 0.62f, 1.0f};
        aru::math::Vec4                            ground_color{0.11f, 0.10f, 0.14f, 1.0f};
        ShadowConfig3D                             shadow{};
        std::array<PointLight3D, max_point_lights> point_lights{};
        uint32_t                                   point_light_count{0u};
    };

    struct MeshDrawDesc {
        aru::math::Mat4 model_matrix{aru::math::Mat4::identity()};
        aru::math::Vec4 base_color{1.0f, 1.0f, 1.0f, 1.0f};
        aru::math::Vec4 rim_color{0.40f, 0.72f, 1.0f, 0.45f};
        float           rim_power{3.0f};
        uint32_t        albedo_texture_index{aru::graphics::invalid_bindless_index};
        uint32_t        normal_texture_index{aru::graphics::invalid_bindless_index};
        uint32_t        roughness_texture_index{aru::graphics::invalid_bindless_index};
        float           roughness{0.65f};
        float           metallic{0.0f};
        float           normal_strength{1.0f};
        float           uv_scale{1.0f};
    };

    struct Grid3DDesc {
        float grid_spacing{1.0f};
        float major_interval{5.0f};
        float fade_distance{36.0f};
        float grid_extent{64.0f};
        float axis_width{1.6f};
        float opacity{0.72f};
    };

    struct Gizmo3DDesc {
        aru::math::Vec3 origin{0.0f, 0.0f, 0.0f};
        float           world_scale_factor{0.16f};
        bool            draw_world_gizmo{true};
        bool            draw_corner_triad{true};
        float           corner_ndc_x{0.82f};
        float           corner_ndc_y{-0.76f};
        float           corner_half_size{0.13f};
        uint32_t        highlighted_axis{0u};
    };

    struct Renderer3DDesc {
        aru::graphics::Format     color_format{aru::graphics::Format::R8G8B8A8Unorm};
        aru::graphics::Format     depth_format{aru::graphics::Format::D32Sfloat};
        std::span<const uint32_t> mesh_spirv_words{};
        std::span<const uint32_t> grid_spirv_words{};
        std::span<const uint32_t> gizmo_spirv_words{};
        uint32_t                  max_frames_in_flight{2u};
        uint32_t                  initial_draw_capacity{256u};
        std::span<const uint32_t> shadow_spirv_words{};
        uint32_t                  shadow_map_resolution{2048u};
    };

    struct Renderer3DReloadDesc {
        std::span<const uint32_t> mesh_spirv_words{};
        std::span<const uint32_t> grid_spirv_words{};
        std::span<const uint32_t> gizmo_spirv_words{};
        std::span<const uint32_t> shadow_spirv_words{};
    };

    class Renderer3D;
    using Renderer3DHandle = aru::base::Handle<Renderer3D>;

    [[nodiscard]] aru::base::Result<Renderer3DHandle> createRenderer3D(aru::graphics::Device& device, const Renderer3DDesc& desc);

    class Renderer3D {
        aru::graphics::PipelineHandle solid_mesh_pipeline{};
        aru::graphics::PipelineHandle wireframe_mesh_pipeline{};
        aru::graphics::PipelineHandle grid_pipeline{};
        aru::graphics::PipelineHandle gizmo_pipeline{};
        aru::graphics::PipelineHandle shadow_pipeline{};
        aru::graphics::ImageHandle    shadow_image{};
        aru::graphics::SamplerHandle  shadow_sampler{};
        uint32_t                      shadow_bindless_index{aru::graphics::invalid_bindless_index};
        uint32_t                      shadow_map_resolution{0u};
        aru::graphics::ImageLayout    shadow_image_layout{aru::graphics::ImageLayout::Undefined};
        aru::graphics::Format         color_format{aru::graphics::Format::Unknown};
        aru::graphics::Format         depth_format{aru::graphics::Format::Unknown};
        aru::graphics::BufferHandle   gizmo_vertex_buffer{};
        uint64_t                      gizmo_vertex_buffer_address{0u};
        uint32_t                      gizmo_vertex_count{0u};
        std::vector<FrameBufferSlot>  frame_buffers{};
        std::vector<DrawBufferSlot>   draw_buffers{};
        std::vector<QueuedMeshDraw>   queued_draws{};
        std::vector<GpuMeshDrawItem>  gpu_draw_items{};
        Camera3D                      active_camera{};
        SceneLighting3D               active_lighting{};
        GpuFrame3D                    active_frame_data{};
        uint32_t                      last_mesh_draw_count{0u};
        uint32_t                      last_shadow_draw_count{0u};
        bool                          draw_items_uploaded{false};
        bool                          in_frame{false};

        Renderer3D() noexcept = default;

        friend aru::base::Result<Renderer3DHandle> createRenderer3D(aru::graphics::Device& device, const Renderer3DDesc& desc);

        public:
        ~Renderer3D() noexcept;

        Renderer3D(const Renderer3D&)            = delete("Pinned engine object; manage via Handle<T>");
        Renderer3D& operator=(const Renderer3D&) = delete("Pinned engine object; manage via Handle<T>");

        Renderer3D(Renderer3D&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        Renderer3D& operator=(Renderer3D&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        void                                      begin(const Camera3D& camera, const SceneLighting3D& lighting = {}) noexcept;
        void                                      drawMesh(const GpuMesh& mesh, const MeshDrawDesc& draw_desc);
        void                                      end() noexcept;
        [[nodiscard]] aru::base::Result<void>     uploadFrameData(aru::graphics::Device& device, uint32_t frame_slot);
        [[nodiscard]] aru::base::Result<uint32_t> flushShadowMap(aru::graphics::Device& device, const aru::graphics::CommandBuffer& cmd, uint32_t frame_slot);
        [[nodiscard]] aru::base::Result<uint32_t> flushMeshes(aru::graphics::Device& device, const aru::graphics::CommandBuffer& cmd, uint32_t frame_slot, aru::graphics::Extent2D target_extent, bool wireframe = false);
        [[nodiscard]] aru::base::Result<uint32_t> flushGrid(const aru::graphics::CommandBuffer& cmd, uint32_t frame_slot, aru::graphics::Extent2D target_extent, const Grid3DDesc& grid_desc = {});
        [[nodiscard]] aru::base::Result<uint32_t> flushGizmo(const aru::graphics::CommandBuffer& cmd, uint32_t frame_slot, aru::graphics::Extent2D target_extent, const Gizmo3DDesc& gizmo_desc = {});
        [[nodiscard]] aru::base::Result<void>     reloadPipelines(
            aru::graphics::Device&                  device,
            const Renderer3DReloadDesc&             desc,
            const aru::graphics::TimelineSemaphore& retire_timeline,
            uint64_t                                retire_value
        );
        [[nodiscard]] bool     isWireframeSupported() const noexcept;
        [[nodiscard]] bool     isShadowMapSupported() const noexcept;
        [[nodiscard]] uint32_t queuedMeshCount() const noexcept;
        [[nodiscard]] uint32_t lastMeshDrawCalls() const noexcept;
        [[nodiscard]] uint32_t lastShadowDrawCalls() const noexcept;
        void                   destroy(aru::graphics::Device& device) noexcept;
    };

    static_assert(aru::base::PinnedObject<Renderer3D>);
}
