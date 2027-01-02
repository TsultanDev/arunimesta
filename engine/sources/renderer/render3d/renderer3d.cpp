module;
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <new>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

module aru.renderer;

import aru.core;
import :render3d.Camera3D;
import :render3d.Mesh;
import :render3d.Renderer3D;

namespace {
    struct MeshPushConstants {
        uint64_t frame_address{0u};
        uint64_t draws_address{0u};
        uint64_t vertices_address{0u};
        uint32_t draw_index{0u};
        uint32_t pad0{0u};
    };

    static_assert(sizeof(MeshPushConstants) == 32u);
    static_assert(std::is_trivially_copyable_v<MeshPushConstants>);

    struct GridPushConstants {
        uint64_t frame_address{0u};
        float    grid_spacing{1.0f};
        float    major_interval{5.0f};
        float    fade_distance{36.0f};
        float    grid_extent{64.0f};
        float    axis_width{1.6f};
        float    opacity{0.72f};
    };

    static_assert(sizeof(GridPushConstants) == 32u);
    static_assert(std::is_trivially_copyable_v<GridPushConstants>);

    struct GizmoPushConstants {
        uint64_t        frame_address{0u};
        uint64_t        vertices_address{0u};
        aru::math::Vec4 origin_and_scale{};
        aru::math::Vec4 corner_rect{};
        uint32_t        mode{0u};
        uint32_t        highlighted_axis{0u};
        uint32_t        pad1{0u};
        uint32_t        pad2{0u};
    };

    static_assert(sizeof(GizmoPushConstants) == 64u);
    static_assert(std::is_trivially_copyable_v<GizmoPushConstants>);

    inline constexpr auto max_draw_capacity = uint32_t{1u << 22u};

    void computeNormalColumns(
        const aru::math::Mat4& model,
        aru::math::Vec4&       out_col0,
        aru::math::Vec4&       out_col1,
        aru::math::Vec4&       out_col2
    ) noexcept {
        const auto c0 = aru::math::Vec3{model[0].x, model[0].y, model[0].z};
        const auto c1 = aru::math::Vec3{model[1].x, model[1].y, model[1].z};
        const auto c2 = aru::math::Vec3{model[2].x, model[2].y, model[2].z};

        const auto cof0 = aru::math::cross(c1, c2);
        const auto cof1 = aru::math::cross(c2, c0);
        const auto cof2 = aru::math::cross(c0, c1);
        const auto det  = aru::math::dot(c0, cof0);

        if (!std::isfinite(det) || std::abs(det) <= 1.0e-8f) {
            out_col0 = {c0.x, c0.y, c0.z, 0.0f};
            out_col1 = {c1.x, c1.y, c1.z, 0.0f};
            out_col2 = {c2.x, c2.y, c2.z, 0.0f};
            return;
        }

        const auto inv_det = 1.0f / det;
        out_col0           = {cof0.x * inv_det, cof0.y * inv_det, cof0.z * inv_det, 0.0f};
        out_col1           = {cof1.x * inv_det, cof1.y * inv_det, cof1.z * inv_det, 0.0f};
        out_col2           = {cof2.x * inv_det, cof2.y * inv_det, cof2.z * inv_det, 0.0f};
    }

    void appendGizmoTri(
        std::vector<aru::render3d::GizmoVertex>& out,
        const aru::math::Vec3&                   p0,
        const aru::math::Vec3&                   p1,
        const aru::math::Vec3&                   p2,
        const aru::math::Vec4&                   color,
        float                                    axis_tag = 0.0f
    ) {
        out.push_back(aru::render3d::GizmoVertex{.pos_and_pad = {p0.x, p0.y, p0.z, axis_tag}, .color = color});
        out.push_back(aru::render3d::GizmoVertex{.pos_and_pad = {p1.x, p1.y, p1.z, axis_tag}, .color = color});
        out.push_back(aru::render3d::GizmoVertex{.pos_and_pad = {p2.x, p2.y, p2.z, axis_tag}, .color = color});
    }

    void appendGizmoQuad(
        std::vector<aru::render3d::GizmoVertex>& out,
        const aru::math::Vec3&                   p0,
        const aru::math::Vec3&                   p1,
        const aru::math::Vec3&                   p2,
        const aru::math::Vec3&                   p3,
        const aru::math::Vec4&                   color,
        float                                    axis_tag = 0.0f
    ) {
        appendGizmoTri(out, p0, p1, p2, color, axis_tag);
        appendGizmoTri(out, p0, p2, p3, color, axis_tag);
    }

    void appendAxisArrow(
        std::vector<aru::render3d::GizmoVertex>& out,
        const aru::math::Vec3&                   axis,
        const aru::math::Vec3&                   u,
        const aru::math::Vec3&                   v,
        const aru::math::Vec4&                   bright_color,
        const aru::math::Vec4&                   dark_color,
        float                                    axis_tag
    ) {
        constexpr auto shaft_radius = 0.028f;
        constexpr auto shaft_start  = 0.045f;
        constexpr auto shaft_end    = 0.72f;
        constexpr auto head_radius  = 0.082f;
        constexpr auto head_tip     = 0.98f;

        const auto shaft_offsets = std::array<aru::math::Vec3, 4>{
            (u + v) * shaft_radius,
            (-u + v) * shaft_radius,
            (-u - v) * shaft_radius,
            (u - v) * shaft_radius
        };
        const auto head_offsets = std::array<aru::math::Vec3, 4>{
            (u + v) * head_radius,
            (-u + v) * head_radius,
            (-u - v) * head_radius,
            (u - v) * head_radius
        };

        const auto s0  = axis * shaft_start;
        const auto s1  = axis * shaft_end;
        const auto tip = axis * head_tip;

        for (auto i = size_t{0u}; i < 4u; ++i) {
            const auto  next       = (i + 1u) % 4u;
            const auto& side_color = ((i % 2u) == 0u) ? bright_color : dark_color;
            appendGizmoQuad(
                out,
                s0 + shaft_offsets[i],
                s0 + shaft_offsets[next],
                s1 + shaft_offsets[next],
                s1 + shaft_offsets[i],
                side_color,
                axis_tag
            );
            appendGizmoTri(out, s1 + head_offsets[i], s1 + head_offsets[next], tip, side_color, axis_tag);
        }

        appendGizmoQuad(
            out,
            s1 + head_offsets[0],
            s1 + head_offsets[3],
            s1 + head_offsets[2],
            s1 + head_offsets[1],
            dark_color,
            axis_tag
        );
    }

