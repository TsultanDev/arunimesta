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
        uint64_t frameAddress{0u};
        uint64_t drawsAddress{0u};
        uint64_t verticesAddress{0u};
        uint32_t drawIndex{0u};
        uint32_t pad0{0u};
    };

    static_assert(sizeof(MeshPushConstants) == 32u);
    static_assert(std::is_trivially_copyable_v<MeshPushConstants>);

    struct GridPushConstants {
        uint64_t frameAddress{0u};
        float    gridSpacing{1.0f};
        float    majorInterval{5.0f};
        float    fadeDistance{36.0f};
        float    gridExtent{64.0f};
        float    axisWidth{1.6f};
        float    opacity{0.72f};
    };

    static_assert(sizeof(GridPushConstants) == 32u);
    static_assert(std::is_trivially_copyable_v<GridPushConstants>);

    struct GizmoPushConstants {
        uint64_t        frameAddress{0u};
        uint64_t        verticesAddress{0u};
        aru::math::Vec4 originAndScale{};
        aru::math::Vec4 cornerRect{};
        uint32_t        mode{0u};
        uint32_t        highlightedAxis{0u};
        uint32_t        pad1{0u};
        uint32_t        pad2{0u};
    };

    static_assert(sizeof(GizmoPushConstants) == 64u);
    static_assert(std::is_trivially_copyable_v<GizmoPushConstants>);

    inline constexpr uint32_t maxDrawCapacity = 1u << 22u;

    void computeNormalColumns(
        const aru::math::Mat4& model,
        aru::math::Vec4&       outCol0,
        aru::math::Vec4&       outCol1,
        aru::math::Vec4&       outCol2
    ) noexcept {
        const aru::math::Vec3 c0{model[0].x, model[0].y, model[0].z};
        const aru::math::Vec3 c1{model[1].x, model[1].y, model[1].z};
        const aru::math::Vec3 c2{model[2].x, model[2].y, model[2].z};

        const aru::math::Vec3 cof0 = aru::math::cross(c1, c2);
        const aru::math::Vec3 cof1 = aru::math::cross(c2, c0);
        const aru::math::Vec3 cof2 = aru::math::cross(c0, c1);
        const float           det  = aru::math::dot(c0, cof0);

        if (!std::isfinite(det) || std::abs(det) <= 1.0e-8f) {
            outCol0 = {c0.x, c0.y, c0.z, 0.0f};
            outCol1 = {c1.x, c1.y, c1.z, 0.0f};
            outCol2 = {c2.x, c2.y, c2.z, 0.0f};
            return;
        }

        const float invDet = 1.0f / det;
        outCol0            = {cof0.x * invDet, cof0.y * invDet, cof0.z * invDet, 0.0f};
        outCol1            = {cof1.x * invDet, cof1.y * invDet, cof1.z * invDet, 0.0f};
        outCol2            = {cof2.x * invDet, cof2.y * invDet, cof2.z * invDet, 0.0f};
    }

    void appendGizmoTri(
        std::vector<aru::render3d::GizmoVertex>& out,
        const aru::math::Vec3&                   p0,
        const aru::math::Vec3&                   p1,
        const aru::math::Vec3&                   p2,
        const aru::math::Vec4&                   color,
        float                                    axisTag = 0.0f
    ) {
        out.push_back(aru::render3d::GizmoVertex{.posAndPad = {p0.x, p0.y, p0.z, axisTag}, .color = color});
        out.push_back(aru::render3d::GizmoVertex{.posAndPad = {p1.x, p1.y, p1.z, axisTag}, .color = color});
        out.push_back(aru::render3d::GizmoVertex{.posAndPad = {p2.x, p2.y, p2.z, axisTag}, .color = color});
    }

    void appendGizmoQuad(
        std::vector<aru::render3d::GizmoVertex>& out,
        const aru::math::Vec3&                   p0,
        const aru::math::Vec3&                   p1,
        const aru::math::Vec3&                   p2,
        const aru::math::Vec3&                   p3,
        const aru::math::Vec4&                   color,
        float                                    axisTag = 0.0f
    ) {
        appendGizmoTri(out, p0, p1, p2, color, axisTag);
        appendGizmoTri(out, p0, p2, p3, color, axisTag);
    }

    void appendAxisArrow(
        std::vector<aru::render3d::GizmoVertex>& out,
        const aru::math::Vec3&                   axis,
        const aru::math::Vec3&                   u,
        const aru::math::Vec3&                   v,
        const aru::math::Vec4&                   brightColor,
        const aru::math::Vec4&                   darkColor,
        float                                    axisTag
    ) {
        constexpr float shaftRadius = 0.028f;
        constexpr float shaftStart  = 0.045f;
        constexpr float shaftEnd    = 0.72f;
        constexpr float headRadius  = 0.082f;
        constexpr float headTip     = 0.98f;

        const std::array<aru::math::Vec3, 4> shaftOffsets{
            (u + v) * shaftRadius,
            (-u + v) * shaftRadius,
            (-u - v) * shaftRadius,
            (u - v) * shaftRadius
        };
        const std::array<aru::math::Vec3, 4> headOffsets{
            (u + v) * headRadius,
            (-u + v) * headRadius,
            (-u - v) * headRadius,
            (u - v) * headRadius
        };

        const aru::math::Vec3 s0 = axis * shaftStart;
        const aru::math::Vec3 s1 = axis * shaftEnd;
        const aru::math::Vec3 tip = axis * headTip;

        for (size_t i = 0u; i < 4u; ++i) {
            const size_t           next      = (i + 1u) % 4u;
            const aru::math::Vec4& sideColor = ((i % 2u) == 0u) ? brightColor : darkColor;
            appendGizmoQuad(
                out,
                s0 + shaftOffsets[i],
                s0 + shaftOffsets[next],
                s1 + shaftOffsets[next],
                s1 + shaftOffsets[i],
                sideColor,
                axisTag
            );
            appendGizmoTri(out, s1 + headOffsets[i], s1 + headOffsets[next], tip, sideColor, axisTag);
        }

        appendGizmoQuad(
            out,
            s1 + headOffsets[0],
            s1 + headOffsets[3],
            s1 + headOffsets[2],
            s1 + headOffsets[1],
            darkColor,
            axisTag
        );
    }

    [[nodiscard]] std::vector<aru::render3d::GizmoVertex> buildGizmoVertices() {
        std::vector<aru::render3d::GizmoVertex> verts{};
        verts.reserve(180u);

        const aru::math::Vec4 xBright{0.937f, 0.267f, 0.267f, 1.0f};
        const aru::math::Vec4 xDark{0.720f, 0.160f, 0.160f, 1.0f};
        const aru::math::Vec4 yBright{0.133f, 0.773f, 0.369f, 1.0f};
        const aru::math::Vec4 yDark{0.085f, 0.560f, 0.260f, 1.0f};
        const aru::math::Vec4 zBright{0.231f, 0.510f, 0.965f, 1.0f};
        const aru::math::Vec4 zDark{0.135f, 0.345f, 0.740f, 1.0f};

        appendAxisArrow(verts, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, xBright, xDark, 1.0f);
        appendAxisArrow(verts, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, yBright, yDark, 2.0f);
        appendAxisArrow(verts, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, zBright, zDark, 3.0f);

        // Center plane handle quads (XY -> blue, XZ -> green, YZ -> red).
        constexpr float p0 = 0.12f;
        constexpr float p1 = 0.28f;
        appendGizmoQuad(verts, {p0, p0, 0.0f}, {p1, p0, 0.0f}, {p1, p1, 0.0f}, {p0, p1, 0.0f}, {0.231f, 0.510f, 0.965f, 0.52f});
        appendGizmoQuad(verts, {p0, 0.0f, p0}, {p1, 0.0f, p0}, {p1, 0.0f, p1}, {p0, 0.0f, p1}, {0.133f, 0.773f, 0.369f, 0.52f});
        appendGizmoQuad(verts, {0.0f, p0, p0}, {0.0f, p1, p0}, {0.0f, p1, p1}, {0.0f, p0, p1}, {0.937f, 0.267f, 0.267f, 0.52f});

        // Origin cube anchor.
        constexpr float c = 0.048f;
        const aru::math::Vec4 originColor{0.92f, 0.94f, 0.97f, 1.0f};
        appendGizmoQuad(verts, {-c, -c, c}, {c, -c, c}, {c, c, c}, {-c, c, c}, originColor);
        appendGizmoQuad(verts, {c, -c, -c}, {-c, -c, -c}, {-c, c, -c}, {c, c, -c}, originColor);
        appendGizmoQuad(verts, {c, -c, c}, {c, -c, -c}, {c, c, -c}, {c, c, c}, originColor);
        appendGizmoQuad(verts, {-c, -c, -c}, {-c, -c, c}, {-c, c, c}, {-c, c, -c}, originColor);
        appendGizmoQuad(verts, {-c, c, c}, {c, c, c}, {c, c, -c}, {-c, c, -c}, originColor);
        appendGizmoQuad(verts, {-c, -c, -c}, {c, -c, -c}, {c, -c, c}, {-c, -c, c}, originColor);

        return verts;
    }

    [[nodiscard]] aru::base::Result<aru::render3d::FrameBufferSlot> allocateFrameSlot(aru::graphics::handle::Device& device) {
        const aru::graphics::BufferDesc bufDesc{
            .size               = sizeof(aru::render3d::GpuFrame3D),
            .usage              = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Uniform} | aru::graphics::BufferUsageFlag::Storage | aru::graphics::BufferUsageFlag::DeviceAddress,
            .memoryUsage        = aru::graphics::MemoryUsage::CpuToGpu,
            .persistentlyMapped = true
        };
        auto bufferResult = device.createBuffer(bufDesc);
        if (!bufferResult) {
            return std::unexpected(std::move(bufferResult.error()));
        }
        const aru::graphics::BufferHandle buffer = *bufferResult;

        auto infoResult = device.bufferInfo(buffer);
        if (!infoResult || infoResult->deviceAddress == 0u) {
            static_cast<void>(device.destroyBuffer(buffer));
            if (!infoResult) {
                return std::unexpected(std::move(infoResult.error()));
            }
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Renderer3D frame buffer returned null device address.");
        }

        return aru::render3d::FrameBufferSlot{
            .buffer        = buffer,
            .deviceAddress = infoResult->deviceAddress
        };
    }

    [[nodiscard]] aru::base::Result<aru::render3d::DrawBufferSlot> allocateDrawSlot(
        aru::graphics::handle::Device& device,
        uint32_t                       capacityDraws
    ) {
        if (capacityDraws == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D draw buffer capacity must be greater than zero.");
        }

        const uint64_t stride = sizeof(aru::render3d::GpuMeshDrawItem);
        if (static_cast<uint64_t>(capacityDraws) > std::numeric_limits<uint64_t>::max() / stride) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Renderer3D draw buffer byte size overflow.");
        }

        const aru::graphics::BufferDesc bufDesc{
            .size               = static_cast<uint64_t>(capacityDraws) * stride,
            .usage              = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Storage} | aru::graphics::BufferUsageFlag::DeviceAddress,
            .memoryUsage        = aru::graphics::MemoryUsage::CpuToGpu,
            .persistentlyMapped = true
        };
        auto bufferResult = device.createBuffer(bufDesc);
        if (!bufferResult) {
            return std::unexpected(std::move(bufferResult.error()));
        }
        const aru::graphics::BufferHandle buffer = *bufferResult;

        auto infoResult = device.bufferInfo(buffer);
        if (!infoResult || infoResult->deviceAddress == 0u) {
            static_cast<void>(device.destroyBuffer(buffer));
            if (!infoResult) {
                return std::unexpected(std::move(infoResult.error()));
            }
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Renderer3D draw buffer returned null device address.");
        }

        return aru::render3d::DrawBufferSlot{
            .buffer        = buffer,
            .deviceAddress = infoResult->deviceAddress,
            .capacityDraws = capacityDraws
        };
    }

    void setFullViewportAndScissor(const aru::graphics::handle::CommandBuffer& cmd, aru::graphics::Extent2D extent) noexcept {
        cmd.setViewport(aru::graphics::Viewport{
            .x        = 0.0f,
            .y        = 0.0f,
            .width    = static_cast<float>(extent.width),
            .height   = static_cast<float>(extent.height),
            .minDepth = 0.0f,
            .maxDepth = 1.0f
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
        aru::graphics::handle::Device& device,
        aru::graphics::Format          colorFormat,
        aru::graphics::Format          depthFormat,
        std::span<const uint32_t>      meshSpirvWords
    ) {
        auto meshShaderResult = device.createShader(aru::graphics::ShaderDesc{.spirvWords = meshSpirvWords});
        if (!meshShaderResult) {
            return std::unexpected(std::move(meshShaderResult.error()));
        }
        const aru::graphics::ShaderHandle meshShader = *meshShaderResult;

        const std::array<aru::graphics::Format, 1> colorFormats{colorFormat};
        const std::array<aru::graphics::PushConstantRange, 1> meshPushRanges{
            aru::graphics::PushConstantRange{
                .stages = aru::graphics::ShaderStageFlag::AllGraphics,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(MeshPushConstants))
            }
        };

        aru::graphics::GraphicsPipelineDesc solidDesc{};
        solidDesc.vertexStage            = {.shader = meshShader, .stage = aru::graphics::ShaderStageFlag::Vertex, .entryPoint = "vsMain"};
        solidDesc.fragmentStage          = {.shader = meshShader, .stage = aru::graphics::ShaderStageFlag::Fragment, .entryPoint = "fsMain"};
        solidDesc.colorAttachmentFormats = colorFormats;
        solidDesc.depthAttachmentFormat  = depthFormat;
        solidDesc.pushConstantRanges     = meshPushRanges;
        solidDesc.topology               = aru::graphics::PrimitiveTopology::TriangleList;
        solidDesc.polygonMode            = aru::graphics::PolygonMode::Fill;
        solidDesc.cullMode               = aru::graphics::CullMode::Back;
        solidDesc.frontFace              = aru::graphics::FrontFace::CounterClockwise;
        solidDesc.blendMode              = aru::graphics::BlendMode::Opaque;
        solidDesc.useBindlessTextures    = false;
        solidDesc.depthTestEnable        = true;
        solidDesc.depthWriteEnable       = true;
        solidDesc.depthCompareOp         = aru::graphics::CompareOp::LessOrEqual;

        auto solidResult = device.createGraphicsPipeline(solidDesc);
        if (!solidResult) {
            static_cast<void>(device.destroyShader(meshShader));
            return std::unexpected(std::move(solidResult.error()));
        }

        MeshPipelinesResult result{};
        result.solid = *solidResult;

        aru::graphics::GraphicsPipelineDesc wireDesc = solidDesc;
        wireDesc.polygonMode                         = aru::graphics::PolygonMode::Line;
        wireDesc.cullMode                            = aru::graphics::CullMode::None;

        auto wireResult = device.createGraphicsPipeline(wireDesc);
        static_cast<void>(device.destroyShader(meshShader));
        if (wireResult) {
            result.wireframe = *wireResult;
        }
        else if (wireResult.error().code != aru::base::ErrorCode::NotSupported) {
            static_cast<void>(device.destroyPipeline(result.solid));
            return std::unexpected(std::move(wireResult.error()));
        }

        return result;
    }

    [[nodiscard]] aru::base::Result<aru::graphics::PipelineHandle> createGridPipeline(
        aru::graphics::handle::Device& device,
        aru::graphics::Format          colorFormat,
        aru::graphics::Format          depthFormat,
        std::span<const uint32_t>      gridSpirvWords
    ) {
        auto gridShaderResult = device.createShader(aru::graphics::ShaderDesc{.spirvWords = gridSpirvWords});
        if (!gridShaderResult) {
            return std::unexpected(std::move(gridShaderResult.error()));
        }
        const aru::graphics::ShaderHandle gridShader = *gridShaderResult;

        const std::array<aru::graphics::Format, 1> colorFormats{colorFormat};
        const std::array<aru::graphics::PushConstantRange, 1> gridPushRanges{
            aru::graphics::PushConstantRange{
                .stages = aru::graphics::ShaderStageFlag::AllGraphics,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(GridPushConstants))
            }
        };

        aru::graphics::GraphicsPipelineDesc gridDesc{};
        gridDesc.vertexStage            = {.shader = gridShader, .stage = aru::graphics::ShaderStageFlag::Vertex, .entryPoint = "vsMain"};
        gridDesc.fragmentStage          = {.shader = gridShader, .stage = aru::graphics::ShaderStageFlag::Fragment, .entryPoint = "fsMain"};
        gridDesc.colorAttachmentFormats = colorFormats;
        gridDesc.depthAttachmentFormat  = depthFormat;
        gridDesc.pushConstantRanges     = gridPushRanges;
        gridDesc.topology               = aru::graphics::PrimitiveTopology::TriangleList;
        gridDesc.polygonMode            = aru::graphics::PolygonMode::Fill;
        gridDesc.cullMode               = aru::graphics::CullMode::None;
        gridDesc.frontFace              = aru::graphics::FrontFace::CounterClockwise;
        gridDesc.blendMode              = aru::graphics::BlendMode::AlphaBlend;
        gridDesc.useBindlessTextures    = false;
        gridDesc.depthTestEnable        = true;
        gridDesc.depthWriteEnable       = false;
        gridDesc.depthCompareOp         = aru::graphics::CompareOp::LessOrEqual;

        auto gridPipeResult = device.createGraphicsPipeline(gridDesc);
        static_cast<void>(device.destroyShader(gridShader));
        return gridPipeResult;
    }

    [[nodiscard]] aru::base::Result<aru::graphics::PipelineHandle> createGizmoPipeline(
        aru::graphics::handle::Device& device,
        aru::graphics::Format          colorFormat,
        aru::graphics::Format          depthFormat,
        std::span<const uint32_t>      gizmoSpirvWords
    ) {
        auto gizmoShaderResult = device.createShader(aru::graphics::ShaderDesc{.spirvWords = gizmoSpirvWords});
        if (!gizmoShaderResult) {
            return std::unexpected(std::move(gizmoShaderResult.error()));
        }
        const aru::graphics::ShaderHandle gizmoShader = *gizmoShaderResult;

        const std::array<aru::graphics::Format, 1> colorFormats{colorFormat};
        const std::array<aru::graphics::PushConstantRange, 1> gizmoPushRanges{
            aru::graphics::PushConstantRange{
                .stages = aru::graphics::ShaderStageFlag::Vertex,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(GizmoPushConstants))
            }
        };

        aru::graphics::GraphicsPipelineDesc gizmoDesc{};
        gizmoDesc.vertexStage            = {.shader = gizmoShader, .stage = aru::graphics::ShaderStageFlag::Vertex, .entryPoint = "vsMain"};
        gizmoDesc.fragmentStage          = {.shader = gizmoShader, .stage = aru::graphics::ShaderStageFlag::Fragment, .entryPoint = "fsMain"};
        gizmoDesc.colorAttachmentFormats = colorFormats;
        gizmoDesc.depthAttachmentFormat  = depthFormat;
        gizmoDesc.pushConstantRanges     = gizmoPushRanges;
        gizmoDesc.topology               = aru::graphics::PrimitiveTopology::TriangleList;
        gizmoDesc.polygonMode            = aru::graphics::PolygonMode::Fill;
        gizmoDesc.cullMode               = aru::graphics::CullMode::None;
        gizmoDesc.frontFace              = aru::graphics::FrontFace::CounterClockwise;
        gizmoDesc.blendMode              = aru::graphics::BlendMode::AlphaBlend;
        gizmoDesc.useBindlessTextures    = false;
        gizmoDesc.depthTestEnable        = false;
        gizmoDesc.depthWriteEnable       = false;
        gizmoDesc.depthCompareOp         = aru::graphics::CompareOp::Always;

        auto gizmoPipeResult = device.createGraphicsPipeline(gizmoDesc);
        static_cast<void>(device.destroyShader(gizmoShader));
        return gizmoPipeResult;
    }
}

