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
        AlphaBlend = 1
    };

    struct PushConstantRange {
        aru::base::Flags<ShaderStageFlag> stages{ShaderStageFlag::AllGraphics};
        uint32_t                          offset{0u};
        uint32_t                          size{0u};
    };

    struct GraphicsPipelineDesc {
        ShaderStageDesc                    vertexStage{.shader = {}, .stage = ShaderStageFlag::Vertex, .entryPoint = "vsMain"};
        ShaderStageDesc                    fragmentStage{.shader = {}, .stage = ShaderStageFlag::Fragment, .entryPoint = "fsMain"};
        std::span<const Format>            colorAttachmentFormats{};
        Format                             depthAttachmentFormat{Format::Unknown};
        std::span<const PushConstantRange> pushConstantRanges{};
        PrimitiveTopology                  topology{PrimitiveTopology::TriangleList};
        PolygonMode                        polygonMode{PolygonMode::Fill};
        CullMode                           cullMode{CullMode::None};
        FrontFace                          frontFace{FrontFace::CounterClockwise};
        BlendMode                          blendMode{BlendMode::Opaque};
        bool                               useBindlessTextures{false};
        bool                               depthTestEnable{true};
        bool                               depthWriteEnable{true};
        CompareOp                          depthCompareOp{CompareOp::LessOrEqual};
    };
}

namespace aru::graphics {
    struct PipelineRecord {
        uint64_t nativePipeline{0u};
        uint64_t nativeLayout{0u};
        uint32_t maxPushConstantSize{0u};
        uint32_t pushConstantStageMask{0u};
        bool     usesBindlessTextures{false};
    };

    struct PendingPipelineDestroy {
        uint64_t nativePipeline{0u};
        uint64_t nativeLayout{0u};
        uint32_t timelineId{0u};
        uint64_t retireValue{0u};
    };
}
