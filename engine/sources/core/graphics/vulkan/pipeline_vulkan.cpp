module;
#include "vulkan_internal.hpp"

#include <algorithm>
#include <array>
#include <cmath>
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

        inline constexpr auto valid_shader_stage_mask = uint32_t{0x00000007u};

        [[nodiscard]] constexpr bool isValidColorFormat(Format format) noexcept {
            switch (format) {
                case Format::R8G8B8A8Unorm:
                case Format::R8G8B8A8Srgb:
                case Format::B8G8R8A8Unorm:
                case Format::B8G8R8A8Srgb:
                case Format::R16G16B16A16Sfloat:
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
                case BlendMode::Additive:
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

    aru::base::Result<PipelineHandle> Device::createGraphicsPipeline(const GraphicsPipelineDesc& desc) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(native_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createPipelineLayout == nullptr || state->dispatch.destroyPipelineLayout == nullptr || state->dispatch.createGraphicsPipelines == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Required pipeline dispatch functions are not resolved");
        }

        const auto has_color = !desc.color_attachment_formats.empty();
        const auto has_depth = (desc.depth_attachment_format != Format::Unknown);
        if (!has_color && !has_depth) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Graphics pipeline requires at least one color or depth attachment format");
        }

        const auto* vertex_record = shader_pool.get(desc.vertex_stage.shader);
        if (vertex_record == nullptr || vertex_record->native_module == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Vertex shader handle is invalid or expired");
        }
        const auto use_fragment_stage = has_color || desc.fragment_stage.shader.isValid();
        const ShaderRecord* fragment_record = nullptr;
        if (use_fragment_stage) {
            fragment_record = shader_pool.get(desc.fragment_stage.shader);
            if (fragment_record == nullptr || fragment_record->native_module == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Fragment shader handle is invalid or expired");
            }
        }

        if (desc.vertex_stage.stage != ShaderStageFlag::Vertex) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Vertex stage descriptor must use ShaderStageFlag::Vertex");
        }
        if (desc.vertex_stage.entry_point.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Vertex shader entry point must not be empty");
        }
        if (use_fragment_stage) {
            if (desc.fragment_stage.stage != ShaderStageFlag::Fragment) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Fragment stage descriptor must use ShaderStageFlag::Fragment");
            }
            if (desc.fragment_stage.entry_point.empty()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Fragment shader entry point must not be empty");
            }
        }

        auto vk_color_formats = std::vector<VkFormat>{};
        vk_color_formats.reserve(desc.color_attachment_formats.size());
        for (const auto format : desc.color_attachment_formats) {
            if (!isValidColorFormat(format)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Graphics pipeline contains an invalid color attachment format");
            }
            vk_color_formats.push_back(detail::toVkFormat(static_cast<uint32_t>(format)));
        }

        if (!isValidDepthFormat(desc.depth_attachment_format)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Graphics pipeline contains an invalid depth attachment format");
        }
        if (desc.depth_bias_enable && (!std::isfinite(desc.depth_bias_constant_factor) || !std::isfinite(desc.depth_bias_slope_factor))) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Depth bias factors must be finite when depth_bias_enable is true");
        }

        if (!isValidTopology(desc.topology)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported primitive topology");
        }
        if (!isValidPolygonMode(desc.polygon_mode)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported polygon mode");
        }
        if (desc.polygon_mode == PolygonMode::Line && !state->fillModeNonSolid) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "PolygonMode::Line requires fillModeNonSolid device feature");
        }
        if (!isValidCullMode(desc.cull_mode)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported cull mode");
        }
        if (!isValidFrontFace(desc.front_face)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported front face winding");
        }
        if (!isValidBlendMode(desc.blend_mode)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported blend mode");
        }
        if (!isValidCompareOp(desc.depth_compare_op)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported depth compare operation");
        }

        auto vk_push_constants = std::vector<VkPushConstantRange>{};
        vk_push_constants.reserve(desc.push_constant_ranges.size());
        auto max_push_constant_size   = uint32_t{0u};
        auto push_constant_stage_mask = uint32_t{0u};

        for (const auto& range : desc.push_constant_ranges) {
            if (range.stages.empty() || (range.stages.bits() & ~valid_shader_stage_mask) != 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Push constant range has invalid or empty stage flags");
            }
            if (range.size == 0u || (range.offset % 4u) != 0u || (range.size % 4u) != 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Push constant range size must be > 0 and offset/size must be 4-byte aligned");
            }
            if (range.offset > state->maxPushConstantsSize || range.size > (state->maxPushConstantsSize - range.offset)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Push constant range exceeds device maxPushConstantsSize");
            }

            max_push_constant_size    = std::max(max_push_constant_size, range.offset + range.size);
            push_constant_stage_mask |= range.stages.bits();

            vk_push_constants.push_back(VkPushConstantRange{
                .stageFlags = detail::toVkShaderStageFlags(range.stages.bits()),
                .offset     = range.offset,
                .size       = range.size
            });
        }

        if (desc.use_bindless_textures && state->bindlessSetLayout == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Global bindless descriptor set layout is not initialized");
        }

        auto layout_create_info                   = VkPipelineLayoutCreateInfo{};
        layout_create_info.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layout_create_info.setLayoutCount         = desc.use_bindless_textures ? 1u : 0u;
        layout_create_info.pSetLayouts            = desc.use_bindless_textures ? &state->bindlessSetLayout : nullptr;
        layout_create_info.pushConstantRangeCount = static_cast<uint32_t>(vk_push_constants.size());
        layout_create_info.pPushConstantRanges    = vk_push_constants.empty() ? nullptr : vk_push_constants.data();

        auto       vk_layout     = VkPipelineLayout{VK_NULL_HANDLE};
        const auto layout_result = state->dispatch.createPipelineLayout(state->device, &layout_create_info, nullptr, &vk_layout);
        if (layout_result != VK_SUCCESS || vk_layout == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreatePipelineLayout failed: "} + std::string{detail::vkResultName(layout_result)},
                static_cast<int64_t>(layout_result)
            );
        }

        const auto vertex_entry_point   = std::string{desc.vertex_stage.entry_point};
        const auto fragment_entry_point = use_fragment_stage ? std::string{desc.fragment_stage.entry_point} : std::string{};

        auto shader_stages      = std::array<VkPipelineShaderStageCreateInfo, 2>{};
        shader_stages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        shader_stages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
        shader_stages[0].module = detail::uint64ToHandle<VkShaderModule>(vertex_record->native_module);
        shader_stages[0].pName  = vertex_entry_point.c_str();
        auto stage_count        = uint32_t{1u};

        if (use_fragment_stage) {
            shader_stages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            shader_stages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
            shader_stages[1].module = detail::uint64ToHandle<VkShaderModule>(fragment_record->native_module);
            shader_stages[1].pName  = fragment_entry_point.c_str();
            stage_count             = 2u;
        }

        auto vertex_input_state  = VkPipelineVertexInputStateCreateInfo{};
        vertex_input_state.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

        auto input_assembly_state                   = VkPipelineInputAssemblyStateCreateInfo{};
        input_assembly_state.sType                  = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        input_assembly_state.topology               = detail::toVkPrimitiveTopology(static_cast<uint32_t>(desc.topology));
        input_assembly_state.primitiveRestartEnable = VK_FALSE;

        auto viewport_state          = VkPipelineViewportStateCreateInfo{};
        viewport_state.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewport_state.viewportCount = 1u;
        viewport_state.scissorCount  = 1u;

        auto rasterization_state                    = VkPipelineRasterizationStateCreateInfo{};
        rasterization_state.sType                   = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rasterization_state.depthClampEnable        = VK_FALSE;
        rasterization_state.rasterizerDiscardEnable = VK_FALSE;
        rasterization_state.polygonMode             = detail::toVkPolygonMode(static_cast<uint32_t>(desc.polygon_mode));
        rasterization_state.cullMode                = detail::toVkCullModeFlags(static_cast<uint32_t>(desc.cull_mode));
        rasterization_state.frontFace               = detail::toVkFrontFace(static_cast<uint32_t>(desc.front_face));
        rasterization_state.depthBiasEnable         = desc.depth_bias_enable ? VK_TRUE : VK_FALSE;
        rasterization_state.depthBiasConstantFactor = desc.depth_bias_enable ? desc.depth_bias_constant_factor : 0.0f;
        rasterization_state.depthBiasClamp          = 0.0f;
        rasterization_state.depthBiasSlopeFactor    = desc.depth_bias_enable ? desc.depth_bias_slope_factor : 0.0f;
        rasterization_state.lineWidth               = 1.0f;

        auto multisample_state                 = VkPipelineMultisampleStateCreateInfo{};
        multisample_state.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisample_state.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        auto blend_attachment           = VkPipelineColorBlendAttachmentState{};
        blend_attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        if (desc.blend_mode == BlendMode::AlphaBlend) {
            blend_attachment.blendEnable         = VK_TRUE;
            blend_attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            blend_attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            blend_attachment.colorBlendOp        = VK_BLEND_OP_ADD;
            blend_attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            blend_attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            blend_attachment.alphaBlendOp        = VK_BLEND_OP_ADD;
        }
        else if (desc.blend_mode == BlendMode::Additive) {
            blend_attachment.blendEnable         = VK_TRUE;
            blend_attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            blend_attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
            blend_attachment.colorBlendOp        = VK_BLEND_OP_ADD;
            blend_attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            blend_attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            blend_attachment.alphaBlendOp        = VK_BLEND_OP_ADD;
        }
        else {
            blend_attachment.blendEnable = VK_FALSE;
        }

        auto blend_attachments = std::vector<VkPipelineColorBlendAttachmentState>(vk_color_formats.size(), blend_attachment);

        auto color_blend_state            = VkPipelineColorBlendStateCreateInfo{};
        color_blend_state.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        color_blend_state.logicOpEnable   = VK_FALSE;
        color_blend_state.attachmentCount = static_cast<uint32_t>(blend_attachments.size());
        color_blend_state.pAttachments    = blend_attachments.empty() ? nullptr : blend_attachments.data();

        const auto dynamic_states = std::array<VkDynamicState, 2>{
            VK_DYNAMIC_STATE_VIEWPORT,
            VK_DYNAMIC_STATE_SCISSOR
        };

        auto dynamic_state              = VkPipelineDynamicStateCreateInfo{};
        dynamic_state.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamic_state.dynamicStateCount = static_cast<uint32_t>(dynamic_states.size());
        dynamic_state.pDynamicStates    = dynamic_states.data();

        auto rendering_create_info                    = VkPipelineRenderingCreateInfo{};
        rendering_create_info.sType                   = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        rendering_create_info.colorAttachmentCount    = static_cast<uint32_t>(vk_color_formats.size());
        rendering_create_info.pColorAttachmentFormats = vk_color_formats.empty() ? nullptr : vk_color_formats.data();

        auto depth_stencil_state = VkPipelineDepthStencilStateCreateInfo{};
        if (has_depth) {
            const auto vk_depth_format                  = detail::toVkFormat(static_cast<uint32_t>(desc.depth_attachment_format));
            rendering_create_info.depthAttachmentFormat = vk_depth_format;
            if (desc.depth_attachment_format == Format::D24UnormS8Uint) {
                rendering_create_info.stencilAttachmentFormat = vk_depth_format;
            }

            depth_stencil_state.sType             = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            depth_stencil_state.depthTestEnable   = desc.depth_test_enable ? VK_TRUE : VK_FALSE;
            depth_stencil_state.depthWriteEnable  = desc.depth_write_enable ? VK_TRUE : VK_FALSE;
            depth_stencil_state.depthCompareOp    = detail::toVkCompareOp(static_cast<uint32_t>(desc.depth_compare_op));
            depth_stencil_state.stencilTestEnable = VK_FALSE;
        }

        auto pipeline_create_info                = VkGraphicsPipelineCreateInfo{};
        pipeline_create_info.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipeline_create_info.pNext               = &rendering_create_info;
        pipeline_create_info.stageCount          = stage_count;
        pipeline_create_info.pStages             = shader_stages.data();
        pipeline_create_info.pVertexInputState   = &vertex_input_state;
        pipeline_create_info.pInputAssemblyState = &input_assembly_state;
        pipeline_create_info.pViewportState      = &viewport_state;
        pipeline_create_info.pRasterizationState = &rasterization_state;
        pipeline_create_info.pMultisampleState   = &multisample_state;
        pipeline_create_info.pDepthStencilState  = has_depth ? &depth_stencil_state : nullptr;
        pipeline_create_info.pColorBlendState    = &color_blend_state;
        pipeline_create_info.pDynamicState       = &dynamic_state;
        pipeline_create_info.layout              = vk_layout;
        pipeline_create_info.renderPass          = VK_NULL_HANDLE;
        pipeline_create_info.subpass             = 0u;

        auto       vk_pipeline     = VkPipeline{VK_NULL_HANDLE};
        const auto pipeline_result = state->dispatch.createGraphicsPipelines(
            state->device,
            state->pipelineCache,
            1u,
            &pipeline_create_info,
            nullptr,
            &vk_pipeline
        );
        if (pipeline_result != VK_SUCCESS || vk_pipeline == VK_NULL_HANDLE) {
            state->dispatch.destroyPipelineLayout(state->device, vk_layout, nullptr);
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateGraphicsPipelines failed: "} + std::string{detail::vkResultName(pipeline_result)},
                static_cast<int64_t>(pipeline_result)
            );
        }

        const auto record = PipelineRecord{
            .native_pipeline          = detail::handleToUint64(vk_pipeline),
            .native_layout            = detail::handleToUint64(vk_layout),
            .max_push_constant_size   = max_push_constant_size,
            .push_constant_stage_mask = push_constant_stage_mask,
            .uses_bindless_textures   = desc.use_bindless_textures
        };

        return pipeline_pool.emplace(record);
    }

    bool Device::isPipelineAlive(PipelineHandle pipeline) const noexcept {
        return pipeline_pool.isAlive(pipeline);
    }

    bool Device::destroyPipeline(PipelineHandle pipeline) noexcept {
        auto* record = pipeline_pool.get(pipeline);
        if (record == nullptr) {
            return false;
        }

        if (native_state != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(native_state);
            if (state->device != VK_NULL_HANDLE) {
                if (state->dispatch.destroyPipeline != nullptr && record->native_pipeline != 0u) {
                    state->dispatch.destroyPipeline(state->device, detail::uint64ToHandle<VkPipeline>(record->native_pipeline), nullptr);
                }
                if (state->dispatch.destroyPipelineLayout != nullptr && record->native_layout != 0u) {
                    state->dispatch.destroyPipelineLayout(state->device, detail::uint64ToHandle<VkPipelineLayout>(record->native_layout), nullptr);
                }
            }
            record->native_pipeline = 0u;
            record->native_layout   = 0u;
        }

        return pipeline_pool.destroy(pipeline);
    }

    aru::base::Result<void> Device::deferDestroyPipeline(PipelineHandle pipeline, const TimelineSemaphore& timeline, uint64_t retire_value) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const auto* record = pipeline_pool.get(pipeline);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Pipeline handle is invalid or expired");
        }
        if (!timeline.isValid() || timeline.owner_device_state != native_state) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Timeline semaphore is invalid or does not belong to this device");
        }

        deferred_pipeline_destructions.push_back(PendingPipelineDestroy{
            .native_pipeline = record->native_pipeline,
            .native_layout   = record->native_layout,
            .timeline_id     = timeline.id(),
            .retire_value    = retire_value
        });

        static_cast<void>(pipeline_pool.destroy(pipeline));
        return {};
    }

    size_t Device::pipelineCount() const noexcept {
        return pipeline_pool.size();
    }
}
