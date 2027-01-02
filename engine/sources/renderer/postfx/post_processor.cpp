module;
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <new>
#include <span>

module aru.renderer;

import aru.core;
import :postfx.PostProcessor;

namespace {
    struct alignas(16) GpuPostFxPushConstants {
        uint32_t pass_mode{0u};
        uint32_t src_texture_index{0u};
        uint32_t bloom_texture_index{0u};
        uint32_t flags{0u};
        float    texel_size_x{0.0f};
        float    texel_size_y{0.0f};
        float    bloom_threshold{0.75f};
        float    bloom_knee{0.45f};
        float    bloom_intensity{0.55f};
        float    exposure{1.05f};
        float    fxaa_span_max{8.0f};
        float    pad0{0.0f};
    };

    static_assert(sizeof(GpuPostFxPushConstants) == 48u);

    [[nodiscard]] aru::base::Result<aru::graphics::PipelineHandle> createPostFxPipeline(
        aru::graphics::Device&      device,
        aru::graphics::Format       color_format,
        aru::graphics::ShaderHandle shader
    ) {
        const auto color_formats = std::array<aru::graphics::Format, 1>{color_format};
        const auto push_ranges   = std::array<aru::graphics::PushConstantRange, 1>{
            aru::graphics::PushConstantRange{
                .stages = aru::graphics::ShaderStageFlag::Fragment,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(GpuPostFxPushConstants))
            }
        };

        auto pipe_desc         = aru::graphics::GraphicsPipelineDesc{};
        pipe_desc.vertex_stage = aru::graphics::ShaderStageDesc{
            .shader      = shader,
            .stage       = aru::graphics::ShaderStageFlag::Vertex,
            .entry_point = "vsMain"
        };
        pipe_desc.fragment_stage = aru::graphics::ShaderStageDesc{
            .shader      = shader,
            .stage       = aru::graphics::ShaderStageFlag::Fragment,
            .entry_point = "fsMain"
        };
        pipe_desc.color_attachment_formats = color_formats;
        pipe_desc.depth_attachment_format  = aru::graphics::Format::Unknown;
        pipe_desc.push_constant_ranges     = push_ranges;
        pipe_desc.topology                 = aru::graphics::PrimitiveTopology::TriangleList;
        pipe_desc.polygon_mode             = aru::graphics::PolygonMode::Fill;
        pipe_desc.cull_mode                = aru::graphics::CullMode::None;
        pipe_desc.front_face               = aru::graphics::FrontFace::CounterClockwise;
        pipe_desc.blend_mode               = aru::graphics::BlendMode::Opaque;
        pipe_desc.use_bindless_textures    = true;
        pipe_desc.depth_test_enable        = false;
        pipe_desc.depth_write_enable       = false;
        pipe_desc.depth_compare_op         = aru::graphics::CompareOp::Always;

