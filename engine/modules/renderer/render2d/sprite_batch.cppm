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
        uint64_t                    deviceAddress{0u};
        uint32_t                    capacitySprites{0u};
    };

    struct GpuSpriteInstance {
        aru::math::Vec4 posAndSize{};
        aru::math::Vec4 uvRect{};
        aru::math::Vec4 color{};
        aru::math::Vec4 originAndRot{};
        uint32_t        textureIndex{0u};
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
        float           rotationRadians{0.0f};
        aru::math::Vec2 uvMin{0.0f, 0.0f};
        aru::math::Vec2 uvMax{1.0f, 1.0f};
        aru::math::Vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
        uint32_t        bindlessTextureIndex{0u};
        float           sortLayer{0.0f};
    };

    struct SpriteBatchDesc {
        aru::graphics::Format     colorFormat{aru::graphics::Format::R8G8B8A8Unorm};
        std::span<const uint32_t> shaderSpirvWords{};
        uint32_t                  maxFramesInFlight{2u};
        uint32_t                  initialSpriteCapacity{1024u};
    };

    namespace handle {
        class SpriteBatch;
    }

    class SpriteBatch;
    using SpriteBatchOwner = aru::base::Owner<SpriteBatch>;

    [[nodiscard]] aru::base::Result<SpriteBatchOwner> createSpriteBatch(aru::graphics::handle::Device& device, const SpriteBatchDesc& desc);

    class SpriteBatch {
        aru::graphics::PipelineHandle         pipeline{};
        aru::graphics::Format                 colorFormat{aru::graphics::Format::Unknown};
        std::vector<SpriteInstanceBufferSlot> instanceBuffers{};
        std::vector<SpriteDesc>               sprites{};
        std::vector<GpuSpriteInstance>        gpuInstances{};
        Camera2D                              activeCamera{};
        float                                 lastSortLayer{0.0f};
        uint32_t                              lastDrawCalls{0u};
        bool                                  inFrame{false};
        bool                                  needsSort{false};

        SpriteBatch() noexcept = default;

        friend class handle::SpriteBatch;
        friend aru::base::Result<SpriteBatchOwner> createSpriteBatch(aru::graphics::handle::Device& device, const SpriteBatchDesc& desc);

        public:
        ~SpriteBatch() noexcept;

        SpriteBatch(const SpriteBatch&)            = delete;
        SpriteBatch& operator=(const SpriteBatch&) = delete;

        SpriteBatch(SpriteBatch&&) noexcept            = delete;
        SpriteBatch& operator=(SpriteBatch&&) noexcept = delete;
    };

    static_assert(aru::base::PinnedDataClass<SpriteBatch>);

    namespace handle {
        class SpriteBatch {
            aru::render2d::SpriteBatch& batch;

            public:
            explicit SpriteBatch(aru::render2d::SpriteBatch& target) noexcept;

            SpriteBatch(const SpriteBatch&) noexcept = default;
            SpriteBatch(SpriteBatch&&) noexcept      = default;

            void                                   begin(const Camera2D& camera) noexcept;
            void                                   drawSprite(const SpriteDesc& sprite);
            void                                   end();
            [[nodiscard]] aru::base::Result<uint32_t> flush(aru::graphics::handle::Device& device, const aru::graphics::handle::CommandBuffer& cmd, uint32_t frameSlot, aru::graphics::Extent2D targetExtent);
            [[nodiscard]] aru::base::Result<void>     reloadPipeline(
                aru::graphics::handle::Device&                  device,
                std::span<const uint32_t>                       shaderSpirvWords,
                const aru::graphics::handle::TimelineSemaphore& retireTimeline,
                uint64_t                                        retireValue
            );
            [[nodiscard]] uint32_t                 spriteCount() const noexcept;
            [[nodiscard]] uint32_t                 lastDrawCallCount() const noexcept;
            void                                   destroy(aru::graphics::handle::Device& device) noexcept;
        };
    }
}