    [[nodiscard]] std::vector<aru::render3d::GizmoVertex> buildGizmoVertices() {
        auto verts = std::vector<aru::render3d::GizmoVertex>{};
        verts.reserve(180u);

        const auto x_bright = aru::math::Vec4{0.937f, 0.267f, 0.267f, 1.0f};
        const auto x_dark   = aru::math::Vec4{0.720f, 0.160f, 0.160f, 1.0f};
        const auto y_bright = aru::math::Vec4{0.133f, 0.773f, 0.369f, 1.0f};
        const auto y_dark   = aru::math::Vec4{0.085f, 0.560f, 0.260f, 1.0f};
        const auto z_bright = aru::math::Vec4{0.231f, 0.510f, 0.965f, 1.0f};
        const auto z_dark   = aru::math::Vec4{0.135f, 0.345f, 0.740f, 1.0f};

        appendAxisArrow(verts, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, x_bright, x_dark, 1.0f);
        appendAxisArrow(verts, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, y_bright, y_dark, 2.0f);
        appendAxisArrow(verts, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, z_bright, z_dark, 3.0f);

        // Center plane handle quads (XY -> blue, XZ -> green, YZ -> red).
        constexpr auto p0 = 0.12f;
        constexpr auto p1 = 0.28f;
        appendGizmoQuad(verts, {p0, p0, 0.0f}, {p1, p0, 0.0f}, {p1, p1, 0.0f}, {p0, p1, 0.0f}, {0.231f, 0.510f, 0.965f, 0.52f});
        appendGizmoQuad(verts, {p0, 0.0f, p0}, {p1, 0.0f, p0}, {p1, 0.0f, p1}, {p0, 0.0f, p1}, {0.133f, 0.773f, 0.369f, 0.52f});
        appendGizmoQuad(verts, {0.0f, p0, p0}, {0.0f, p1, p0}, {0.0f, p1, p1}, {0.0f, p0, p1}, {0.937f, 0.267f, 0.267f, 0.52f});

        // Origin cube anchor.
        constexpr auto c            = 0.048f;
        const auto     origin_color = aru::math::Vec4{0.92f, 0.94f, 0.97f, 1.0f};
        appendGizmoQuad(verts, {-c, -c, c}, {c, -c, c}, {c, c, c}, {-c, c, c}, origin_color);
        appendGizmoQuad(verts, {c, -c, -c}, {-c, -c, -c}, {-c, c, -c}, {c, c, -c}, origin_color);
        appendGizmoQuad(verts, {c, -c, c}, {c, -c, -c}, {c, c, -c}, {c, c, c}, origin_color);
        appendGizmoQuad(verts, {-c, -c, -c}, {-c, -c, c}, {-c, c, c}, {-c, c, -c}, origin_color);
        appendGizmoQuad(verts, {-c, c, c}, {c, c, c}, {c, c, -c}, {-c, c, -c}, origin_color);
        appendGizmoQuad(verts, {-c, -c, -c}, {c, -c, -c}, {c, -c, c}, {-c, -c, c}, origin_color);

        return verts;
    }

    [[nodiscard]] aru::base::Result<aru::render3d::FrameBufferSlot> allocateFrameSlot(aru::graphics::Device& device) {
        const auto buf_desc = aru::graphics::BufferDesc{
            .size                = sizeof(aru::render3d::GpuFrame3D),
            .usage               = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Uniform} | aru::graphics::BufferUsageFlag::Storage | aru::graphics::BufferUsageFlag::DeviceAddress,
            .memory_usage        = aru::graphics::MemoryUsage::CpuToGpu,
            .persistently_mapped = true
        };
        auto buffer_result = device.createBuffer(buf_desc);
        if (!buffer_result) {
            return std::unexpected(std::move(buffer_result.error()));
        }
        const auto buffer = *buffer_result;

        auto info_result = device.bufferInfo(buffer);
        if (!info_result || info_result->device_address == 0u) {
            static_cast<void>(device.destroyBuffer(buffer));
            if (!info_result) {
                return std::unexpected(std::move(info_result.error()));
            }
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Renderer3D frame buffer returned null device address.");
        }

