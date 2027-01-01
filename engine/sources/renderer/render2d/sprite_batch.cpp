module;
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <new>
#include <span>
#include <type_traits>
#include <utility>

module aru.renderer;

import aru.core;
import :render2d.Camera2D;
import :render2d.SpriteBatch;

namespace {
    struct SpritePushConstants {
        aru::math::Vec4 vp_col0{};
        aru::math::Vec4 vp_col1{};
        aru::math::Vec4 vp_col2{};
        aru::math::Vec4 vp_col3{};
        uint64_t        instances_address{0u};
        uint32_t        instance_count{0u};
        uint32_t        pad0{0u};
    };

    static_assert(sizeof(SpritePushConstants) == 80u);
    static_assert(std::is_trivially_copyable_v<SpritePushConstants>);

    inline constexpr auto max_sprite_count = std::numeric_limits<uint32_t>::max() / 6u;

    [[nodiscard]] aru::base::Result<aru::render2d::SpriteInstanceBufferSlot> allocateInstanceSlot(
        aru::graphics::Device& device,
        uint32_t               sprite_capacity
    ) {
        if (sprite_capacity == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch buffer capacity must be greater than zero.");
        }

        const auto stride = static_cast<uint64_t>(sizeof(aru::render2d::GpuSpriteInstance));
        if (static_cast<uint64_t>(sprite_capacity) > std::numeric_limits<uint64_t>::max() / stride) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "SpriteBatch buffer byte size overflow.");
        }

        const auto buf_desc = aru::graphics::BufferDesc{
            .size                = static_cast<uint64_t>(sprite_capacity) * stride,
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
        if (!info_result) {
            static_cast<void>(device.destroyBuffer(buffer));
            return std::unexpected(std::move(info_result.error()));
        }

        if (info_result->device_address == 0u) {
            static_cast<void>(device.destroyBuffer(buffer));
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "SpriteBatch instance buffer returned null device address.");
        }

        return aru::render2d::SpriteInstanceBufferSlot{
            .buffer           = buffer,
            .device_address   = info_result->device_address,
            .capacity_sprites = sprite_capacity
        };
    }

    [[nodiscard]] aru::base::Result<aru::graphics::PipelineHandle> createSpriteBatchPipeline(
        aru::graphics::Device&    device,
        aru::graphics::Format     color_format,
        std::span<const uint32_t> shader_spirv_words
    ) {
        auto shader_result = device.createShader(aru::graphics::ShaderDesc{
            .spirv_words = shader_spirv_words
        });
        if (!shader_result) {
            return std::unexpected(std::move(shader_result.error()));
        }
        const auto shader = *shader_result;

        const auto color_formats = std::array<aru::graphics::Format, 1>{color_format};
        const auto push_ranges   = std::array<aru::graphics::PushConstantRange, 1>{
            aru::graphics::PushConstantRange{
                .stages = aru::graphics::ShaderStageFlag::Vertex,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(SpritePushConstants))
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
        pipe_desc.blend_mode               = aru::graphics::BlendMode::AlphaBlend;
        pipe_desc.use_bindless_textures    = true;

        auto pipeline_result = device.createGraphicsPipeline(pipe_desc);
        static_cast<void>(device.destroyShader(shader));
        return pipeline_result;
    }
}

namespace aru::render2d {
    SpriteBatch::~SpriteBatch() noexcept = default;

    aru::base::Result<SpriteBatchHandle> createSpriteBatch(
        aru::graphics::Device& device,
        const SpriteBatchDesc& desc
    ) {
        if (desc.shader_spirv_words.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch shader SPIR-V must not be empty.");
        }
        if (desc.max_frames_in_flight == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch max_frames_in_flight must be at least 1.");
        }
        if (desc.color_format == aru::graphics::Format::Unknown) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch color_format must not be Unknown.");
        }

        auto pipeline_result = createSpriteBatchPipeline(device, desc.color_format, desc.shader_spirv_words);
        if (!pipeline_result) {
            return std::unexpected(std::move(pipeline_result.error()));
        }

