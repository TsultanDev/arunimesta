module;
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

export module aru.renderer:render2d.SpriteBatch;

import aru.core;
import :render2d.Camera2D;

namespace aru::render2d {
    struct SpriteInstanceBufferSlot {
        aru::graphics::BufferHandle buffer{};
        uint64_t                    device_address{0u};
        uint32_t                    capacity_sprites{0u};
    };

    struct GpuSpriteInstance {
        aru::math::Vec4 pos_and_size{};
        aru::math::Vec4 uv_rect{};
        aru::math::Vec4 color{};
        aru::math::Vec4 origin_and_rot{};
        uint32_t        texture_index{0u};
        uint32_t        pad0{0u};
        uint32_t        pad1{0u};
        uint32_t        pad2{0u};
    };

    static_assert(sizeof(GpuSpriteInstance) == 80u);
    static_assert(std::is_trivially_copyable_v<GpuSpriteInstance>);
}

export namespace aru::render2d {
    struct SpriteDesc {
        aru::math::Vec2 position{0.0f, 0.0f};
        aru::math::Vec2 size{64.0f, 64.0f};
        aru::math::Vec2 origin{0.5f, 0.5f};
        float           rotation_radians{0.0f};
        aru::math::Vec2 uv_min{0.0f, 0.0f};
        aru::math::Vec2 uv_max{1.0f, 1.0f};
        aru::math::Vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
        uint32_t        bindless_texture_index{0u};
        float           sort_layer{0.0f};
    };

    struct SpriteBatchDesc {
        aru::graphics::Format     color_format{aru::graphics::Format::R8G8B8A8Unorm};
        std::span<const uint32_t> shader_spirv_words{};
        uint32_t                  max_frames_in_flight{2u};
        uint32_t                  initial_sprite_capacity{1024u};
    };

    class SpriteBatch;
    using SpriteBatchHandle = aru::base::Handle<SpriteBatch>;

    [[nodiscard]] aru::base::Result<SpriteBatchHandle> createSpriteBatch(aru::graphics::Device& device, const SpriteBatchDesc& desc);

    class SpriteBatch {
        aru::graphics::PipelineHandle         pipeline{};
        aru::graphics::Format                 color_format{aru::graphics::Format::Unknown};
        std::vector<SpriteInstanceBufferSlot> instance_buffers{};
        std::vector<SpriteDesc>               sprites{};
        std::vector<GpuSpriteInstance>        gpu_instances{};
        Camera2D                              active_camera{};
        float                                 last_sort_layer{0.0f};
        uint32_t                              last_draw_calls{0u};
        bool                                  in_frame{false};
        bool                                  needs_sort{false};

        SpriteBatch() noexcept = default;

        friend aru::base::Result<SpriteBatchHandle> createSpriteBatch(aru::graphics::Device& device, const SpriteBatchDesc& desc);

        public:
        ~SpriteBatch() noexcept;

        SpriteBatch(const SpriteBatch&)            = delete("Pinned engine object; manage via Handle<T>");
        SpriteBatch& operator=(const SpriteBatch&) = delete("Pinned engine object; manage via Handle<T>");

        SpriteBatch(SpriteBatch&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        SpriteBatch& operator=(SpriteBatch&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        void                                      begin(const Camera2D& camera) noexcept;
        void                                      drawSprite(const SpriteDesc& sprite);
        void                                      end();
        [[nodiscard]] aru::base::Result<uint32_t> flush(aru::graphics::Device& device, const aru::graphics::CommandBuffer& cmd, uint32_t frame_slot, aru::graphics::Extent2D target_extent);
        [[nodiscard]] aru::base::Result<void>     reloadPipeline(
            aru::graphics::Device&                  device,
            std::span<const uint32_t>               shader_spirv_words,
            const aru::graphics::TimelineSemaphore& retire_timeline,
            uint64_t                                retire_value
        );
        [[nodiscard]] uint32_t spriteCount() const noexcept;
        [[nodiscard]] uint32_t lastDrawCallCount() const noexcept;
        void                   destroy(aru::graphics::Device& device) noexcept;
    };

    static_assert(aru::base::PinnedObject<SpriteBatch>);
}