        return aru::render3d::FrameBufferSlot{
            .buffer         = buffer,
            .device_address = info_result->device_address
        };
    }

    [[nodiscard]] aru::base::Result<aru::render3d::DrawBufferSlot> allocateDrawSlot(
        aru::graphics::Device& device,
        uint32_t               capacity_draws
    ) {
        if (capacity_draws == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D draw buffer capacity must be greater than zero.");
        }

        const auto stride = static_cast<uint64_t>(sizeof(aru::render3d::GpuMeshDrawItem));
        if (static_cast<uint64_t>(capacity_draws) > std::numeric_limits<uint64_t>::max() / stride) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Renderer3D draw buffer byte size overflow.");
        }

        const auto buf_desc = aru::graphics::BufferDesc{
            .size                = static_cast<uint64_t>(capacity_draws) * stride,
            .usage               = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Storage} | aru::graphics::BufferUsageFlag::DeviceAddress,
            .memory_usage        = aru::graphics::MemoryUsage::CpuToGpu,
            .persistently_mapped = true
        };
        auto buffer_result = device.createBuffer(buf_desc);
        if (!buffer_result) {
            return std::unexpected(std::move(buffer_result.error()));
        }
        const auto buffer = *buffer_result;

        auto info_result = device.bufferInfo(buffer);
        if (!info_result || info_result->device_address == 0u) {
            static_cast<void>(device.destroyBuffer(buffer));
            if (!info_result) {
                return std::unexpected(std::move(info_result.error()));
            }
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Renderer3D draw buffer returned null device address.");
        }

        return aru::render3d::DrawBufferSlot{
            .buffer         = buffer,
            .device_address = info_result->device_address,
            .capacity_draws = capacity_draws
        };
    }

    void setFullViewportAndScissor(const aru::graphics::CommandBuffer& cmd, aru::graphics::Extent2D extent) noexcept {
        cmd.setViewport(aru::graphics::Viewport{
            .x         = 0.0f,
            .y         = 0.0f,
            .width     = static_cast<float>(extent.width),
            .height    = static_cast<float>(extent.height),
            .min_depth = 0.0f,
            .max_depth = 1.0f
        });
        cmd.setScissor(aru::graphics::Rect2D{
            .x      = 0,
            .y      = 0,
            .width  = extent.width,
            .height = extent.height
        });
    }

    struct MeshPipelinesResult {
        aru::graphics::PipelineHandle solid{};
        aru::graphics::PipelineHandle wireframe{};
    };

    [[nodiscard]] aru::base::Result<MeshPipelinesResult> createMeshPipelines(
        aru::graphics::Device&    device,
        aru::graphics::Format     color_format,
        aru::graphics::Format     depth_format,
        std::span<const uint32_t> mesh_spirv_words
    ) {
        auto mesh_shader_result = device.createShader(aru::graphics::ShaderDesc{.spirv_words = mesh_spirv_words});
        if (!mesh_shader_result) {
            return std::unexpected(std::move(mesh_shader_result.error()));
        }
        const auto mesh_shader = *mesh_shader_result;

        const auto color_formats    = std::array<aru::graphics::Format, 1>{color_format};
        const auto mesh_push_ranges = std::array<aru::graphics::PushConstantRange, 1>{
            aru::graphics::PushConstantRange{
                .stages = aru::graphics::ShaderStageFlag::AllGraphics,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(MeshPushConstants))
            }
        };

        auto solid_desc                     = aru::graphics::GraphicsPipelineDesc{};
        solid_desc.vertex_stage             = {.shader = mesh_shader, .stage = aru::graphics::ShaderStageFlag::Vertex, .entry_point = "vsMain"};
        solid_desc.fragment_stage           = {.shader = mesh_shader, .stage = aru::graphics::ShaderStageFlag::Fragment, .entry_point = "fsMain"};
        solid_desc.color_attachment_formats = color_formats;
        solid_desc.depth_attachment_format  = depth_format;
        solid_desc.push_constant_ranges     = mesh_push_ranges;
        solid_desc.topology                 = aru::graphics::PrimitiveTopology::TriangleList;
        solid_desc.polygon_mode             = aru::graphics::PolygonMode::Fill;
        solid_desc.cull_mode                = aru::graphics::CullMode::Back;
        solid_desc.front_face               = aru::graphics::FrontFace::CounterClockwise;
        solid_desc.blend_mode               = aru::graphics::BlendMode::Opaque;
        solid_desc.use_bindless_textures    = true;
        solid_desc.depth_test_enable        = true;
        solid_desc.depth_write_enable       = true;
        solid_desc.depth_compare_op         = aru::graphics::CompareOp::LessOrEqual;

        auto solid_result = device.createGraphicsPipeline(solid_desc);
        if (!solid_result) {
            static_cast<void>(device.destroyShader(mesh_shader));
            return std::unexpected(std::move(solid_result.error()));
        }

        auto result  = MeshPipelinesResult{};
        result.solid = *solid_result;

        auto wire_desc         = solid_desc;
        wire_desc.polygon_mode = aru::graphics::PolygonMode::Line;
        wire_desc.cull_mode    = aru::graphics::CullMode::None;

        auto wire_result = device.createGraphicsPipeline(wire_desc);
        static_cast<void>(device.destroyShader(mesh_shader));
        if (wire_result) {
            result.wireframe = *wire_result;
        }
        else if (wire_result.error().code != aru::base::ErrorCode::NotSupported) {
            static_cast<void>(device.destroyPipeline(result.solid));
            return std::unexpected(std::move(wire_result.error()));
        }

        return result;
    }

    [[nodiscard]] aru::base::Result<aru::graphics::PipelineHandle> createGridPipeline(
        aru::graphics::Device&    device,
        aru::graphics::Format     color_format,
        aru::graphics::Format     depth_format,
        std::span<const uint32_t> grid_spirv_words
    ) {
        auto grid_shader_result = device.createShader(aru::graphics::ShaderDesc{.spirv_words = grid_spirv_words});
        if (!grid_shader_result) {
            return std::unexpected(std::move(grid_shader_result.error()));
        }
        const auto grid_shader = *grid_shader_result;

        const auto color_formats    = std::array<aru::graphics::Format, 1>{color_format};
        const auto grid_push_ranges = std::array<aru::graphics::PushConstantRange, 1>{
            aru::graphics::PushConstantRange{
                .stages = aru::graphics::ShaderStageFlag::AllGraphics,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(GridPushConstants))
            }
        };

        auto grid_desc                     = aru::graphics::GraphicsPipelineDesc{};
        grid_desc.vertex_stage             = {.shader = grid_shader, .stage = aru::graphics::ShaderStageFlag::Vertex, .entry_point = "vsMain"};
        grid_desc.fragment_stage           = {.shader = grid_shader, .stage = aru::graphics::ShaderStageFlag::Fragment, .entry_point = "fsMain"};
        grid_desc.color_attachment_formats = color_formats;
        grid_desc.depth_attachment_format  = depth_format;
        grid_desc.push_constant_ranges     = grid_push_ranges;
        grid_desc.topology                 = aru::graphics::PrimitiveTopology::TriangleList;
        grid_desc.polygon_mode             = aru::graphics::PolygonMode::Fill;
        grid_desc.cull_mode                = aru::graphics::CullMode::None;
        grid_desc.front_face               = aru::graphics::FrontFace::CounterClockwise;
        grid_desc.blend_mode               = aru::graphics::BlendMode::AlphaBlend;
        grid_desc.use_bindless_textures    = false;
        grid_desc.depth_test_enable        = true;
        grid_desc.depth_write_enable       = false;
        grid_desc.depth_compare_op         = aru::graphics::CompareOp::LessOrEqual;

        auto grid_pipe_result = device.createGraphicsPipeline(grid_desc);
        static_cast<void>(device.destroyShader(grid_shader));
        return grid_pipe_result;
    }

    [[nodiscard]] aru::base::Result<aru::graphics::PipelineHandle> createGizmoPipeline(
        aru::graphics::Device&    device,
        aru::graphics::Format     color_format,
        aru::graphics::Format     depth_format,
        std::span<const uint32_t> gizmo_spirv_words
    ) {
        auto gizmo_shader_result = device.createShader(aru::graphics::ShaderDesc{.spirv_words = gizmo_spirv_words});
        if (!gizmo_shader_result) {
            return std::unexpected(std::move(gizmo_shader_result.error()));
        }
        const auto gizmo_shader = *gizmo_shader_result;

        const auto color_formats     = std::array<aru::graphics::Format, 1>{color_format};
        const auto gizmo_push_ranges = std::array<aru::graphics::PushConstantRange, 1>{
            aru::graphics::PushConstantRange{
                .stages = aru::graphics::ShaderStageFlag::Vertex,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(GizmoPushConstants))
            }
        };

        auto gizmo_desc                     = aru::graphics::GraphicsPipelineDesc{};
        gizmo_desc.vertex_stage             = {.shader = gizmo_shader, .stage = aru::graphics::ShaderStageFlag::Vertex, .entry_point = "vsMain"};
        gizmo_desc.fragment_stage           = {.shader = gizmo_shader, .stage = aru::graphics::ShaderStageFlag::Fragment, .entry_point = "fsMain"};
        gizmo_desc.color_attachment_formats = color_formats;
        gizmo_desc.depth_attachment_format  = depth_format;
        gizmo_desc.push_constant_ranges     = gizmo_push_ranges;
        gizmo_desc.topology                 = aru::graphics::PrimitiveTopology::TriangleList;
        gizmo_desc.polygon_mode             = aru::graphics::PolygonMode::Fill;
        gizmo_desc.cull_mode                = aru::graphics::CullMode::None;
        gizmo_desc.front_face               = aru::graphics::FrontFace::CounterClockwise;
        gizmo_desc.blend_mode               = aru::graphics::BlendMode::AlphaBlend;
        gizmo_desc.use_bindless_textures    = false;
        gizmo_desc.depth_test_enable        = false;
        gizmo_desc.depth_write_enable       = false;
        gizmo_desc.depth_compare_op         = aru::graphics::CompareOp::Always;

        auto gizmo_pipe_result = device.createGraphicsPipeline(gizmo_desc);
        static_cast<void>(device.destroyShader(gizmo_shader));
        return gizmo_pipe_result;
    }

    [[nodiscard]] aru::base::Result<aru::graphics::PipelineHandle> createShadowPipeline(
        aru::graphics::Device&    device,
        std::span<const uint32_t> shadow_spirv_words
    ) {
        auto shadow_shader_result = device.createShader(aru::graphics::ShaderDesc{.spirv_words = shadow_spirv_words});
        if (!shadow_shader_result) {
            return std::unexpected(std::move(shadow_shader_result.error()));
        }
        const auto shadow_shader = *shadow_shader_result;

        const auto shadow_push_ranges = std::array<aru::graphics::PushConstantRange, 1>{
            aru::graphics::PushConstantRange{
                .stages = aru::graphics::ShaderStageFlag::Vertex,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(MeshPushConstants))
            }
        };

        auto shadow_desc                       = aru::graphics::GraphicsPipelineDesc{};
        shadow_desc.vertex_stage               = {.shader = shadow_shader, .stage = aru::graphics::ShaderStageFlag::Vertex, .entry_point = "vsMain"};
        shadow_desc.fragment_stage             = {.shader = {}, .stage = aru::graphics::ShaderStageFlag::Fragment, .entry_point = "fsMain"};
        shadow_desc.color_attachment_formats   = {};
        shadow_desc.depth_attachment_format    = aru::graphics::Format::D32Sfloat;
        shadow_desc.push_constant_ranges       = shadow_push_ranges;
        shadow_desc.topology                   = aru::graphics::PrimitiveTopology::TriangleList;
        shadow_desc.polygon_mode               = aru::graphics::PolygonMode::Fill;
        shadow_desc.cull_mode                  = aru::graphics::CullMode::None;
        shadow_desc.front_face                 = aru::graphics::FrontFace::CounterClockwise;
        shadow_desc.blend_mode                 = aru::graphics::BlendMode::Opaque;
        shadow_desc.use_bindless_textures      = false;
        shadow_desc.depth_test_enable          = true;
        shadow_desc.depth_write_enable         = true;
        shadow_desc.depth_compare_op           = aru::graphics::CompareOp::LessOrEqual;
        shadow_desc.depth_bias_enable          = true;
        shadow_desc.depth_bias_constant_factor = 1.75f;
        shadow_desc.depth_bias_slope_factor    = 2.5f;

        auto shadow_pipe_result = device.createGraphicsPipeline(shadow_desc);
        static_cast<void>(device.destroyShader(shadow_shader));
        return shadow_pipe_result;
    }

    [[nodiscard]] aru::math::Mat4 computeDirectionalLightVp(const aru::render3d::SceneLighting3D& lighting) noexcept {
        auto light_dir = aru::math::normalize(lighting.light_direction);
        if (aru::math::lengthSquared(light_dir) <= aru::math::epsilon) {
            light_dir = aru::math::normalize(aru::math::Vec3{-0.45f, -0.82f, -0.35f});
        }
        const auto to_sun   = -light_dir;
        const auto focus    = lighting.shadow.focus_center;
        const auto ext      = std::max(std::isfinite(lighting.shadow.ortho_half_extent) ? lighting.shadow.ortho_half_extent : 10.0f, 1.0f);
        const auto near_p   = std::max(std::isfinite(lighting.shadow.near_plane) ? lighting.shadow.near_plane : 0.5f, 0.05f);
        const auto far_p    = std::max(std::isfinite(lighting.shadow.far_plane) ? lighting.shadow.far_plane : 40.0f, near_p + 1.0f);
        const auto eye      = focus + to_sun * (far_p * 0.5f);
        const auto up       = (std::abs(aru::math::dot(to_sun, {0.0f, 1.0f, 0.0f})) > 0.98f)
                                  ? aru::math::Vec3{0.0f, 0.0f, 1.0f}
                                  : aru::math::Vec3{0.0f, 1.0f, 0.0f};
        const auto light_v  = aru::math::Mat4::lookAt(eye, focus, up);
        const auto light_p  = aru::math::Mat4::ortho(-ext, ext, -ext, ext, near_p, far_p);
        return light_p * light_v;
    }
}