        return device.createGraphicsPipeline(pipe_desc);
    }

    void setFullViewportAndScissor(const aru::graphics::CommandBuffer& cmd, aru::graphics::Extent2D ext) noexcept {
        cmd.setViewport(aru::graphics::Viewport{
            .x         = 0.0f,
            .y         = 0.0f,
            .width     = static_cast<float>(ext.width),
            .height    = static_cast<float>(ext.height),
            .min_depth = 0.0f,
            .max_depth = 1.0f
        });
        cmd.setScissor(aru::graphics::Rect2D{
            .x      = 0,
            .y      = 0,
            .width  = ext.width,
            .height = ext.height
        });
    }

    [[nodiscard]] aru::base::Result<void> dispatchFullscreenPass(
        const aru::graphics::CommandBuffer& cmd,
        aru::graphics::PipelineHandle       pipeline,
        aru::graphics::Extent2D             target_extent,
        const GpuPostFxPushConstants&       pc
    ) {
        if (const auto b_res = cmd.bindGraphicsPipeline(pipeline); !b_res.has_value()) {
            return b_res;
        }
        setFullViewportAndScissor(cmd, target_extent);
        const auto bytes = std::span<const std::byte>{reinterpret_cast<const std::byte*>(&pc), sizeof(pc)};
        if (const auto p_res = cmd.pushConstants(pipeline, aru::graphics::ShaderStageFlag::Fragment, 0u, bytes); !p_res.has_value()) {
            return p_res;
        }
        cmd.draw(3u, 1u, 0u, 0u);
        return {};
    }

    [[nodiscard]] GpuPostFxPushConstants sanitizeSettings(
        const aru::renderer::PostFxSettings& settings,
        uint32_t                             pass_mode,
        uint32_t                             src_tex,
        uint32_t                             bloom_tex,
        aru::graphics::Extent2D              sample_extent
    ) noexcept {
        auto flags = uint32_t{0u};
        if (settings.bloom_enabled) {
            flags |= 1u;
        }
        if (settings.fxaa_enabled) {
            flags |= 2u;
        }
        const auto inv_w = (sample_extent.width > 0u) ? (1.0f / static_cast<float>(sample_extent.width)) : 0.0f;
        const auto inv_h = (sample_extent.height > 0u) ? (1.0f / static_cast<float>(sample_extent.height)) : 0.0f;
        const auto thr   = std::isfinite(settings.bloom_threshold) ? std::max(0.0f, settings.bloom_threshold) : 0.75f;
        const auto knee  = std::isfinite(settings.bloom_knee) ? std::max(0.0f, settings.bloom_knee) : 0.45f;
        const auto inten = std::isfinite(settings.bloom_intensity) ? std::max(0.0f, settings.bloom_intensity) : 0.55f;
        const auto exp   = std::isfinite(settings.exposure) ? std::clamp(settings.exposure, 0.05f, 8.0f) : 1.05f;
        const auto span  = std::isfinite(settings.fxaa_span_max) ? std::clamp(settings.fxaa_span_max, 1.0f, 16.0f) : 8.0f;

        return GpuPostFxPushConstants{
            .pass_mode           = pass_mode,
            .src_texture_index   = src_tex,
            .bloom_texture_index = bloom_tex,
            .flags               = flags,
            .texel_size_x        = inv_w,
            .texel_size_y        = inv_h,
            .bloom_threshold     = thr,
            .bloom_knee          = knee,
            .bloom_intensity     = inten,
            .exposure            = exp,
            .fxaa_span_max       = span,
            .pad0                = 0.0f
        };
    }
}

namespace aru::renderer {
    void PostProcessor::releaseTargets(aru::graphics::Device& device) noexcept {
        if (bloom_b_bindless != aru::graphics::invalid_bindless_index) {
            static_cast<void>(device.unregisterBindlessTexture(bloom_b_bindless));
            bloom_b_bindless = aru::graphics::invalid_bindless_index;
        }
        if (bloom_a_bindless != aru::graphics::invalid_bindless_index) {
            static_cast<void>(device.unregisterBindlessTexture(bloom_a_bindless));
            bloom_a_bindless = aru::graphics::invalid_bindless_index;
        }
        if (hdr_bindless != aru::graphics::invalid_bindless_index) {
            static_cast<void>(device.unregisterBindlessTexture(hdr_bindless));
            hdr_bindless = aru::graphics::invalid_bindless_index;
        }

        if (bloom_b.isValid()) {
            static_cast<void>(device.destroyImage(bloom_b));
            bloom_b = {};
        }
        if (bloom_a.isValid()) {
            static_cast<void>(device.destroyImage(bloom_a));
            bloom_a = {};
        }
        if (hdr_image.isValid()) {
            static_cast<void>(device.destroyImage(hdr_image));
            hdr_image = {};
        }

        current_extent      = {};
        bloom_extent        = {};
        hdr_initialized     = false;
        bloom_a_initialized = false;
        bloom_b_initialized = false;
    }

    aru::base::Result<void> PostProcessor::allocateTargets(aru::graphics::Device& device, aru::graphics::Extent2D target_extent) {
        if (target_extent.width == 0u || target_extent.height == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "PostProcessor extent must be non-zero.");
        }