namespace aru::render3d {
    Renderer3D::~Renderer3D() noexcept = default;

    aru::base::Result<Renderer3DOwner> createRenderer3D(
        aru::graphics::handle::Device& device,
        const Renderer3DDesc&          desc
    ) {
        if (desc.meshSpirvWords.empty() || desc.gridSpirvWords.empty() || desc.gizmoSpirvWords.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D shader SPIR-V spans must not be empty.");
        }
        if (desc.maxFramesInFlight == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D maxFramesInFlight must be at least 1.");
        }
        if (desc.colorFormat == aru::graphics::Format::Unknown) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D colorFormat must not be Unknown.");
        }
        if (!aru::graphics::isDepthFormat(desc.depthFormat)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D depthFormat must be a depth format.");
        }

        auto* rawRenderer = new (std::nothrow) Renderer3D();
        if (rawRenderer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfMemory, "Failed to allocate Renderer3D.");
        }

        Renderer3DOwner owner = aru::base::adoptOwner(rawRenderer);
        owner->colorFormat    = desc.colorFormat;
        owner->depthFormat    = desc.depthFormat;

        // 1. Solid & optional wireframe mesh pipelines.
        {
            auto meshResult = createMeshPipelines(device, desc.colorFormat, desc.depthFormat, desc.meshSpirvWords);
            if (!meshResult) {
                return std::unexpected(std::move(meshResult.error()));
            }
            owner->solidMeshPipeline     = meshResult->solid;
            owner->wireframeMeshPipeline = meshResult->wireframe;
        }

        // 2. Infinite grid pipeline.
        {
            auto gridPipeResult = createGridPipeline(device, desc.colorFormat, desc.depthFormat, desc.gridSpirvWords);
            if (!gridPipeResult) {
                handle::Renderer3D{*owner}.destroy(device);
                return std::unexpected(std::move(gridPipeResult.error()));
            }
            owner->gridPipeline = *gridPipeResult;
        }

        // 3. Gizmo overlay pipeline.
        {
            auto gizmoPipeResult = createGizmoPipeline(device, desc.colorFormat, desc.depthFormat, desc.gizmoSpirvWords);
            if (!gizmoPipeResult) {
                handle::Renderer3D{*owner}.destroy(device);
                return std::unexpected(std::move(gizmoPipeResult.error()));
            }
            owner->gizmoPipeline = *gizmoPipeResult;
        }

        // 4. Static GPU-only gizmo vertex buffer.
        {
            const std::vector<GizmoVertex> gizmoVerts = buildGizmoVertices();
            const uint64_t                 byteSize   = static_cast<uint64_t>(gizmoVerts.size()) * sizeof(GizmoVertex);

            const aru::graphics::BufferDesc vbDesc{
                .size               = byteSize,
                .usage              = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Vertex} | aru::graphics::BufferUsageFlag::DeviceAddress | aru::graphics::BufferUsageFlag::TransferDst,
                .memoryUsage        = aru::graphics::MemoryUsage::GpuOnly,
                .persistentlyMapped = false
            };

            auto vbResult = device.createBuffer(vbDesc);
            if (!vbResult) {
                handle::Renderer3D{*owner}.destroy(device);
                return std::unexpected(std::move(vbResult.error()));
            }
            owner->gizmoVertexBuffer = *vbResult;

            auto infoResult = device.bufferInfo(owner->gizmoVertexBuffer);
            if (!infoResult || infoResult->deviceAddress == 0u) {
                handle::Renderer3D{*owner}.destroy(device);
                if (!infoResult) {
                    return std::unexpected(std::move(infoResult.error()));
                }
                return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Renderer3D gizmo vertex buffer returned null device address.");
            }
            owner->gizmoVertexBufferAddress = infoResult->deviceAddress;
            owner->gizmoVertexCount         = static_cast<uint32_t>(gizmoVerts.size());

            auto uploadResult = device.uploadBufferData(
                owner->gizmoVertexBuffer,
                0u,
                std::as_bytes(std::span<const GizmoVertex>{gizmoVerts})
            );
            if (!uploadResult) {
                handle::Renderer3D{*owner}.destroy(device);
                return std::unexpected(std::move(uploadResult.error()));
            }
        }

        // 5. Per-frame uniform/draw buffers.
        const uint32_t initialCapacity = std::clamp(desc.initialDrawCapacity, 1u, maxDrawCapacity);
        owner->frameBuffers.reserve(desc.maxFramesInFlight);
        owner->drawBuffers.reserve(desc.maxFramesInFlight);

        for (uint32_t slotIndex = 0u; slotIndex < desc.maxFramesInFlight; ++slotIndex) {
            auto frameSlotResult = allocateFrameSlot(device);
            if (!frameSlotResult) {
                handle::Renderer3D{*owner}.destroy(device);
                return std::unexpected(std::move(frameSlotResult.error()));
            }
            owner->frameBuffers.push_back(*frameSlotResult);

            auto drawSlotResult = allocateDrawSlot(device, initialCapacity);
            if (!drawSlotResult) {
                handle::Renderer3D{*owner}.destroy(device);
                return std::unexpected(std::move(drawSlotResult.error()));
            }
            owner->drawBuffers.push_back(*drawSlotResult);
        }

        owner->queuedDraws.reserve(initialCapacity);
        owner->gpuDrawItems.reserve(initialCapacity);
        return owner;
    }

    namespace handle {
        Renderer3D::Renderer3D(aru::render3d::Renderer3D& target) noexcept
            : renderer{target} {}

        void Renderer3D::begin(const Camera3D& camera, const SceneLighting3D& lighting) noexcept {
            renderer.activeCamera      = camera;
            renderer.activeLighting    = lighting;
            renderer.lastMeshDrawCount = 0u;
            renderer.queuedDraws.clear();
            renderer.gpuDrawItems.clear();
            renderer.inFrame = true;

            const aru::math::Mat4 view   = camera.viewMatrix();
            const aru::math::Mat4 vp     = camera.projectionMatrix() * view;
            const aru::math::Vec3 camPos = camera.position();

            renderer.activeFrameData = GpuFrame3D{
                .vpCol0               = vp[0],
                .vpCol1               = vp[1],
                .vpCol2               = vp[2],
                .vpCol3               = vp[3],
                .viewCol0             = view[0],
                .viewCol1             = view[1],
                .viewCol2             = view[2],
                .viewCol3             = view[3],
                .cameraPosAndAspect   = {camPos.x, camPos.y, camPos.z, camera.aspectRatio()},
                .lightDirAndIntensity = {lighting.lightDirection.x, lighting.lightDirection.y, lighting.lightDirection.z, lighting.lightIntensity},
                .skyColor             = lighting.skyColor,
                .groundColor          = lighting.groundColor
            };
        }

        void Renderer3D::drawMesh(const GpuMesh& mesh, const MeshDrawDesc& drawDesc) {
            if (!renderer.inFrame || !mesh.isValid()) {
                return;
            }
            if (renderer.gpuDrawItems.size() >= static_cast<size_t>(maxDrawCapacity)) {
                return;
            }

            aru::math::Vec4 normalCol0{};
            aru::math::Vec4 normalCol1{};
            aru::math::Vec4 normalCol2{};
            computeNormalColumns(drawDesc.modelMatrix, normalCol0, normalCol1, normalCol2);

            const auto itemIndex = static_cast<uint32_t>(renderer.gpuDrawItems.size());
            renderer.gpuDrawItems.push_back(GpuMeshDrawItem{
                .modelCol0        = drawDesc.modelMatrix[0],
                .modelCol1        = drawDesc.modelMatrix[1],
                .modelCol2        = drawDesc.modelMatrix[2],
                .modelCol3        = drawDesc.modelMatrix[3],
                .normalCol0       = normalCol0,
                .normalCol1       = normalCol1,
                .normalCol2       = normalCol2,
                .baseColor        = drawDesc.baseColor,
                .rimColorAndPower = {drawDesc.rimColor.x, drawDesc.rimColor.y, drawDesc.rimColor.z, drawDesc.rimPower}
            });

            renderer.queuedDraws.push_back(QueuedMeshDraw{
                .indexBuffer         = mesh.indexBuffer,
                .vertexBufferAddress = mesh.vertexBufferAddress,
                .indexCount          = mesh.indexCount,
                .drawItemIndex       = itemIndex
            });
        }

        void Renderer3D::end() noexcept {
            renderer.inFrame = false;
        }

        aru::base::Result<void> Renderer3D::uploadFrameData(aru::graphics::handle::Device& device, uint32_t frameSlot) {
            if (frameSlot >= renderer.frameBuffers.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Renderer3D frameSlot is out of range.");
            }
            const FrameBufferSlot& slot = renderer.frameBuffers[frameSlot];
            if (!slot.buffer.isValid() || !device.isBufferAlive(slot.buffer)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Renderer3D frame buffer is not valid.");
            }

            return device.writeBuffer(
                slot.buffer,
                0u,
                std::as_bytes(std::span<const GpuFrame3D, 1>{&renderer.activeFrameData, 1u})
            );
        }

        aru::base::Result<uint32_t> Renderer3D::flushMeshes(
            aru::graphics::handle::Device&              device,
            const aru::graphics::handle::CommandBuffer& cmd,
            uint32_t                                    frameSlot,
            aru::graphics::Extent2D                     targetExtent,
            bool                                        wireframe
        ) {
            const aru::graphics::PipelineHandle targetPipeline = wireframe ? renderer.wireframeMeshPipeline : renderer.solidMeshPipeline;
            if (!targetPipeline.isValid()) {
                return aru::base::makeUnexpected(
                    wireframe ? aru::base::ErrorCode::NotSupported : aru::base::ErrorCode::InvalidHandle,
                    wireframe ? "Wireframe mesh pipeline is not supported on this device." : "Renderer3D solid mesh pipeline is not valid."
                );
            }
            if (!device.isPipelineAlive(targetPipeline)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Renderer3D mesh pipeline is expired.");
            }
            if (frameSlot >= renderer.frameBuffers.size() || frameSlot >= renderer.drawBuffers.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Renderer3D frameSlot is out of range.");
            }

            if (renderer.queuedDraws.empty() || targetExtent.width == 0u || targetExtent.height == 0u) {
                renderer.lastMeshDrawCount = 0u;
                return 0u;
            }

            const auto      drawCount = static_cast<uint32_t>(renderer.gpuDrawItems.size());
            DrawBufferSlot& drawSlot  = renderer.drawBuffers[frameSlot];

            if (drawCount > drawSlot.capacityDraws) {
                const uint32_t doubled      = (drawSlot.capacityDraws <= maxDrawCapacity / 2u) ? (drawSlot.capacityDraws * 2u) : maxDrawCapacity;
                const uint32_t nextCapacity = std::max(doubled, drawCount);

                auto grownSlot = allocateDrawSlot(device, nextCapacity);
                if (!grownSlot) {
                    return std::unexpected(std::move(grownSlot.error()));
                }
                if (drawSlot.buffer.isValid()) {
                    static_cast<void>(device.destroyBuffer(drawSlot.buffer));
                }
                drawSlot = *grownSlot;
            }

            auto writeResult = device.writeBuffer(
                drawSlot.buffer,
                0u,
                std::as_bytes(std::span<const GpuMeshDrawItem>{renderer.gpuDrawItems})
            );
            if (!writeResult) {
                return std::unexpected(std::move(writeResult.error()));
            }

            setFullViewportAndScissor(cmd, targetExtent);
            auto bindPipeResult = cmd.bindGraphicsPipeline(targetPipeline);
            if (!bindPipeResult) {
                return std::unexpected(std::move(bindPipeResult.error()));
            }

            const uint64_t              frameAddress = renderer.frameBuffers[frameSlot].deviceAddress;
            aru::graphics::BufferHandle boundIndexBuffer{};
            uint32_t                    issuedDraws = 0u;

            for (const QueuedMeshDraw& draw : renderer.queuedDraws) {
                if (!draw.indexBuffer.isValid() || draw.vertexBufferAddress == 0u || draw.indexCount == 0u) {
                    continue;
                }
                if (draw.indexBuffer != boundIndexBuffer) {
                    auto bindIbResult = cmd.bindIndexBuffer(draw.indexBuffer, 0u, aru::graphics::IndexType::Uint32);
                    if (!bindIbResult) {
                        return std::unexpected(std::move(bindIbResult.error()));
                    }
                    boundIndexBuffer = draw.indexBuffer;
                }

                const MeshPushConstants pc{
                    .frameAddress    = frameAddress,
                    .drawsAddress    = drawSlot.deviceAddress,
                    .verticesAddress = draw.vertexBufferAddress,
                    .drawIndex       = draw.drawItemIndex,
                    .pad0            = 0u
                };
                auto pushResult = cmd.pushConstants(
                    targetPipeline,
                    aru::graphics::ShaderStageFlag::AllGraphics,
                    0u,
                    std::as_bytes(std::span<const MeshPushConstants, 1>{&pc, 1u})
                );
                if (!pushResult) {
                    return std::unexpected(std::move(pushResult.error()));
                }

                cmd.drawIndexed(draw.indexCount);
                ++issuedDraws;
            }

            renderer.lastMeshDrawCount = issuedDraws;
            return issuedDraws;
        }

        aru::base::Result<uint32_t> Renderer3D::flushGrid(
            const aru::graphics::handle::CommandBuffer& cmd,
            uint32_t                                    frameSlot,
            aru::graphics::Extent2D                     targetExtent,
            const Grid3DDesc&                           gridDesc
        ) {
            if (!renderer.gridPipeline.isValid()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Renderer3D grid pipeline is not valid.");
            }
            if (frameSlot >= renderer.frameBuffers.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Renderer3D frameSlot is out of range.");
            }
            if (targetExtent.width == 0u || targetExtent.height == 0u) {
                return 0u;
            }

            setFullViewportAndScissor(cmd, targetExtent);
            auto bindResult = cmd.bindGraphicsPipeline(renderer.gridPipeline);
            if (!bindResult) {
                return std::unexpected(std::move(bindResult.error()));
            }

            const GridPushConstants pc{
                .frameAddress  = renderer.frameBuffers[frameSlot].deviceAddress,
                .gridSpacing   = gridDesc.gridSpacing,
                .majorInterval = gridDesc.majorInterval,
                .fadeDistance  = gridDesc.fadeDistance,
                .gridExtent    = gridDesc.gridExtent,
                .axisWidth     = gridDesc.axisWidth,
                .opacity       = gridDesc.opacity
            };
            auto pushResult = cmd.pushConstants(
                renderer.gridPipeline,
                aru::graphics::ShaderStageFlag::AllGraphics,
                0u,
                std::as_bytes(std::span<const GridPushConstants, 1>{&pc, 1u})
            );
            if (!pushResult) {
                return std::unexpected(std::move(pushResult.error()));
            }

            cmd.draw(6u);
            return 1u;
        }

        aru::base::Result<uint32_t> Renderer3D::flushGizmo(
            const aru::graphics::handle::CommandBuffer& cmd,
            uint32_t                                    frameSlot,
            aru::graphics::Extent2D                     targetExtent,
            const Gizmo3DDesc&                          gizmoDesc
        ) {
            if (!renderer.gizmoPipeline.isValid()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Renderer3D gizmo pipeline is not valid.");
            }
            if (renderer.gizmoVertexBufferAddress == 0u || renderer.gizmoVertexCount == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Renderer3D gizmo geometry buffer is not initialized.");
            }
            if (frameSlot >= renderer.frameBuffers.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Renderer3D frameSlot is out of range.");
            }
            if (targetExtent.width == 0u || targetExtent.height == 0u || (!gizmoDesc.drawWorldGizmo && !gizmoDesc.drawCornerTriad)) {
                return 0u;
            }

            setFullViewportAndScissor(cmd, targetExtent);
            auto bindResult = cmd.bindGraphicsPipeline(renderer.gizmoPipeline);
            if (!bindResult) {
                return std::unexpected(std::move(bindResult.error()));
            }

            const uint64_t frameAddress = renderer.frameBuffers[frameSlot].deviceAddress;
            uint32_t       issuedDraws  = 0u;

            if (gizmoDesc.drawWorldGizmo) {
                const float worldScale = std::max(renderer.activeCamera.safeDistance() * std::max(gizmoDesc.worldScaleFactor, 0.01f), 0.1f);
                const GizmoPushConstants pc{
                    .frameAddress    = frameAddress,
                    .verticesAddress = renderer.gizmoVertexBufferAddress,
                    .originAndScale  = {gizmoDesc.origin.x, gizmoDesc.origin.y, gizmoDesc.origin.z, worldScale},
                    .cornerRect      = {gizmoDesc.cornerNdcX, gizmoDesc.cornerNdcY, gizmoDesc.cornerHalfSize, 0.0f},
                    .mode            = 0u,
                    .highlightedAxis = gizmoDesc.highlightedAxis,
                    .pad1            = 0u,
                    .pad2            = 0u
                };
                auto pushResult = cmd.pushConstants(
                    renderer.gizmoPipeline,
                    aru::graphics::ShaderStageFlag::Vertex,
                    0u,
                    std::as_bytes(std::span<const GizmoPushConstants, 1>{&pc, 1u})
                );
                if (!pushResult) {
                    return std::unexpected(std::move(pushResult.error()));
                }
                cmd.draw(renderer.gizmoVertexCount);
                ++issuedDraws;
            }

            if (gizmoDesc.drawCornerTriad) {
                const GizmoPushConstants pc{
                    .frameAddress    = frameAddress,
                    .verticesAddress = renderer.gizmoVertexBufferAddress,
                    .originAndScale  = {gizmoDesc.origin.x, gizmoDesc.origin.y, gizmoDesc.origin.z, 1.0f},
                    .cornerRect      = {gizmoDesc.cornerNdcX, gizmoDesc.cornerNdcY, gizmoDesc.cornerHalfSize, 0.0f},
                    .mode            = 1u,
                    .highlightedAxis = 0u,
                    .pad1            = 0u,
                    .pad2            = 0u
                };
                auto pushResult = cmd.pushConstants(
                    renderer.gizmoPipeline,
                    aru::graphics::ShaderStageFlag::Vertex,
                    0u,
                    std::as_bytes(std::span<const GizmoPushConstants, 1>{&pc, 1u})
                );
                if (!pushResult) {
                    return std::unexpected(std::move(pushResult.error()));
                }
                cmd.draw(renderer.gizmoVertexCount);
                ++issuedDraws;
            }

            return issuedDraws;
        }

        aru::base::Result<void> Renderer3D::reloadPipelines(
            aru::graphics::handle::Device&                  device,
            const Renderer3DReloadDesc&                     desc,
            const aru::graphics::handle::TimelineSemaphore& retireTimeline,
            uint64_t                                        retireValue
        ) {
            if (!retireTimeline.isValid()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D reload requires a valid retireTimeline.");
            }
            if (renderer.colorFormat == aru::graphics::Format::Unknown || !aru::graphics::isDepthFormat(renderer.depthFormat)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Renderer3D color/depth format is not initialized.");
            }

            const bool reloadMesh  = !desc.meshSpirvWords.empty();
            const bool reloadGrid  = !desc.gridSpirvWords.empty();
            const bool reloadGizmo = !desc.gizmoSpirvWords.empty();
            if (!reloadMesh && !reloadGrid && !reloadGizmo) {
                return {};
            }

            MeshPipelinesResult           newMesh{};
            aru::graphics::PipelineHandle newGrid{};
            aru::graphics::PipelineHandle newGizmo{};

            auto destroyNewPipelines = [&]() noexcept {
                if (newGizmo.isValid()) {
                    static_cast<void>(device.destroyPipeline(newGizmo));
                    newGizmo = {};
                }
                if (newGrid.isValid()) {
                    static_cast<void>(device.destroyPipeline(newGrid));
                    newGrid = {};
                }
                if (newMesh.wireframe.isValid()) {
                    static_cast<void>(device.destroyPipeline(newMesh.wireframe));
                    newMesh.wireframe = {};
                }
                if (newMesh.solid.isValid()) {
                    static_cast<void>(device.destroyPipeline(newMesh.solid));
                    newMesh.solid = {};
                }
            };

            if (reloadMesh) {
                auto meshResult = createMeshPipelines(device, renderer.colorFormat, renderer.depthFormat, desc.meshSpirvWords);
                if (!meshResult) {
                    destroyNewPipelines();
                    return std::unexpected(std::move(meshResult.error()));
                }
                newMesh = *meshResult;
            }

            if (reloadGrid) {
                auto gridResult = createGridPipeline(device, renderer.colorFormat, renderer.depthFormat, desc.gridSpirvWords);
                if (!gridResult) {
                    destroyNewPipelines();
                    return std::unexpected(std::move(gridResult.error()));
                }
                newGrid = *gridResult;
            }

            if (reloadGizmo) {
                auto gizmoResult = createGizmoPipeline(device, renderer.colorFormat, renderer.depthFormat, desc.gizmoSpirvWords);
                if (!gizmoResult) {
                    destroyNewPipelines();
                    return std::unexpected(std::move(gizmoResult.error()));
                }
                newGizmo = *gizmoResult;
            }

            std::array<aru::graphics::PipelineHandle, 4> toRetire{};
            size_t                                       retireCount = 0u;
            if (reloadMesh) {
                if (renderer.solidMeshPipeline.isValid()) {
                    toRetire[retireCount++] = renderer.solidMeshPipeline;
                }
                if (renderer.wireframeMeshPipeline.isValid()) {
                    toRetire[retireCount++] = renderer.wireframeMeshPipeline;
                }
            }
            if (reloadGrid && renderer.gridPipeline.isValid()) {
                toRetire[retireCount++] = renderer.gridPipeline;
            }
            if (reloadGizmo && renderer.gizmoPipeline.isValid()) {
                toRetire[retireCount++] = renderer.gizmoPipeline;
            }

            for (size_t i = 0u; i < retireCount; ++i) {
                if (!device.isPipelineAlive(toRetire[i])) {
                    destroyNewPipelines();
                    return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Existing Renderer3D pipeline handle is invalid or expired.");
                }
            }

            for (size_t i = 0u; i < retireCount; ++i) {
                auto deferResult = device.deferDestroyPipeline(toRetire[i], retireTimeline, retireValue);
                if (!deferResult) {
                    destroyNewPipelines();
                    return std::unexpected(std::move(deferResult.error()));
                }
            }

            if (reloadMesh) {
                renderer.solidMeshPipeline     = newMesh.solid;
                renderer.wireframeMeshPipeline = newMesh.wireframe;
            }
            if (reloadGrid) {
                renderer.gridPipeline = newGrid;
            }
            if (reloadGizmo) {
                renderer.gizmoPipeline = newGizmo;
            }

            return {};
        }

        bool Renderer3D::isWireframeSupported() const noexcept {
            return renderer.wireframeMeshPipeline.isValid();
        }

        uint32_t Renderer3D::queuedMeshCount() const noexcept {
            return static_cast<uint32_t>(renderer.queuedDraws.size());
        }

        uint32_t Renderer3D::lastMeshDrawCalls() const noexcept {
            return renderer.lastMeshDrawCount;
        }

        void Renderer3D::destroy(aru::graphics::handle::Device& device) noexcept {
            for (DrawBufferSlot& slot : renderer.drawBuffers) {
                if (slot.buffer.isValid()) {
                    static_cast<void>(device.destroyBuffer(slot.buffer));
                }
            }
            renderer.drawBuffers.clear();

            for (FrameBufferSlot& slot : renderer.frameBuffers) {
                if (slot.buffer.isValid()) {
                    static_cast<void>(device.destroyBuffer(slot.buffer));
                }
            }
            renderer.frameBuffers.clear();

            if (renderer.gizmoVertexBuffer.isValid()) {
                static_cast<void>(device.destroyBuffer(renderer.gizmoVertexBuffer));
                renderer.gizmoVertexBuffer = {};
            }
            renderer.gizmoVertexBufferAddress = 0u;
            renderer.gizmoVertexCount         = 0u;

            if (renderer.gizmoPipeline.isValid()) {
                static_cast<void>(device.destroyPipeline(renderer.gizmoPipeline));
                renderer.gizmoPipeline = {};
            }
            if (renderer.gridPipeline.isValid()) {
                static_cast<void>(device.destroyPipeline(renderer.gridPipeline));
                renderer.gridPipeline = {};
            }
            if (renderer.wireframeMeshPipeline.isValid()) {
                static_cast<void>(device.destroyPipeline(renderer.wireframeMeshPipeline));
                renderer.wireframeMeshPipeline = {};
            }
            if (renderer.solidMeshPipeline.isValid()) {
                static_cast<void>(device.destroyPipeline(renderer.solidMeshPipeline));
                renderer.solidMeshPipeline = {};
            }

            renderer.queuedDraws.clear();
            renderer.gpuDrawItems.clear();
            renderer.lastMeshDrawCount = 0u;
            renderer.inFrame           = false;
        }
    }
}
