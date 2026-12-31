module;
#include "vulkan_internal.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

module aru.core;

import :base.Types;
import :base.Error;
import :base.Flags;
import :base.Pool;
import :graphics.Types;
import :graphics.Sync;
import :graphics.Shader;
import :graphics.Pipeline;
import :graphics.Device;

namespace aru::graphics {
    namespace {
        static_assert(detail::toVkShaderStageFlags(static_cast<uint32_t>(ShaderStageFlag::None)) == 0u);
        static_assert(detail::toVkShaderStageFlags(static_cast<uint32_t>(ShaderStageFlag::Vertex)) == VK_SHADER_STAGE_VERTEX_BIT);
        static_assert(detail::toVkShaderStageFlags(static_cast<uint32_t>(ShaderStageFlag::Fragment)) == VK_SHADER_STAGE_FRAGMENT_BIT);
        static_assert(detail::toVkShaderStageFlags(static_cast<uint32_t>(ShaderStageFlag::Compute)) == VK_SHADER_STAGE_COMPUTE_BIT);
        static_assert(detail::toVkShaderStageFlags(static_cast<uint32_t>(ShaderStageFlag::AllGraphics)) == (VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT));

        static_assert(detail::toVkPrimitiveTopology(static_cast<uint32_t>(PrimitiveTopology::TriangleList)) == VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
        static_assert(detail::toVkPrimitiveTopology(static_cast<uint32_t>(PrimitiveTopology::TriangleStrip)) == VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP);
        static_assert(detail::toVkPrimitiveTopology(static_cast<uint32_t>(PrimitiveTopology::LineList)) == VK_PRIMITIVE_TOPOLOGY_LINE_LIST);
        static_assert(detail::toVkPrimitiveTopology(static_cast<uint32_t>(PrimitiveTopology::PointList)) == VK_PRIMITIVE_TOPOLOGY_POINT_LIST);

        static_assert(detail::toVkPolygonMode(static_cast<uint32_t>(PolygonMode::Fill)) == VK_POLYGON_MODE_FILL);
        static_assert(detail::toVkPolygonMode(static_cast<uint32_t>(PolygonMode::Line)) == VK_POLYGON_MODE_LINE);

        static_assert(detail::toVkCullModeFlags(static_cast<uint32_t>(CullMode::None)) == VK_CULL_MODE_NONE);
        static_assert(detail::toVkCullModeFlags(static_cast<uint32_t>(CullMode::Front)) == VK_CULL_MODE_FRONT_BIT);
        static_assert(detail::toVkCullModeFlags(static_cast<uint32_t>(CullMode::Back)) == VK_CULL_MODE_BACK_BIT);

        static_assert(detail::toVkFrontFace(static_cast<uint32_t>(FrontFace::CounterClockwise)) == VK_FRONT_FACE_COUNTER_CLOCKWISE);
        static_assert(detail::toVkFrontFace(static_cast<uint32_t>(FrontFace::Clockwise)) == VK_FRONT_FACE_CLOCKWISE);

        static_assert(detail::toVkIndexType(static_cast<uint32_t>(IndexType::Uint16)) == VK_INDEX_TYPE_UINT16);
        static_assert(detail::toVkIndexType(static_cast<uint32_t>(IndexType::Uint32)) == VK_INDEX_TYPE_UINT32);

        static_assert(detail::toVkCompareOp(static_cast<uint32_t>(CompareOp::Never)) == VK_COMPARE_OP_NEVER);
        static_assert(detail::toVkCompareOp(static_cast<uint32_t>(CompareOp::Less)) == VK_COMPARE_OP_LESS);
        static_assert(detail::toVkCompareOp(static_cast<uint32_t>(CompareOp::Equal)) == VK_COMPARE_OP_EQUAL);
        static_assert(detail::toVkCompareOp(static_cast<uint32_t>(CompareOp::LessOrEqual)) == VK_COMPARE_OP_LESS_OR_EQUAL);
        static_assert(detail::toVkCompareOp(static_cast<uint32_t>(CompareOp::Greater)) == VK_COMPARE_OP_GREATER);
        static_assert(detail::toVkCompareOp(static_cast<uint32_t>(CompareOp::NotEqual)) == VK_COMPARE_OP_NOT_EQUAL);
        static_assert(detail::toVkCompareOp(static_cast<uint32_t>(CompareOp::GreaterOrEqual)) == VK_COMPARE_OP_GREATER_OR_EQUAL);
        static_assert(detail::toVkCompareOp(static_cast<uint32_t>(CompareOp::Always)) == VK_COMPARE_OP_ALWAYS);

        inline constexpr uint32_t validShaderStageMask = 0x00000007u;

        [[nodiscard]] constexpr bool isValidColorFormat(Format format) noexcept {
            switch (format) {
                case Format::R8G8B8A8Unorm:
                case Format::R8G8B8A8Srgb:
                case Format::B8G8R8A8Unorm:
                case Format::B8G8R8A8Srgb:
                    return true;
                case Format::Unknown:
                case Format::D32Sfloat:
                case Format::D24UnormS8Uint:
                default:
                    return false;
            }
        }

        [[nodiscard]] constexpr bool isValidDepthFormat(Format format) noexcept {
            switch (format) {
                case Format::Unknown:
                case Format::D32Sfloat:
                case Format::D24UnormS8Uint:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] constexpr bool isValidTopology(PrimitiveTopology topology) noexcept {
            switch (topology) {
                case PrimitiveTopology::TriangleList:
                case PrimitiveTopology::TriangleStrip:
                case PrimitiveTopology::LineList:
                case PrimitiveTopology::PointList:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] constexpr bool isValidPolygonMode(PolygonMode mode) noexcept {
            switch (mode) {
                case PolygonMode::Fill:
                case PolygonMode::Line:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] constexpr bool isValidCullMode(CullMode mode) noexcept {
            switch (mode) {
                case CullMode::None:
                case CullMode::Front:
                case CullMode::Back:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] constexpr bool isValidFrontFace(FrontFace face) noexcept {
            switch (face) {
                case FrontFace::CounterClockwise:
                case FrontFace::Clockwise:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] constexpr bool isValidBlendMode(BlendMode mode) noexcept {
            switch (mode) {
                case BlendMode::Opaque:
                case BlendMode::AlphaBlend:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] constexpr bool isValidCompareOp(CompareOp op) noexcept {
            switch (op) {
                case CompareOp::Never:
                case CompareOp::Less:
                case CompareOp::Equal:
                case CompareOp::LessOrEqual:
                case CompareOp::Greater:
                case CompareOp::NotEqual:
                case CompareOp::GreaterOrEqual:
                case CompareOp::Always:
                    return true;
                default:
                    return false;
            }
        }
    }

    aru::base::Result<PipelineHandle> handle::Device::createGraphicsPipeline(const GraphicsPipelineDesc& desc) {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createPipelineLayout == nullptr || state->dispatch.destroyPipelineLayout == nullptr || state->dispatch.createGraphicsPipelines == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Required pipeline dispatch functions are not resolved");
        }

        const ShaderRecord* vertexRecord = baseDevice.shaderPool.get(desc.vertexStage.shader);
        if (vertexRecord == nullptr || vertexRecord->nativeModule == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Vertex shader handle is invalid or expired");
        }
        const ShaderRecord* fragmentRecord = baseDevice.shaderPool.get(desc.fragmentStage.shader);
        if (fragmentRecord == nullptr || fragmentRecord->nativeModule == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Fragment shader handle is invalid or expired");
        }

        if (desc.vertexStage.stage != ShaderStageFlag::Vertex) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Vertex stage descriptor must use ShaderStageFlag::Vertex");
        }
        if (desc.fragmentStage.stage != ShaderStageFlag::Fragment) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Fragment stage descriptor must use ShaderStageFlag::Fragment");
        }
        if (desc.vertexStage.entryPoint.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Vertex shader entry point must not be empty");
        }
        if (desc.fragmentStage.entryPoint.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Fragment shader entry point must not be empty");
        }

        if (desc.colorAttachmentFormats.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Graphics pipeline requires at least one color attachment format");
        }

        std::vector<VkFormat> vkColorFormats{};
        vkColorFormats.reserve(desc.colorAttachmentFormats.size());
        for (const Format format : desc.colorAttachmentFormats) {
            if (!isValidColorFormat(format)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Graphics pipeline contains an invalid color attachment format");
            }
            vkColorFormats.push_back(detail::toVkFormat(static_cast<uint32_t>(format)));
        }

        if (!isValidDepthFormat(desc.depthAttachmentFormat)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Graphics pipeline contains an invalid depth attachment format");
        }

        if (!isValidTopology(desc.topology)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported primitive topology");
        }
        if (!isValidPolygonMode(desc.polygonMode)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported polygon mode");
        }
        if (desc.polygonMode == PolygonMode::Line && !state->fillModeNonSolid) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "PolygonMode::Line requires fillModeNonSolid device feature");
        }
        if (!isValidCullMode(desc.cullMode)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported cull mode");
        }
        if (!isValidFrontFace(desc.frontFace)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported front face winding");
        }
        if (!isValidBlendMode(desc.blendMode)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported blend mode");
        }
        if (!isValidCompareOp(desc.depthCompareOp)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported depth compare operation");
        }

        std::vector<VkPushConstantRange> vkPushConstants{};
        vkPushConstants.reserve(desc.pushConstantRanges.size());
        uint32_t maxPushConstantSize   = 0u;
        uint32_t pushConstantStageMask = 0u;

        for (const PushConstantRange& range : desc.pushConstantRanges) {
            if (range.stages.empty() || (range.stages.bits() & ~validShaderStageMask) != 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Push constant range has invalid or empty stage flags");
            }
            if (range.size == 0u || (range.offset % 4u) != 0u || (range.size % 4u) != 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Push constant range size must be > 0 and offset/size must be 4-byte aligned");
            }
            if (range.offset > state->maxPushConstantsSize || range.size > (state->maxPushConstantsSize - range.offset)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Push constant range exceeds device maxPushConstantsSize");
            }

            maxPushConstantSize    = std::max(maxPushConstantSize, range.offset + range.size);
            pushConstantStageMask |= range.stages.bits();

            vkPushConstants.push_back(VkPushConstantRange{
                .stageFlags = detail::toVkShaderStageFlags(range.stages.bits()),
                .offset     = range.offset,
                .size       = range.size
            });
        }

        if (desc.useBindlessTextures && state->bindlessSetLayout == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Global bindless descriptor set layout is not initialized");
        }

        VkPipelineLayoutCreateInfo layoutCreateInfo{};
        layoutCreateInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layoutCreateInfo.setLayoutCount         = desc.useBindlessTextures ? 1u : 0u;
        layoutCreateInfo.pSetLayouts            = desc.useBindlessTextures ? &state->bindlessSetLayout : nullptr;
        layoutCreateInfo.pushConstantRangeCount = static_cast<uint32_t>(vkPushConstants.size());
        layoutCreateInfo.pPushConstantRanges    = vkPushConstants.empty() ? nullptr : vkPushConstants.data();

        VkPipelineLayout vkLayout     = VK_NULL_HANDLE;
        const VkResult   layoutResult = state->dispatch.createPipelineLayout(state->device, &layoutCreateInfo, nullptr, &vkLayout);
        if (layoutResult != VK_SUCCESS || vkLayout == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreatePipelineLayout failed: "} + std::string{detail::vkResultName(layoutResult)},
                static_cast<int64_t>(layoutResult)
            );
        }

        const std::string vertexEntryPoint{desc.vertexStage.entryPoint};
        const std::string fragmentEntryPoint{desc.fragmentStage.entryPoint};

        std::array<VkPipelineShaderStageCreateInfo, 2> shaderStages{};
        shaderStages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        shaderStages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
        shaderStages[0].module = detail::uint64ToHandle<VkShaderModule>(vertexRecord->nativeModule);
        shaderStages[0].pName  = vertexEntryPoint.c_str();

        shaderStages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        shaderStages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
        shaderStages[1].module = detail::uint64ToHandle<VkShaderModule>(fragmentRecord->nativeModule);
        shaderStages[1].pName  = fragmentEntryPoint.c_str();

        VkPipelineVertexInputStateCreateInfo vertexInputState{};
        vertexInputState.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

        VkPipelineInputAssemblyStateCreateInfo inputAssemblyState{};
        inputAssemblyState.sType                  = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        inputAssemblyState.topology               = detail::toVkPrimitiveTopology(static_cast<uint32_t>(desc.topology));
        inputAssemblyState.primitiveRestartEnable = VK_FALSE;

        VkPipelineViewportStateCreateInfo viewportState{};
        viewportState.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewportState.viewportCount = 1u;
        viewportState.scissorCount  = 1u;

        VkPipelineRasterizationStateCreateInfo rasterizationState{};
        rasterizationState.sType                   = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rasterizationState.depthClampEnable        = VK_FALSE;
        rasterizationState.rasterizerDiscardEnable = VK_FALSE;
        rasterizationState.polygonMode             = detail::toVkPolygonMode(static_cast<uint32_t>(desc.polygonMode));
        rasterizationState.cullMode                = detail::toVkCullModeFlags(static_cast<uint32_t>(desc.cullMode));
        rasterizationState.frontFace               = detail::toVkFrontFace(static_cast<uint32_t>(desc.frontFace));
        rasterizationState.depthBiasEnable         = VK_FALSE;
        rasterizationState.lineWidth               = 1.0f;

        VkPipelineMultisampleStateCreateInfo multisampleState{};
        multisampleState.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisampleState.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineColorBlendAttachmentState blendAttachment{};
        blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        if (desc.blendMode == BlendMode::AlphaBlend) {
            blendAttachment.blendEnable         = VK_TRUE;
            blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            blendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            blendAttachment.colorBlendOp        = VK_BLEND_OP_ADD;
            blendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            blendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            blendAttachment.alphaBlendOp        = VK_BLEND_OP_ADD;
        }
        else {
            blendAttachment.blendEnable = VK_FALSE;
        }

        std::vector<VkPipelineColorBlendAttachmentState> blendAttachments(vkColorFormats.size(), blendAttachment);

        VkPipelineColorBlendStateCreateInfo colorBlendState{};
        colorBlendState.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        colorBlendState.logicOpEnable   = VK_FALSE;
        colorBlendState.attachmentCount = static_cast<uint32_t>(blendAttachments.size());
        colorBlendState.pAttachments    = blendAttachments.data();

        const std::array<VkDynamicState, 2> dynamicStates{
            VK_DYNAMIC_STATE_VIEWPORT,
            VK_DYNAMIC_STATE_SCISSOR
        };

        VkPipelineDynamicStateCreateInfo dynamicState{};
        dynamicState.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
        dynamicState.pDynamicStates    = dynamicStates.data();

        VkPipelineRenderingCreateInfo renderingCreateInfo{};
        renderingCreateInfo.sType                   = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        renderingCreateInfo.colorAttachmentCount    = static_cast<uint32_t>(vkColorFormats.size());
        renderingCreateInfo.pColorAttachmentFormats = vkColorFormats.data();

        VkPipelineDepthStencilStateCreateInfo depthStencilState{};
        const bool                            hasDepth = (desc.depthAttachmentFormat != Format::Unknown);
        if (hasDepth) {
            const VkFormat vkDepthFormat              = detail::toVkFormat(static_cast<uint32_t>(desc.depthAttachmentFormat));
            renderingCreateInfo.depthAttachmentFormat = vkDepthFormat;
            if (desc.depthAttachmentFormat == Format::D24UnormS8Uint) {
                renderingCreateInfo.stencilAttachmentFormat = vkDepthFormat;
            }

            depthStencilState.sType             = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            depthStencilState.depthTestEnable   = desc.depthTestEnable ? VK_TRUE : VK_FALSE;
            depthStencilState.depthWriteEnable  = desc.depthWriteEnable ? VK_TRUE : VK_FALSE;
            depthStencilState.depthCompareOp    = detail::toVkCompareOp(static_cast<uint32_t>(desc.depthCompareOp));
            depthStencilState.stencilTestEnable = VK_FALSE;
        }

        VkGraphicsPipelineCreateInfo pipelineCreateInfo{};
        pipelineCreateInfo.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipelineCreateInfo.pNext               = &renderingCreateInfo;
        pipelineCreateInfo.stageCount          = static_cast<uint32_t>(shaderStages.size());
        pipelineCreateInfo.pStages             = shaderStages.data();
        pipelineCreateInfo.pVertexInputState   = &vertexInputState;
        pipelineCreateInfo.pInputAssemblyState = &inputAssemblyState;
        pipelineCreateInfo.pViewportState      = &viewportState;
        pipelineCreateInfo.pRasterizationState = &rasterizationState;
        pipelineCreateInfo.pMultisampleState   = &multisampleState;
        pipelineCreateInfo.pDepthStencilState  = hasDepth ? &depthStencilState : nullptr;
        pipelineCreateInfo.pColorBlendState    = &colorBlendState;
        pipelineCreateInfo.pDynamicState       = &dynamicState;
        pipelineCreateInfo.layout              = vkLayout;
        pipelineCreateInfo.renderPass          = VK_NULL_HANDLE;
        pipelineCreateInfo.subpass             = 0u;

        VkPipeline     vkPipeline     = VK_NULL_HANDLE;
        const VkResult pipelineResult = state->dispatch.createGraphicsPipelines(
            state->device,
            VK_NULL_HANDLE,
            1u,
            &pipelineCreateInfo,
            nullptr,
            &vkPipeline
        );
        if (pipelineResult != VK_SUCCESS || vkPipeline == VK_NULL_HANDLE) {
            state->dispatch.destroyPipelineLayout(state->device, vkLayout, nullptr);
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateGraphicsPipelines failed: "} + std::string{detail::vkResultName(pipelineResult)},
                static_cast<int64_t>(pipelineResult)
            );
        }