        const auto half_extent = aru::graphics::Extent2D{
            .width  = std::max(target_extent.width / 2u, 1u),
            .height = std::max(target_extent.height / 2u, 1u)
        };
        const auto usage = aru::base::Flags<aru::graphics::ImageUsageFlag>{aru::graphics::ImageUsageFlag::ColorAttachment} |
                           aru::graphics::ImageUsageFlag::Sampled;

        auto hdr_res = device.createImage(aru::graphics::ImageDesc{
            .extent = target_extent,
            .format = aru::graphics::Format::R16G16B16A16Sfloat,
            .usage  = usage
        });
        if (!hdr_res) {
            return std::unexpected(std::move(hdr_res.error()));
        }

        auto ba_res = device.createImage(aru::graphics::ImageDesc{
            .extent = half_extent,
            .format = aru::graphics::Format::R16G16B16A16Sfloat,
            .usage  = usage
        });
        if (!ba_res) {
            static_cast<void>(device.destroyImage(*hdr_res));
            return std::unexpected(std::move(ba_res.error()));
        }

        auto bb_res = device.createImage(aru::graphics::ImageDesc{
            .extent = half_extent,
            .format = aru::graphics::Format::R16G16B16A16Sfloat,
            .usage  = usage
        });
        if (!bb_res) {
            static_cast<void>(device.destroyImage(*ba_res));
            static_cast<void>(device.destroyImage(*hdr_res));
            return std::unexpected(std::move(bb_res.error()));
        }

        auto h_idx = device.registerBindlessTexture(*hdr_res, sampler);
        if (!h_idx) {
            static_cast<void>(device.destroyImage(*bb_res));
            static_cast<void>(device.destroyImage(*ba_res));
            static_cast<void>(device.destroyImage(*hdr_res));
            return std::unexpected(std::move(h_idx.error()));
        }
        auto a_idx = device.registerBindlessTexture(*ba_res, sampler);
        if (!a_idx) {
            static_cast<void>(device.unregisterBindlessTexture(*h_idx));
            static_cast<void>(device.destroyImage(*bb_res));
            static_cast<void>(device.destroyImage(*ba_res));
            static_cast<void>(device.destroyImage(*hdr_res));
            return std::unexpected(std::move(a_idx.error()));
        }
        auto b_idx = device.registerBindlessTexture(*bb_res, sampler);
        if (!b_idx) {
            static_cast<void>(device.unregisterBindlessTexture(*a_idx));
            static_cast<void>(device.unregisterBindlessTexture(*h_idx));
            static_cast<void>(device.destroyImage(*bb_res));
            static_cast<void>(device.destroyImage(*ba_res));
            static_cast<void>(device.destroyImage(*hdr_res));
            return std::unexpected(std::move(b_idx.error()));
        }

