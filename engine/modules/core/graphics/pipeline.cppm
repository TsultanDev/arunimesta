module;
#include <cstdint>
#include <span>

export module aru.core:graphics.Pipeline;

import :base.Types;
import :base.Flags;
import :base.Pool;
import :graphics.Types;
import :graphics.Shader;

export namespace aru::graphics {
    struct PipelineTag {};

    using PipelineHandle = aru::base::GenerationalHandle<PipelineTag>;

    enum class PrimitiveTopology : uint32_t {
        TriangleList  = 0,
        TriangleStrip = 1,
        LineList      = 2,
        PointList     = 3
    };

    enum class PolygonMode : uint32_t {
        Fill = 0,
        Line = 1
    };

    enum class CullMode : uint32_t {
        None  = 0,
        Front = 1,
        Back  = 2
    };

    enum class FrontFace : uint32_t {
        CounterClockwise = 0,
        Clockwise        = 1
    };

    enum class BlendMode : uint32_t {
        Opaque     = 0,
        AlphaBlend = 1,
        Additive   = 2
    };

    struct PushConstantRange {
        aru::base::Flags<ShaderStageFlag> stages{ShaderStageFlag::AllGraphics};
        uint32_t                          offset{0u};
        uint32_t                          size{0u};
    };

    struct GraphicsPipelineDesc {
        ShaderStageDesc                    vertex_stage{.shader = {}, .stage = ShaderStageFlag::Vertex, .entry_point = "vsMain"};
        ShaderStageDesc                    fragment_stage{.shader = {}, .stage = ShaderStageFlag::Fragment, .entry_point = "fsMain"};
        std::span<const Format>            color_attachment_formats{};
        Format                             depth_attachment_format{Format::Unknown};
        std::span<const PushConstantRange> push_constant_ranges{};
        PrimitiveTopology                  topology{PrimitiveTopology::TriangleList};
        PolygonMode                        polygon_mode{PolygonMode::Fill};
        CullMode                           cull_mode{CullMode::None};
        FrontFace                          front_face{FrontFace::CounterClockwise};
        BlendMode                          blend_mode{BlendMode::Opaque};
        bool                               use_bindless_textures{false};
        bool                               depth_test_enable{true};
        bool                               depth_write_enable{true};
        CompareOp                          depth_compare_op{CompareOp::LessOrEqual};
        bool                               depth_bias_enable{false};
        float                              depth_bias_constant_factor{0.0f};
        float                              depth_bias_slope_factor{0.0f};
    };
}

namespace aru::graphics {
    struct PipelineRecord {
        uint64_t native_pipeline{0u};
        uint64_t native_layout{0u};
        uint32_t max_push_constant_size{0u};
        uint32_t push_constant_stage_mask{0u};
        bool     uses_bindless_textures{false};
    };

    struct PendingPipelineDestroy {
        uint64_t native_pipeline{0u};
        uint64_t native_layout{0u};
        uint32_t timeline_id{0u};
        uint64_t retire_value{0u};
    };
}