namespace aru::render3d {
    Renderer3D::~Renderer3D() noexcept = default;

    aru::base::Result<Renderer3DHandle> createRenderer3D(
        aru::graphics::Device& device,
        const Renderer3DDesc&  desc
    ) {
        if (desc.mesh_spirv_words.empty() || desc.grid_spirv_words.empty() || desc.gizmo_spirv_words.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D shader SPIR-V spans must not be empty.");
        }
        if (desc.max_frames_in_flight == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D max_frames_in_flight must be at least 1.");
        }
        if (desc.color_format == aru::graphics::Format::Unknown) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D color_format must not be Unknown.");
        }
        if (!aru::graphics::isDepthFormat(desc.depth_format)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D depth_format must be a depth format.");
        }

        auto* raw_renderer = new (std::nothrow) Renderer3D();
        if (raw_renderer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfMemory, "Failed to allocate Renderer3D.");
        }

        auto renderer          = aru::base::adoptHandle(raw_renderer);
        renderer->color_format = desc.color_format;
        renderer->depth_format = desc.depth_format;

        // 1. Solid & optional wireframe mesh pipelines.
        {
            auto mesh_result = createMeshPipelines(device, desc.color_format, desc.depth_format, desc.mesh_spirv_words);
            if (!mesh_result) {
                return std::unexpected(std::move(mesh_result.error()));
            }
            renderer->solid_mesh_pipeline     = mesh_result->solid;
            renderer->wireframe_mesh_pipeline = mesh_result->wireframe;
        }

        // 2. Infinite grid pipeline.
        {
            auto grid_pipe_result = createGridPipeline(device, desc.color_format, desc.depth_format, desc.grid_spirv_words);
            if (!grid_pipe_result) {
                renderer->destroy(device);
                return std::unexpected(std::move(grid_pipe_result.error()));
            }
            renderer->grid_pipeline = *grid_pipe_result;
        }

        // 3. Gizmo overlay pipeline.
        {
            auto gizmo_pipe_result = createGizmoPipeline(device, desc.color_format, desc.depth_format, desc.gizmo_spirv_words);
            if (!gizmo_pipe_result) {
                renderer->destroy(device);
                return std::unexpected(std::move(gizmo_pipe_result.error()));
            }
            renderer->gizmo_pipeline = *gizmo_pipe_result;
        }

        // 4. Static GPU-only gizmo vertex buffer.
        {
            const auto gizmo_verts = buildGizmoVertices();
            const auto byte_size   = static_cast<uint64_t>(gizmo_verts.size()) * sizeof(GizmoVertex);

            const auto vb_desc = aru::graphics::BufferDesc{
                .size                = byte_size,
                .usage               = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Vertex} | aru::graphics::BufferUsageFlag::DeviceAddress | aru::graphics::BufferUsageFlag::TransferDst,
                .memory_usage        = aru::graphics::MemoryUsage::GpuOnly,
                .persistently_mapped = false
            };

            auto vb_result = device.createBuffer(vb_desc);
            if (!vb_result) {
                renderer->destroy(device);
                return std::unexpected(std::move(vb_result.error()));
            }
            renderer->gizmo_vertex_buffer = *vb_result;

            auto info_result = device.bufferInfo(renderer->gizmo_vertex_buffer);
            if (!info_result || info_result->device_address == 0u) {
                renderer->destroy(device);
                if (!info_result) {
                    return std::unexpected(std::move(info_result.error()));
                }
                return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Renderer3D gizmo vertex buffer returned null device address.");
            }
            renderer->gizmo_vertex_buffer_address = info_result->device_address;
            renderer->gizmo_vertex_count          = static_cast<uint32_t>(gizmo_verts.size());

            auto upload_result = device.uploadBufferData(
                renderer->gizmo_vertex_buffer,
                0u,
                std::as_bytes(std::span<const GizmoVertex>{gizmo_verts})
            );
            if (!upload_result) {
                renderer->destroy(device);
                return std::unexpected(std::move(upload_result.error()));
            }
        }

        // 5. Per-frame uniform/draw buffers.
        const auto initial_capacity = std::clamp(desc.initial_draw_capacity, 1u, max_draw_capacity);
        renderer->frame_buffers.reserve(desc.max_frames_in_flight);
        renderer->draw_buffers.reserve(desc.max_frames_in_flight);

        for (auto slot_index = uint32_t{0u}; slot_index < desc.max_frames_in_flight; ++slot_index) {
            auto frame_slot_result = allocateFrameSlot(device);
            if (!frame_slot_result) {
                renderer->destroy(device);
                return std::unexpected(std::move(frame_slot_result.error()));
            }
            renderer->frame_buffers.push_back(*frame_slot_result);

            auto draw_slot_result = allocateDrawSlot(device, initial_capacity);
            if (!draw_slot_result) {
                renderer->destroy(device);
                return std::unexpected(std::move(draw_slot_result.error()));
            }
            renderer->draw_buffers.push_back(*draw_slot_result);
        }

        renderer->queued_draws.reserve(initial_capacity);
        renderer->gpu_draw_items.reserve(initial_capacity);

        // 6. Optional directional shadow map pipeline & D32Sfloat bindless depth texture.
        if (!desc.shadow_spirv_words.empty()) {
            const auto shadow_res = std::clamp(desc.shadow_map_resolution, 256u, 4096u);
            auto shadow_pipe_res  = createShadowPipeline(device, desc.shadow_spirv_words);
            if (!shadow_pipe_res) {
                renderer->destroy(device);
                return std::unexpected(std::move(shadow_pipe_res.error()));
            }
            renderer->shadow_pipeline = *shadow_pipe_res;

            auto shadow_img_res = device.createImage(aru::graphics::ImageDesc{
                .extent = {.width = shadow_res, .height = shadow_res},
                .format = aru::graphics::Format::D32Sfloat,
                .usage  = aru::base::Flags<aru::graphics::ImageUsageFlag>{aru::graphics::ImageUsageFlag::DepthStencilAttachment} | aru::graphics::ImageUsageFlag::Sampled
            });
            if (!shadow_img_res) {
                renderer->destroy(device);
                return std::unexpected(std::move(shadow_img_res.error()));
            }
            renderer->shadow_image          = *shadow_img_res;
            renderer->shadow_map_resolution = shadow_res;
            renderer->shadow_image_layout   = aru::graphics::ImageLayout::Undefined;

            auto shadow_samp_res = device.createSampler(aru::graphics::SamplerDesc{
                .min_filter = aru::graphics::FilterMode::Nearest,
                .mag_filter = aru::graphics::FilterMode::Nearest,
                .address_u  = aru::graphics::AddressMode::ClampToEdge,
                .address_v  = aru::graphics::AddressMode::ClampToEdge
            });
            if (!shadow_samp_res) {
                renderer->destroy(device);
                return std::unexpected(std::move(shadow_samp_res.error()));
            }
            renderer->shadow_sampler = *shadow_samp_res;

            auto bindless_res = device.registerBindlessTexture(renderer->shadow_image, renderer->shadow_sampler);
            if (!bindless_res) {
                renderer->destroy(device);
                return std::unexpected(std::move(bindless_res.error()));
            }
            renderer->shadow_bindless_index = *bindless_res;
        }

        return renderer;
    }

    void Renderer3D::begin(const Camera3D& camera, const SceneLighting3D& lighting) noexcept {
        active_camera          = camera;
        active_lighting        = lighting;
        last_mesh_draw_count   = 0u;
        last_shadow_draw_count = 0u;
        draw_items_uploaded    = false;
        queued_draws.clear();
        gpu_draw_items.clear();
        in_frame = true;

        const auto view      = camera.viewMatrix();
        const auto vp        = camera.projectionMatrix() * view;
        const auto cam_pos   = camera.position();
        const auto light_vp  = computeDirectionalLightVp(lighting);
        const auto texel_sz  = (shadow_map_resolution > 0u) ? (1.0f / static_cast<float>(shadow_map_resolution)) : (1.0f / 2048.0f);
        const auto bias      = std::max(std::isfinite(lighting.shadow.depth_bias) ? lighting.shadow.depth_bias : 0.0015f, 0.0001f);
        const auto strength  = std::clamp(std::isfinite(lighting.shadow.shadow_strength) ? lighting.shadow.shadow_strength : 0.68f, 0.0f, 1.0f);
        const auto pl_count  = std::min(lighting.point_light_count, max_point_lights);

        active_frame_data = GpuFrame3D{
            .vp_col0                 = vp[0],
            .vp_col1                 = vp[1],
            .vp_col2                 = vp[2],
            .vp_col3                 = vp[3],
            .view_col0               = view[0],
            .view_col1               = view[1],
            .view_col2               = view[2],
            .view_col3               = view[3],
            .camera_pos_and_aspect   = {cam_pos.x, cam_pos.y, cam_pos.z, camera.aspectRatio()},
            .light_dir_and_intensity = {lighting.light_direction.x, lighting.light_direction.y, lighting.light_direction.z, lighting.light_intensity},
            .sky_color               = lighting.sky_color,
            .ground_color            = lighting.ground_color,
            .light_vp_col0           = light_vp[0],
            .light_vp_col1           = light_vp[1],
            .light_vp_col2           = light_vp[2],
            .light_vp_col3           = light_vp[3],
            .shadow_params           = {texel_sz, bias, strength, 0.0f},
            .shadow_bindless_index   = 0u,
            .point_light_count       = pl_count,
            .pad0                    = 0u,
            .pad1                    = 0u,
            .point_lights            = {}
        };
        for (auto i = uint32_t{0u}; i < pl_count; ++i) {
            const auto& pl = lighting.point_lights[i];
            active_frame_data.point_lights[i] = GpuPointLight3D{
                .position_and_radius = {pl.position.x, pl.position.y, pl.position.z, std::max(pl.radius, 0.0f)},
                .color_and_intensity = {pl.color.x, pl.color.y, pl.color.z, std::max(pl.intensity, 0.0f)}
            };
        }
    }

    void Renderer3D::drawMesh(const GpuMesh& mesh, const MeshDrawDesc& draw_desc) {
        if (!in_frame || !mesh.isValid()) {
            return;
        }
        if (gpu_draw_items.size() >= static_cast<size_t>(max_draw_capacity)) {
            return;
        }

        auto normal_col0 = aru::math::Vec4{};
        auto normal_col1 = aru::math::Vec4{};
        auto normal_col2 = aru::math::Vec4{};
        computeNormalColumns(draw_desc.model_matrix, normal_col0, normal_col1, normal_col2);

        const auto safe_roughness = std::clamp(std::isfinite(draw_desc.roughness) ? draw_desc.roughness : 0.65f, 0.05f, 1.0f);
        const auto safe_metallic  = std::clamp(std::isfinite(draw_desc.metallic) ? draw_desc.metallic : 0.0f, 0.0f, 1.0f);
        const auto safe_norm_str  = std::clamp(std::isfinite(draw_desc.normal_strength) ? draw_desc.normal_strength : 1.0f, 0.0f, 2.0f);
        const auto safe_uv_scale  = (std::isfinite(draw_desc.uv_scale) && draw_desc.uv_scale > 0.001f) ? draw_desc.uv_scale : 1.0f;

        const auto item_index = static_cast<uint32_t>(gpu_draw_items.size());
        gpu_draw_items.push_back(GpuMeshDrawItem{
            .model_col0              = draw_desc.model_matrix[0],
            .model_col1              = draw_desc.model_matrix[1],
            .model_col2              = draw_desc.model_matrix[2],
            .model_col3              = draw_desc.model_matrix[3],
            .normal_col0             = normal_col0,
            .normal_col1             = normal_col1,
            .normal_col2             = normal_col2,
            .base_color              = draw_desc.base_color,
            .rim_color_and_power     = {draw_desc.rim_color.x, draw_desc.rim_color.y, draw_desc.rim_color.z, draw_desc.rim_power},
            .albedo_texture_index    = draw_desc.albedo_texture_index,
            .normal_texture_index    = draw_desc.normal_texture_index,
            .roughness_texture_index = draw_desc.roughness_texture_index,
            .material_flags          = 0u,
            .material_params         = {safe_roughness, safe_metallic, safe_norm_str, safe_uv_scale}
        });

        queued_draws.push_back(QueuedMeshDraw{
            .index_buffer          = mesh.index_buffer,
            .vertex_buffer_address = mesh.vertex_buffer_address,
            .index_count           = mesh.index_count,
            .draw_item_index       = item_index
        });
    }

    void Renderer3D::end() noexcept {
        in_frame = false;
    }

    aru::base::Result<void> Renderer3D::uploadFrameData(aru::graphics::Device& device, uint32_t frame_slot) {
        if (frame_slot >= frame_buffers.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Renderer3D frame_slot is out of range.");
        }
        const auto& slot = frame_buffers[frame_slot];
        if (!slot.buffer.isValid() || !device.isBufferAlive(slot.buffer)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Renderer3D frame buffer is not valid.");
        }

        return device.writeBuffer(
            slot.buffer,
            0u,
            std::as_bytes(std::span<const GpuFrame3D, 1>{&active_frame_data, 1u})
        );
    }

    aru::base::Result<uint32_t> Renderer3D::flushShadowMap(
        aru::graphics::Device&              device,
        const aru::graphics::CommandBuffer& cmd,
        uint32_t                            frame_slot
    ) {
        if (frame_slot >= frame_buffers.size() || frame_slot >= draw_buffers.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Renderer3D frame_slot is out of range.");
        }
        if (!isShadowMapSupported() || !active_lighting.shadow.enabled || queued_draws.empty()) {
            active_frame_data.shadow_bindless_index = 0u;
            last_shadow_draw_count                  = 0u;
            return uploadFrameData(device, frame_slot).transform([]() noexcept { return uint32_t{0u}; });
        }
        if (!device.isPipelineAlive(shadow_pipeline)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Renderer3D shadow pipeline is expired.");
        }

        const auto draw_count = static_cast<uint32_t>(gpu_draw_items.size());
        auto&      draw_slot  = draw_buffers[frame_slot];
        if (!draw_items_uploaded) {
            if (draw_count > draw_slot.capacity_draws) {
                const auto doubled       = (draw_slot.capacity_draws <= max_draw_capacity / 2u) ? (draw_slot.capacity_draws * 2u) : max_draw_capacity;
                const auto next_capacity = std::max(doubled, draw_count);

                auto grown_slot = allocateDrawSlot(device, next_capacity);
                if (!grown_slot) {
                    return std::unexpected(std::move(grown_slot.error()));
                }
                if (draw_slot.buffer.isValid()) {
                    static_cast<void>(device.destroyBuffer(draw_slot.buffer));
                }
                draw_slot = *grown_slot;
            }
            auto write_result = device.writeBuffer(
                draw_slot.buffer,
                0u,
                std::as_bytes(std::span<const GpuMeshDrawItem>{gpu_draw_items})
            );
            if (!write_result) {
                return std::unexpected(std::move(write_result.error()));
            }
            draw_items_uploaded = true;
        }

        if (const auto to_depth = cmd.transitionImage(shadow_image, shadow_image_layout, aru::graphics::ImageLayout::DepthStencilAttachment); !to_depth) {
            return std::unexpected(to_depth.error());
        }

        const auto depth_attachment = aru::graphics::DepthAttachmentDesc{
            .load_op     = aru::graphics::LoadOp::Clear,
            .store_op    = aru::graphics::StoreOp::Store,
            .clear_value = aru::graphics::ClearDepthStencil{.depth = 1.0f, .stencil = 0u}
        };
        if (const auto begin_res = cmd.beginDepthRendering(shadow_image, depth_attachment); !begin_res) {
            return std::unexpected(begin_res.error());
        }

        const auto shadow_extent = aru::graphics::Extent2D{.width = shadow_map_resolution, .height = shadow_map_resolution};
        setFullViewportAndScissor(cmd, shadow_extent);
        if (const auto bind_res = cmd.bindGraphicsPipeline(shadow_pipeline); !bind_res) {
            cmd.endRendering();
            return std::unexpected(bind_res.error());
        }

        const auto frame_address      = frame_buffers[frame_slot].device_address;
        auto       bound_index_buffer = aru::graphics::BufferHandle{};
        auto       issued_draws       = uint32_t{0u};

        for (const auto& draw : queued_draws) {
            if (!draw.index_buffer.isValid() || draw.vertex_buffer_address == 0u || draw.index_count == 0u) {
                continue;
            }
            if (draw.index_buffer != bound_index_buffer) {
                if (const auto bind_ib = cmd.bindIndexBuffer(draw.index_buffer, 0u, aru::graphics::IndexType::Uint32); !bind_ib) {
                    cmd.endRendering();
                    return std::unexpected(bind_ib.error());
                }
                bound_index_buffer = draw.index_buffer;
            }

            const auto pc = MeshPushConstants{
                .frame_address    = frame_address,
                .draws_address    = draw_slot.device_address,
                .vertices_address = draw.vertex_buffer_address,
                .draw_index       = draw.draw_item_index,
                .pad0             = 0u
            };
            if (const auto push_res = cmd.pushConstants(
                    shadow_pipeline,
                    aru::graphics::ShaderStageFlag::Vertex,
                    0u,
                    std::as_bytes(std::span<const MeshPushConstants, 1>{&pc, 1u})
                ); !push_res) {
                cmd.endRendering();
                return std::unexpected(push_res.error());
            }

            cmd.drawIndexed(draw.index_count);
            ++issued_draws;
        }

        cmd.endRendering();
        if (const auto to_read = cmd.transitionImage(shadow_image, aru::graphics::ImageLayout::DepthStencilAttachment, aru::graphics::ImageLayout::ShaderReadOnly); !to_read) {
            return std::unexpected(to_read.error());
        }
        shadow_image_layout                     = aru::graphics::ImageLayout::ShaderReadOnly;
        active_frame_data.shadow_bindless_index = shadow_bindless_index;
        if (const auto frame_up = uploadFrameData(device, frame_slot); !frame_up) {
            return std::unexpected(frame_up.error());
        }

        last_shadow_draw_count = issued_draws;
        return issued_draws;
    }

    aru::base::Result<uint32_t> Renderer3D::flushMeshes(
        aru::graphics::Device&              device,
        const aru::graphics::CommandBuffer& cmd,
        uint32_t                            frame_slot,
        aru::graphics::Extent2D             target_extent,
        bool                                wireframe
    ) {
        const auto target_pipeline = wireframe ? wireframe_mesh_pipeline : solid_mesh_pipeline;
        if (!target_pipeline.isValid()) {
            return aru::base::makeUnexpected(
                wireframe ? aru::base::ErrorCode::NotSupported : aru::base::ErrorCode::InvalidHandle,
                wireframe ? "Wireframe mesh pipeline is not supported on this device." : "Renderer3D solid mesh pipeline is not valid."
            );
        }
        if (!device.isPipelineAlive(target_pipeline)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Renderer3D mesh pipeline is expired.");
        }
        if (frame_slot >= frame_buffers.size() || frame_slot >= draw_buffers.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Renderer3D frame_slot is out of range.");
        }

        if (queued_draws.empty() || target_extent.width == 0u || target_extent.height == 0u) {
            last_mesh_draw_count = 0u;
            return 0u;
        }

        const auto draw_count = static_cast<uint32_t>(gpu_draw_items.size());
        auto&      draw_slot  = draw_buffers[frame_slot];

        if (!draw_items_uploaded) {
            if (draw_count > draw_slot.capacity_draws) {
                const auto doubled       = (draw_slot.capacity_draws <= max_draw_capacity / 2u) ? (draw_slot.capacity_draws * 2u) : max_draw_capacity;
                const auto next_capacity = std::max(doubled, draw_count);

                auto grown_slot = allocateDrawSlot(device, next_capacity);
                if (!grown_slot) {
                    return std::unexpected(std::move(grown_slot.error()));
                }
                if (draw_slot.buffer.isValid()) {
                    static_cast<void>(device.destroyBuffer(draw_slot.buffer));
                }
                draw_slot = *grown_slot;
            }

            auto write_result = device.writeBuffer(
                draw_slot.buffer,
                0u,
                std::as_bytes(std::span<const GpuMeshDrawItem>{gpu_draw_items})
            );
            if (!write_result) {
                return std::unexpected(std::move(write_result.error()));
            }
            draw_items_uploaded = true;
        }

        setFullViewportAndScissor(cmd, target_extent);
        auto bind_pipe_result = cmd.bindGraphicsPipeline(target_pipeline);
        if (!bind_pipe_result) {
            return std::unexpected(std::move(bind_pipe_result.error()));
        }

        const auto frame_address      = frame_buffers[frame_slot].device_address;
        auto       bound_index_buffer = aru::graphics::BufferHandle{};
        auto       issued_draws       = uint32_t{0u};

        for (const auto& draw : queued_draws) {
            if (!draw.index_buffer.isValid() || draw.vertex_buffer_address == 0u || draw.index_count == 0u) {
                continue;
            }
            if (draw.index_buffer != bound_index_buffer) {
                auto bind_ib_result = cmd.bindIndexBuffer(draw.index_buffer, 0u, aru::graphics::IndexType::Uint32);
                if (!bind_ib_result) {
                    return std::unexpected(std::move(bind_ib_result.error()));
                }
                bound_index_buffer = draw.index_buffer;
            }

            const auto pc = MeshPushConstants{
                .frame_address    = frame_address,
                .draws_address    = draw_slot.device_address,
                .vertices_address = draw.vertex_buffer_address,
                .draw_index       = draw.draw_item_index,
                .pad0             = 0u
            };
            auto push_result = cmd.pushConstants(
                target_pipeline,
                aru::graphics::ShaderStageFlag::AllGraphics,
                0u,
                std::as_bytes(std::span<const MeshPushConstants, 1>{&pc, 1u})
            );
            if (!push_result) {
                return std::unexpected(std::move(push_result.error()));
            }

            cmd.drawIndexed(draw.index_count);
            ++issued_draws;
        }

        last_mesh_draw_count = issued_draws;
        return issued_draws;
    }

    aru::base::Result<uint32_t> Renderer3D::flushGrid(
        const aru::graphics::CommandBuffer& cmd,
        uint32_t                            frame_slot,
        aru::graphics::Extent2D             target_extent,
        const Grid3DDesc&                   grid_desc
    ) {
        if (!grid_pipeline.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Renderer3D grid pipeline is not valid.");
        }
        if (frame_slot >= frame_buffers.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Renderer3D frame_slot is out of range.");
        }
        if (target_extent.width == 0u || target_extent.height == 0u) {
            return 0u;
        }

        setFullViewportAndScissor(cmd, target_extent);
        auto bind_result = cmd.bindGraphicsPipeline(grid_pipeline);
        if (!bind_result) {
            return std::unexpected(std::move(bind_result.error()));
        }

        const auto pc = GridPushConstants{
            .frame_address  = frame_buffers[frame_slot].device_address,
            .grid_spacing   = grid_desc.grid_spacing,
            .major_interval = grid_desc.major_interval,
            .fade_distance  = grid_desc.fade_distance,
            .grid_extent    = grid_desc.grid_extent,
            .axis_width     = grid_desc.axis_width,
            .opacity        = grid_desc.opacity
        };
        auto push_result = cmd.pushConstants(
            grid_pipeline,
            aru::graphics::ShaderStageFlag::AllGraphics,
            0u,
            std::as_bytes(std::span<const GridPushConstants, 1>{&pc, 1u})
        );
        if (!push_result) {
            return std::unexpected(std::move(push_result.error()));
        }

        cmd.draw(6u);
        return 1u;
    }

    aru::base::Result<uint32_t> Renderer3D::flushGizmo(
        const aru::graphics::CommandBuffer& cmd,
        uint32_t                            frame_slot,
        aru::graphics::Extent2D             target_extent,
        const Gizmo3DDesc&                  gizmo_desc
    ) {
        if (!gizmo_pipeline.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Renderer3D gizmo pipeline is not valid.");
        }
        if (gizmo_vertex_buffer_address == 0u || gizmo_vertex_count == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Renderer3D gizmo geometry buffer is not initialized.");
        }
        if (frame_slot >= frame_buffers.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Renderer3D frame_slot is out of range.");
        }
        if (target_extent.width == 0u || target_extent.height == 0u || (!gizmo_desc.draw_world_gizmo && !gizmo_desc.draw_corner_triad)) {
            return 0u;
        }

        setFullViewportAndScissor(cmd, target_extent);
        auto bind_result = cmd.bindGraphicsPipeline(gizmo_pipeline);
        if (!bind_result) {
            return std::unexpected(std::move(bind_result.error()));
        }

        const auto frame_address = frame_buffers[frame_slot].device_address;
        auto       issued_draws  = uint32_t{0u};

        if (gizmo_desc.draw_world_gizmo) {
            const auto world_scale = std::max(active_camera.safeDistance() * std::max(gizmo_desc.world_scale_factor, 0.01f), 0.1f);
            const auto pc          = GizmoPushConstants{
                .frame_address    = frame_address,
                .vertices_address = gizmo_vertex_buffer_address,
                .origin_and_scale = {gizmo_desc.origin.x, gizmo_desc.origin.y, gizmo_desc.origin.z, world_scale},
                .corner_rect      = {gizmo_desc.corner_ndc_x, gizmo_desc.corner_ndc_y, gizmo_desc.corner_half_size, 0.0f},
                .mode             = 0u,
                .highlighted_axis = gizmo_desc.highlighted_axis,
                .pad1             = 0u,
                .pad2             = 0u
            };
            auto push_result = cmd.pushConstants(
                gizmo_pipeline,
                aru::graphics::ShaderStageFlag::Vertex,
                0u,
                std::as_bytes(std::span<const GizmoPushConstants, 1>{&pc, 1u})
            );
            if (!push_result) {
                return std::unexpected(std::move(push_result.error()));
            }
            cmd.draw(gizmo_vertex_count);
            ++issued_draws;
        }

        if (gizmo_desc.draw_corner_triad) {
            const auto pc = GizmoPushConstants{
                .frame_address    = frame_address,
                .vertices_address = gizmo_vertex_buffer_address,
                .origin_and_scale = {gizmo_desc.origin.x, gizmo_desc.origin.y, gizmo_desc.origin.z, 1.0f},
                .corner_rect      = {gizmo_desc.corner_ndc_x, gizmo_desc.corner_ndc_y, gizmo_desc.corner_half_size, 0.0f},
                .mode             = 1u,
                .highlighted_axis = 0u,
                .pad1             = 0u,
                .pad2             = 0u
            };
            auto push_result = cmd.pushConstants(
                gizmo_pipeline,
                aru::graphics::ShaderStageFlag::Vertex,
                0u,
                std::as_bytes(std::span<const GizmoPushConstants, 1>{&pc, 1u})
            );
            if (!push_result) {
                return std::unexpected(std::move(push_result.error()));
            }
            cmd.draw(gizmo_vertex_count);
            ++issued_draws;
        }

        return issued_draws;
    }

    aru::base::Result<void> Renderer3D::reloadPipelines(
        aru::graphics::Device&                  device,
        const Renderer3DReloadDesc&             desc,
        const aru::graphics::TimelineSemaphore& retire_timeline,
        uint64_t                                retire_value
    ) {
        if (!retire_timeline.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D reload requires a valid retire_timeline.");
        }
        if (color_format == aru::graphics::Format::Unknown || !aru::graphics::isDepthFormat(depth_format)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D color/depth format is not initialized.");
        }

        const auto reload_mesh   = !desc.mesh_spirv_words.empty();
        const auto reload_grid   = !desc.grid_spirv_words.empty();
        const auto reload_gizmo  = !desc.gizmo_spirv_words.empty();
        const auto reload_shadow = !desc.shadow_spirv_words.empty() && shadow_pipeline.isValid();
        if (!reload_mesh && !reload_grid && !reload_gizmo && !reload_shadow) {
            return {};
        }

        auto new_mesh   = MeshPipelinesResult{};
        auto new_grid   = aru::graphics::PipelineHandle{};
        auto new_gizmo  = aru::graphics::PipelineHandle{};
        auto new_shadow = aru::graphics::PipelineHandle{};

        const auto destroy_new_pipelines = [&]() noexcept {
            if (new_shadow.isValid()) {
                static_cast<void>(device.destroyPipeline(new_shadow));
                new_shadow = {};
            }
            if (new_gizmo.isValid()) {
                static_cast<void>(device.destroyPipeline(new_gizmo));
                new_gizmo = {};
            }
            if (new_grid.isValid()) {
                static_cast<void>(device.destroyPipeline(new_grid));
                new_grid = {};
            }
            if (new_mesh.wireframe.isValid()) {
                static_cast<void>(device.destroyPipeline(new_mesh.wireframe));
                new_mesh.wireframe = {};
            }
            if (new_mesh.solid.isValid()) {
                static_cast<void>(device.destroyPipeline(new_mesh.solid));
                new_mesh.solid = {};
            }
        };

        if (reload_mesh) {
            auto mesh_result = createMeshPipelines(device, color_format, depth_format, desc.mesh_spirv_words);
            if (!mesh_result) {
                destroy_new_pipelines();
                return std::unexpected(std::move(mesh_result.error()));
            }
            new_mesh = *mesh_result;
        }

        if (reload_grid) {
            auto grid_result = createGridPipeline(device, color_format, depth_format, desc.grid_spirv_words);
            if (!grid_result) {
                destroy_new_pipelines();
                return std::unexpected(std::move(grid_result.error()));
            }
            new_grid = *grid_result;
        }

        if (reload_gizmo) {
            auto gizmo_result = createGizmoPipeline(device, color_format, depth_format, desc.gizmo_spirv_words);
            if (!gizmo_result) {
                destroy_new_pipelines();
                return std::unexpected(std::move(gizmo_result.error()));
            }
            new_gizmo = *gizmo_result;
        }

        if (reload_shadow) {
            auto shadow_result = createShadowPipeline(device, desc.shadow_spirv_words);
            if (!shadow_result) {
                destroy_new_pipelines();
                return std::unexpected(std::move(shadow_result.error()));
            }
            new_shadow = *shadow_result;
        }

        auto to_retire    = std::array<aru::graphics::PipelineHandle, 5>{};
        auto retire_count = size_t{0u};
        if (reload_mesh) {
            if (solid_mesh_pipeline.isValid()) {
                to_retire[retire_count++] = solid_mesh_pipeline;
            }
            if (wireframe_mesh_pipeline.isValid()) {
                to_retire[retire_count++] = wireframe_mesh_pipeline;
            }
        }
        if (reload_grid && grid_pipeline.isValid()) {
            to_retire[retire_count++] = grid_pipeline;
        }
        if (reload_gizmo && gizmo_pipeline.isValid()) {
            to_retire[retire_count++] = gizmo_pipeline;
        }
        if (reload_shadow && shadow_pipeline.isValid()) {
            to_retire[retire_count++] = shadow_pipeline;
        }

        for (auto i = size_t{0u}; i < retire_count; ++i) {
            if (!device.isPipelineAlive(to_retire[i])) {
                destroy_new_pipelines();
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Existing Renderer3D pipeline handle is invalid or expired.");
            }
        }

        for (auto i = size_t{0u}; i < retire_count; ++i) {
            auto defer_result = device.deferDestroyPipeline(to_retire[i], retire_timeline, retire_value);
            if (!defer_result) {
                destroy_new_pipelines();
                return std::unexpected(std::move(defer_result.error()));
            }
        }

        if (reload_mesh) {
            solid_mesh_pipeline     = new_mesh.solid;
            wireframe_mesh_pipeline = new_mesh.wireframe;
        }
        if (reload_grid) {
            grid_pipeline = new_grid;
        }
        if (reload_gizmo) {
            gizmo_pipeline = new_gizmo;
        }
        if (reload_shadow) {
            shadow_pipeline = new_shadow;
        }

        return {};
    }

    bool Renderer3D::isWireframeSupported() const noexcept {
        return wireframe_mesh_pipeline.isValid();
    }

    bool Renderer3D::isShadowMapSupported() const noexcept {
        return shadow_pipeline.isValid() && shadow_image.isValid() && shadow_sampler.isValid() &&
               shadow_bindless_index != aru::graphics::invalid_bindless_index && shadow_map_resolution > 0u;
    }

    uint32_t Renderer3D::queuedMeshCount() const noexcept {
        return static_cast<uint32_t>(queued_draws.size());
    }

    uint32_t Renderer3D::lastMeshDrawCalls() const noexcept {
        return last_mesh_draw_count;
    }

    uint32_t Renderer3D::lastShadowDrawCalls() const noexcept {
        return last_shadow_draw_count;
    }

    void Renderer3D::destroy(aru::graphics::Device& device) noexcept {
        if (shadow_bindless_index != aru::graphics::invalid_bindless_index) {
            static_cast<void>(device.unregisterBindlessTexture(shadow_bindless_index));
            shadow_bindless_index = aru::graphics::invalid_bindless_index;
        }
        if (shadow_sampler.isValid()) {
            static_cast<void>(device.destroySampler(shadow_sampler));
            shadow_sampler = {};
        }
        if (shadow_image.isValid()) {
            static_cast<void>(device.destroyImage(shadow_image));
            shadow_image = {};
        }
        shadow_map_resolution = 0u;
        shadow_image_layout   = aru::graphics::ImageLayout::Undefined;
        if (shadow_pipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(shadow_pipeline));
            shadow_pipeline = {};
        }
        for (auto& slot : draw_buffers) {
            if (slot.buffer.isValid()) {
                static_cast<void>(device.destroyBuffer(slot.buffer));
            }
        }
        draw_buffers.clear();

        for (auto& slot : frame_buffers) {
            if (slot.buffer.isValid()) {
                static_cast<void>(device.destroyBuffer(slot.buffer));
            }
        }
        frame_buffers.clear();

        if (gizmo_vertex_buffer.isValid()) {
            static_cast<void>(device.destroyBuffer(gizmo_vertex_buffer));
            gizmo_vertex_buffer = {};
        }
        gizmo_vertex_buffer_address = 0u;
        gizmo_vertex_count          = 0u;

        if (gizmo_pipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(gizmo_pipeline));
            gizmo_pipeline = {};
        }
        if (grid_pipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(grid_pipeline));
            grid_pipeline = {};
        }
        if (wireframe_mesh_pipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(wireframe_mesh_pipeline));
            wireframe_mesh_pipeline = {};
        }
        if (solid_mesh_pipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(solid_mesh_pipeline));
            solid_mesh_pipeline = {};
        }

        queued_draws.clear();
        gpu_draw_items.clear();
        last_mesh_draw_count = 0u;
        in_frame             = false;
    }
}