        hdr_image           = *hdr_res;
        bloom_a             = *ba_res;
        bloom_b             = *bb_res;
        hdr_bindless        = *h_idx;
        bloom_a_bindless    = *a_idx;
        bloom_b_bindless    = *b_idx;
        current_extent      = target_extent;
        bloom_extent        = half_extent;
        hdr_initialized     = false;
        bloom_a_initialized = false;
        bloom_b_initialized = false;
        return {};
    }

    aru::base::Result<void> PostProcessor::resize(aru::graphics::Device& device, aru::graphics::Extent2D new_extent) {
        if (new_extent.width == 0u || new_extent.height == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "PostProcessor resize extent must be non-zero.");
        }
        if (new_extent == current_extent && hdr_image.isValid()) {
            return {};
        }
        releaseTargets(device);
        return allocateTargets(device, new_extent);
    }

    aru::base::Result<void> PostProcessor::beginHdrScenePass(
        const aru::graphics::CommandBuffer&       cmd,
        aru::graphics::ImageHandle                depth_image,
        const aru::graphics::ColorAttachmentDesc& color_attachment,
        const aru::graphics::DepthAttachmentDesc& depth_attachment
    ) {
        if (!hdr_image.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "PostProcessor HDR image is not initialized.");
        }
        const auto old_layout = hdr_initialized ? aru::graphics::ImageLayout::ShaderReadOnly : aru::graphics::ImageLayout::Undefined;
        if (const auto t_res = cmd.transitionImage(hdr_image, old_layout, aru::graphics::ImageLayout::ColorAttachment); !t_res.has_value()) {
            return t_res;
        }
        hdr_initialized = true;
        return cmd.beginRendering(hdr_image, color_attachment, depth_image, depth_attachment);
    }

    aru::base::Result<uint32_t> PostProcessor::runBloomPasses(const aru::graphics::CommandBuffer& cmd, const PostFxSettings& settings) {
        const auto color_att = aru::graphics::ColorAttachmentDesc{
            .load_op  = aru::graphics::LoadOp::DontCare,
            .store_op = aru::graphics::StoreOp::Store
        };

        // Pass 1: HDR -> bloom_a (half-res soft-knee bright extract).
        const auto ba_old = bloom_a_initialized ? aru::graphics::ImageLayout::ShaderReadOnly : aru::graphics::ImageLayout::Undefined;
        if (const auto r = cmd.transitionImage(bloom_a, ba_old, aru::graphics::ImageLayout::ColorAttachment); !r.has_value()) {
            return std::unexpected(r.error());
        }
        bloom_a_initialized = true;
        if (const auto r = cmd.beginRendering(bloom_a, color_att); !r.has_value()) {
            return std::unexpected(r.error());
        }
        const auto pc_extract = sanitizeSettings(settings, 1u, hdr_bindless, 0u, current_extent);
        const auto d1         = dispatchFullscreenPass(cmd, hdr_pipeline, bloom_extent, pc_extract);
        cmd.endRendering();
        if (!d1.has_value()) {
            return std::unexpected(d1.error());
        }
        if (const auto r = cmd.transitionImage(bloom_a, aru::graphics::ImageLayout::ColorAttachment, aru::graphics::ImageLayout::ShaderReadOnly); !r.has_value()) {
            return std::unexpected(r.error());
        }

        // Pass 2: bloom_a -> bloom_b (horizontal Gaussian blur).
        const auto bb_old = bloom_b_initialized ? aru::graphics::ImageLayout::ShaderReadOnly : aru::graphics::ImageLayout::Undefined;
        if (const auto r = cmd.transitionImage(bloom_b, bb_old, aru::graphics::ImageLayout::ColorAttachment); !r.has_value()) {
            return std::unexpected(r.error());
        }
        bloom_b_initialized = true;
        if (const auto r = cmd.beginRendering(bloom_b, color_att); !r.has_value()) {
            return std::unexpected(r.error());
        }
        const auto pc_blur_h = sanitizeSettings(settings, 2u, bloom_a_bindless, 0u, bloom_extent);
        const auto d2        = dispatchFullscreenPass(cmd, hdr_pipeline, bloom_extent, pc_blur_h);
        cmd.endRendering();
        if (!d2.has_value()) {
            return std::unexpected(d2.error());
        }
        if (const auto r = cmd.transitionImage(bloom_b, aru::graphics::ImageLayout::ColorAttachment, aru::graphics::ImageLayout::ShaderReadOnly); !r.has_value()) {
            return std::unexpected(r.error());
        }

        // Pass 3: bloom_b -> bloom_a (vertical Gaussian blur).
        if (const auto r = cmd.transitionImage(bloom_a, aru::graphics::ImageLayout::ShaderReadOnly, aru::graphics::ImageLayout::ColorAttachment); !r.has_value()) {
            return std::unexpected(r.error());
        }
        if (const auto r = cmd.beginRendering(bloom_a, color_att); !r.has_value()) {
            return std::unexpected(r.error());
        }
        const auto pc_blur_v = sanitizeSettings(settings, 3u, bloom_b_bindless, 0u, bloom_extent);
        const auto d3        = dispatchFullscreenPass(cmd, hdr_pipeline, bloom_extent, pc_blur_v);
        cmd.endRendering();
        if (!d3.has_value()) {
            return std::unexpected(d3.error());
        }
        if (const auto r = cmd.transitionImage(bloom_a, aru::graphics::ImageLayout::ColorAttachment, aru::graphics::ImageLayout::ShaderReadOnly); !r.has_value()) {
            return std::unexpected(r.error());
        }

        return 3u;
    }

    aru::base::Result<uint32_t> PostProcessor::executeToSwapchain(
        const aru::graphics::CommandBuffer& cmd,
        const aru::graphics::Swapchain&     swapchain,
        uint32_t                            image_index,
        const PostFxSettings&               settings
    ) {
        last_draw_calls = 0u;
        if (!hdr_image.isValid() || !output_pipeline.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "PostProcessor is not initialized.");
        }
        if (const auto r = cmd.transitionImage(hdr_image, aru::graphics::ImageLayout::ColorAttachment, aru::graphics::ImageLayout::ShaderReadOnly); !r.has_value()) {
            return std::unexpected(r.error());
        }

        auto draws = uint32_t{0u};
        if (settings.enabled && settings.bloom_enabled) {
            const auto bloom_res = runBloomPasses(cmd, settings);
            if (!bloom_res) {
                return std::unexpected(bloom_res.error());
            }
            draws += *bloom_res;
        }

        const auto dst_extent = swapchain.extent();
        const auto color_att  = aru::graphics::ColorAttachmentDesc{
            .load_op  = aru::graphics::LoadOp::DontCare,
            .store_op = aru::graphics::StoreOp::Store
        };
        if (const auto r = cmd.beginSwapchainRendering(swapchain, image_index, color_att); !r.has_value()) {
            return std::unexpected(r.error());
        }
        const auto pass_mode = settings.enabled ? 4u : 0u;
        const auto pc        = sanitizeSettings(settings, pass_mode, hdr_bindless, bloom_a_bindless, current_extent);
        const auto d_res     = dispatchFullscreenPass(cmd, output_pipeline, dst_extent, pc);
        cmd.endRendering();
        if (!d_res.has_value()) {
            return std::unexpected(d_res.error());
        }

        last_draw_calls = draws + 1u;
        return last_draw_calls;
    }

    aru::base::Result<uint32_t> PostProcessor::executeToImage(
        const aru::graphics::CommandBuffer& cmd,
        aru::graphics::ImageHandle          dst_image,
        aru::graphics::Extent2D             dst_extent,
        const PostFxSettings&               settings
    ) {
        last_draw_calls = 0u;
        if (!hdr_image.isValid() || !output_pipeline.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "PostProcessor is not initialized.");
        }
        if (const auto r = cmd.transitionImage(hdr_image, aru::graphics::ImageLayout::ColorAttachment, aru::graphics::ImageLayout::ShaderReadOnly); !r.has_value()) {
            return std::unexpected(r.error());
        }

        auto draws = uint32_t{0u};
        if (settings.enabled && settings.bloom_enabled) {
            const auto bloom_res = runBloomPasses(cmd, settings);
            if (!bloom_res) {
                return std::unexpected(bloom_res.error());
            }
            draws += *bloom_res;
        }

        const auto color_att = aru::graphics::ColorAttachmentDesc{
            .load_op  = aru::graphics::LoadOp::DontCare,
            .store_op = aru::graphics::StoreOp::Store
        };
        if (const auto r = cmd.beginRendering(dst_image, color_att); !r.has_value()) {
            return std::unexpected(r.error());
        }
        const auto pass_mode = settings.enabled ? 4u : 0u;
        const auto pc        = sanitizeSettings(settings, pass_mode, hdr_bindless, bloom_a_bindless, current_extent);
        const auto d_res     = dispatchFullscreenPass(cmd, output_pipeline, dst_extent, pc);
        cmd.endRendering();
        if (!d_res.has_value()) {
            return std::unexpected(d_res.error());
        }

        last_draw_calls = draws + 1u;
        return last_draw_calls;
    }

    aru::graphics::ImageHandle PostProcessor::hdrImage() const noexcept {
        return hdr_image;
    }

    aru::graphics::Format PostProcessor::hdrFormat() const noexcept {
        return aru::graphics::Format::R16G16B16A16Sfloat;
    }

    aru::graphics::Format PostProcessor::outputFormat() const noexcept {
        return output_format;
    }

    aru::graphics::Extent2D PostProcessor::extent() const noexcept {
        return current_extent;
    }

    uint32_t PostProcessor::lastDrawCalls() const noexcept {
        return last_draw_calls;
    }

    void PostProcessor::destroy(aru::graphics::Device& device) noexcept {
        releaseTargets(device);
        if (output_pipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(output_pipeline));
            output_pipeline = {};
        }
        if (hdr_pipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(hdr_pipeline));
            hdr_pipeline = {};
        }
        if (shader.isValid()) {
            static_cast<void>(device.destroyShader(shader));
            shader = {};
        }
        if (sampler.isValid()) {
            static_cast<void>(device.destroySampler(sampler));
            sampler = {};
        }
        output_format   = aru::graphics::Format::Unknown;
        last_draw_calls = 0u;
    }

    aru::base::Result<PostProcessorHandle> createPostProcessor(
        aru::graphics::Device&   device,
        const PostProcessorDesc& desc
    ) {
        if (desc.shader_spirv_words.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "PostProcessor SPIR-V words must not be empty.");
        }
        if (desc.output_format == aru::graphics::Format::Unknown) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "PostProcessor output_format must not be Unknown.");
        }
        if (desc.extent.width == 0u || desc.extent.height == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "PostProcessor extent must be non-zero.");
        }

        auto samp_res = device.createSampler(aru::graphics::SamplerDesc{
            .min_filter = aru::graphics::FilterMode::Linear,
            .mag_filter = aru::graphics::FilterMode::Linear,
            .address_u  = aru::graphics::AddressMode::ClampToEdge,
            .address_v  = aru::graphics::AddressMode::ClampToEdge
        });
        if (!samp_res) {
            return std::unexpected(std::move(samp_res.error()));
        }

        auto sh_res = device.createShader(aru::graphics::ShaderDesc{.spirv_words = desc.shader_spirv_words});
        if (!sh_res) {
            static_cast<void>(device.destroySampler(*samp_res));
            return std::unexpected(std::move(sh_res.error()));
        }

        auto hdr_pipe = createPostFxPipeline(device, aru::graphics::Format::R16G16B16A16Sfloat, *sh_res);
        if (!hdr_pipe) {
            static_cast<void>(device.destroyShader(*sh_res));
            static_cast<void>(device.destroySampler(*samp_res));
            return std::unexpected(std::move(hdr_pipe.error()));
        }

        auto out_pipe = createPostFxPipeline(device, desc.output_format, *sh_res);
        if (!out_pipe) {
            static_cast<void>(device.destroyPipeline(*hdr_pipe));
            static_cast<void>(device.destroyShader(*sh_res));
            static_cast<void>(device.destroySampler(*samp_res));
            return std::unexpected(std::move(out_pipe.error()));
        }

        auto* raw = new (std::nothrow) PostProcessor();
        if (raw == nullptr) {
            static_cast<void>(device.destroyPipeline(*out_pipe));
            static_cast<void>(device.destroyPipeline(*hdr_pipe));
            static_cast<void>(device.destroyShader(*sh_res));
            static_cast<void>(device.destroySampler(*samp_res));
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfMemory, "Failed to allocate PostProcessor.");
        }

        auto handle             = aru::base::adoptHandle(raw);
        handle->sampler         = *samp_res;
        handle->shader          = *sh_res;
        handle->hdr_pipeline    = *hdr_pipe;
        handle->output_pipeline = *out_pipe;
        handle->output_format   = desc.output_format;

        if (auto alloc_res = handle->allocateTargets(device, desc.extent); !alloc_res) {
            handle->destroy(device);
            return std::unexpected(std::move(alloc_res.error()));
        }
        return handle;
    }
}