        const PipelineRecord record{
            .nativePipeline        = detail::handleToUint64(vkPipeline),
            .nativeLayout          = detail::handleToUint64(vkLayout),
            .maxPushConstantSize   = maxPushConstantSize,
            .pushConstantStageMask = pushConstantStageMask,
            .usesBindlessTextures  = desc.useBindlessTextures
        };

        return baseDevice.pipelinePool.emplace(record);
    }

    bool handle::Device::isPipelineAlive(PipelineHandle pipeline) const noexcept {
        return baseDevice.pipelinePool.isAlive(pipeline);
    }

    bool handle::Device::destroyPipeline(PipelineHandle pipeline) noexcept {
        PipelineRecord* record = baseDevice.pipelinePool.get(pipeline);
        if (record == nullptr) {
            return false;
        }

        if (baseDevice.nativeState != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
            if (state->device != VK_NULL_HANDLE) {
                if (state->dispatch.destroyPipeline != nullptr && record->nativePipeline != 0u) {
                    state->dispatch.destroyPipeline(state->device, detail::uint64ToHandle<VkPipeline>(record->nativePipeline), nullptr);
                }
                if (state->dispatch.destroyPipelineLayout != nullptr && record->nativeLayout != 0u) {
                    state->dispatch.destroyPipelineLayout(state->device, detail::uint64ToHandle<VkPipelineLayout>(record->nativeLayout), nullptr);
                }
            }
            record->nativePipeline = 0u;
            record->nativeLayout   = 0u;
        }

        return baseDevice.pipelinePool.destroy(pipeline);
    }

    aru::base::Result<void> handle::Device::deferDestroyPipeline(PipelineHandle pipeline, const handle::TimelineSemaphore& timeline, uint64_t retireValue) {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const PipelineRecord* record = baseDevice.pipelinePool.get(pipeline);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Pipeline handle is invalid or expired");
        }
        if (!timeline.isValid() || timeline.baseSemaphore.ownerDeviceState != baseDevice.nativeState) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Timeline semaphore is invalid or does not belong to this device");
        }

        baseDevice.deferredPipelineDestructions.push_back(PendingPipelineDestroy{
            .nativePipeline = record->nativePipeline,
            .nativeLayout   = record->nativeLayout,
            .timelineId     = timeline.id(),
            .retireValue    = retireValue
        });

        static_cast<void>(baseDevice.pipelinePool.destroy(pipeline));
        return {};
    }

    size_t handle::Device::pipelineCount() const noexcept {
        return baseDevice.pipelinePool.size();
    }
}