        auto* raw_batch = new (std::nothrow) SpriteBatch();
        if (raw_batch == nullptr) {
            static_cast<void>(device.destroyPipeline(*pipeline_result));
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfMemory, "Failed to allocate SpriteBatch.");
        }

        auto batch          = aru::base::adoptHandle(raw_batch);
        batch->pipeline     = *pipeline_result;
        batch->color_format = desc.color_format;

        const auto initial_capacity = std::clamp(desc.initial_sprite_capacity, 1u, max_sprite_count);
        batch->instance_buffers.reserve(desc.max_frames_in_flight);

        for (auto slot_index = uint32_t{0u}; slot_index < desc.max_frames_in_flight; ++slot_index) {
            auto slot_result = allocateInstanceSlot(device, initial_capacity);
            if (!slot_result) {
                batch->destroy(device);
                return std::unexpected(std::move(slot_result.error()));
            }
            batch->instance_buffers.push_back(*slot_result);
        }

        batch->sprites.reserve(initial_capacity);
        batch->gpu_instances.reserve(initial_capacity);
        return batch;
    }

    void SpriteBatch::begin(const Camera2D& camera) noexcept {
        active_camera   = camera;
        sprites.clear();
        last_sort_layer = 0.0f;
        last_draw_calls = 0u;
        in_frame        = true;
        needs_sort      = false;
    }

    void SpriteBatch::drawSprite(const SpriteDesc& sprite) {
        if (!in_frame) {
            return;
        }

        if (!sprites.empty() && sprite.sort_layer < last_sort_layer) {
            needs_sort = true;
        }
        else {
            last_sort_layer = sprite.sort_layer;
        }

        sprites.push_back(sprite);
    }

    void SpriteBatch::end() {
        if (needs_sort) {
            std::stable_sort(
                sprites.begin(),
                sprites.end(),
                [](const SpriteDesc& a, const SpriteDesc& b) noexcept {
                    return a.sort_layer < b.sort_layer;
                }
            );
            needs_sort = false;
        }
        in_frame = false;
    }

    aru::base::Result<uint32_t> SpriteBatch::flush(
        aru::graphics::Device&              device,
        const aru::graphics::CommandBuffer& cmd,
        uint32_t                            frame_slot,
        aru::graphics::Extent2D             target_extent
    ) {
        if (!pipeline.isValid() || !device.isPipelineAlive(pipeline)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "SpriteBatch pipeline is not valid.");
        }
        if (frame_slot >= instance_buffers.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "SpriteBatch frame_slot is out of range.");
        }

        if (sprites.empty() || target_extent.width == 0u || target_extent.height == 0u) {
            last_draw_calls = 0u;
            return 0u;
        }

        if (sprites.size() > static_cast<size_t>(max_sprite_count)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "SpriteBatch sprite count exceeds uint32 vertex limit.");
        }

        if (needs_sort) {
            std::stable_sort(
                sprites.begin(),
                sprites.end(),
                [](const SpriteDesc& a, const SpriteDesc& b) noexcept {
                    return a.sort_layer < b.sort_layer;
                }
            );
            needs_sort = false;
        }

        const auto count = static_cast<uint32_t>(sprites.size());
        auto&      slot  = instance_buffers[frame_slot];

        if (count > slot.capacity_sprites) {
            const auto doubled       = (slot.capacity_sprites <= max_sprite_count / 2u) ? (slot.capacity_sprites * 2u) : max_sprite_count;
            const auto next_capacity = std::max(doubled, count);

            auto grown_slot = allocateInstanceSlot(device, next_capacity);
            if (!grown_slot) {
                return std::unexpected(std::move(grown_slot.error()));
            }

            if (slot.buffer.isValid()) {
                static_cast<void>(device.destroyBuffer(slot.buffer));
            }
            slot = *grown_slot;
        }

        gpu_instances.resize(count);
        for (auto i = uint32_t{0u}; i < count; ++i) {
            const auto& sprite = sprites[i];
            gpu_instances[i]   = GpuSpriteInstance{
                .pos_and_size   = {sprite.position.x, sprite.position.y, sprite.size.x, sprite.size.y},
                .uv_rect        = {sprite.uv_min.x, sprite.uv_min.y, sprite.uv_max.x, sprite.uv_max.y},
                .color          = sprite.color,
                .origin_and_rot = {sprite.origin.x, sprite.origin.y, sprite.rotation_radians, 0.0f},
                .texture_index  = sprite.bindless_texture_index,
                .pad0           = 0u,
                .pad1           = 0u,
                .pad2           = 0u
            };
        }

        auto write_result = device.writeBuffer(
            slot.buffer,
            0u,
            std::as_bytes(std::span<const GpuSpriteInstance>{gpu_instances})
        );
        if (!write_result) {
            return std::unexpected(std::move(write_result.error()));
        }

        cmd.setViewport(aru::graphics::Viewport{
            .x         = 0.0f,
            .y         = 0.0f,
            .width     = static_cast<float>(target_extent.width),
            .height    = static_cast<float>(target_extent.height),
            .min_depth = 0.0f,
            .max_depth = 1.0f
        });
        cmd.setScissor(aru::graphics::Rect2D{
            .x      = 0,
            .y      = 0,
            .width  = target_extent.width,
            .height = target_extent.height
        });

        auto bind_result = cmd.bindGraphicsPipeline(pipeline);
        if (!bind_result) {
            return std::unexpected(std::move(bind_result.error()));
        }

        const auto vp = active_camera.viewProjectionMatrix();
        const auto pc = SpritePushConstants{
            .vp_col0           = vp[0],
            .vp_col1           = vp[1],
            .vp_col2           = vp[2],
            .vp_col3           = vp[3],
            .instances_address = slot.device_address,
            .instance_count    = count,
            .pad0              = 0u
        };

        auto push_result = cmd.pushConstants(
            pipeline,
            aru::graphics::ShaderStageFlag::Vertex,
            0u,
            std::as_bytes(std::span<const SpritePushConstants, 1>{&pc, 1u})
        );
        if (!push_result) {
            return std::unexpected(std::move(push_result.error()));
        }

        cmd.draw(count * 6u);
        last_draw_calls = 1u;
        return 1u;
    }

    aru::base::Result<void> SpriteBatch::reloadPipeline(
        aru::graphics::Device&                  device,
        std::span<const uint32_t>               shader_spirv_words,
        const aru::graphics::TimelineSemaphore& retire_timeline,
        uint64_t                                retire_value
    ) {
        if (shader_spirv_words.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch reload shader SPIR-V must not be empty.");
        }
        if (color_format == aru::graphics::Format::Unknown) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch color_format must not be Unknown.");
        }
        if (!retire_timeline.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch reload requires a valid retire_timeline.");
        }

        auto pipeline_result = createSpriteBatchPipeline(device, color_format, shader_spirv_words);
        if (!pipeline_result) {
            return std::unexpected(std::move(pipeline_result.error()));
        }
        const auto new_pipeline = *pipeline_result;

        if (pipeline.isValid()) {
            auto defer_result = device.deferDestroyPipeline(pipeline, retire_timeline, retire_value);
            if (!defer_result) {
                static_cast<void>(device.destroyPipeline(new_pipeline));
                return std::unexpected(std::move(defer_result.error()));
            }
        }

        pipeline = new_pipeline;
        return {};
    }

    uint32_t SpriteBatch::spriteCount() const noexcept {
        return static_cast<uint32_t>(sprites.size());
    }

    uint32_t SpriteBatch::lastDrawCallCount() const noexcept {
        return last_draw_calls;
    }

    void SpriteBatch::destroy(aru::graphics::Device& device) noexcept {
        for (auto& slot : instance_buffers) {
            if (slot.buffer.isValid()) {
                static_cast<void>(device.destroyBuffer(slot.buffer));
            }
        }
        instance_buffers.clear();

        if (pipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(pipeline));
            pipeline = {};
        }

        sprites.clear();
        gpu_instances.clear();
        last_sort_layer = 0.0f;
        last_draw_calls = 0u;
        in_frame        = false;
        needs_sort      = false;
    }
}
