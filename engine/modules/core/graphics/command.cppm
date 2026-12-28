module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

export module aru.core:graphics.Command;

import :base.Types;
import :base.Owner;
import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Swapchain;
import :graphics.Buffer;
import :graphics.Image;
import :graphics.Pipeline;

namespace aru::graphics {
    struct CommandInternal;
}

export namespace aru::graphics {
    enum class CommandPoolFlag : uint32_t {
        None               = 0x00000000,
        Transient          = 0x00000001,
        ResetCommandBuffer = 0x00000002,
        FlagMax            = 0xFFFFFFFF
    };

    using CommandPoolFlagBits = uint32_t;

    struct CommandPoolDesc {
        uint32_t                          queueFamilyIndex{aru::base::invalidIndex};
        aru::base::Flags<CommandPoolFlag> flags{CommandPoolFlag::ResetCommandBuffer};
    };

    enum class CommandBufferUsageFlag : uint32_t {
        None          = 0x00000000,
        OneTimeSubmit = 0x00000001,
        FlagMax       = 0xFFFFFFFF
    };

    using CommandBufferUsageFlagBits = uint32_t;

    struct ColorAttachmentDesc {
        LoadOp     loadOp{LoadOp::Clear};
        StoreOp    storeOp{StoreOp::Store};
        ClearColor clearColor{0.0f, 0.0f, 0.0f, 1.0f};
    };

    struct DepthAttachmentDesc {
        LoadOp            loadOp{LoadOp::Clear};
        StoreOp           storeOp{StoreOp::DontCare};
        ClearDepthStencil clearValue{};
    };

    namespace handle {
        class Device;
        class Queue;
        class CommandBuffer;
        class CommandPool;
    }

    class Device;
    class Queue;
    class CommandPool;

    class CommandBuffer {
        void* nativeHandle{};
        void* ownerDeviceState{};

        CommandBuffer(void* rawHandle, void* deviceState) noexcept;

        friend struct CommandInternal;
        friend class handle::Device;
        friend class handle::Queue;
        friend class handle::CommandBuffer;
        friend class handle::CommandPool;
        friend class Device;
        friend class Queue;
        friend class CommandPool;

        public:
        ~CommandBuffer() noexcept;

        CommandBuffer(const CommandBuffer&)            = delete;
        CommandBuffer& operator=(const CommandBuffer&) = delete;

        CommandBuffer(CommandBuffer&&) noexcept            = delete;
        CommandBuffer& operator=(CommandBuffer&&) noexcept = delete;
    };

    using CommandBufferOwner = aru::base::Owner<CommandBuffer>;

    class CommandPool {
        uint32_t                        id{0u};
        uint64_t                        nativeHandle{0u};
        void*                           ownerDeviceState{};
        uint32_t                        queueFamilyIndex{aru::base::invalidIndex};
        std::vector<CommandBufferOwner> commandBuffers{};

        CommandPool(uint32_t poolId, uint64_t rawHandle, void* deviceState, uint32_t familyIndex) noexcept;

        friend struct CommandInternal;
        friend class handle::Device;
        friend class handle::Queue;
        friend class handle::CommandPool;
        friend class Device;
        friend class Queue;

        public:
        ~CommandPool() noexcept;

        CommandPool(const CommandPool&)            = delete;
        CommandPool& operator=(const CommandPool&) = delete;

        CommandPool(CommandPool&&) noexcept            = delete;
        CommandPool& operator=(CommandPool&&) noexcept = delete;
    };

    using CommandPoolOwner = aru::base::Owner<CommandPool>;

    namespace handle {
        class CommandBuffer {
            aru::graphics::CommandBuffer& baseBuffer;

            friend struct aru::graphics::CommandInternal;
            friend class aru::graphics::Device;
            friend class aru::graphics::Queue;
            friend class Device;
            friend class Queue;

            public:
            explicit CommandBuffer(aru::graphics::CommandBuffer& target) noexcept;

            CommandBuffer(const CommandBuffer&) noexcept = default;
            CommandBuffer(CommandBuffer&&) noexcept      = default;

            [[nodiscard]] bool                    isValid() const noexcept;
            [[nodiscard]] aru::base::Result<void> reset() const;
            [[nodiscard]] aru::base::Result<void> begin(aru::base::Flags<CommandBufferUsageFlag> usage = CommandBufferUsageFlag::OneTimeSubmit) const;
            [[nodiscard]] aru::base::Result<void> end() const;
            [[nodiscard]] aru::base::Result<void> transitionSwapchainImage(const handle::Swapchain& swapchain, uint32_t imageIndex, ImageLayout oldLayout, ImageLayout newLayout) const;
            [[nodiscard]] aru::base::Result<void> transitionImage(ImageHandle image, ImageLayout oldLayout, ImageLayout newLayout) const;
            [[nodiscard]] aru::base::Result<void> copyBuffer(BufferHandle srcBuffer, BufferHandle dstBuffer, const BufferCopyRegion& region) const;
            [[nodiscard]] aru::base::Result<void> bufferBarrier(BufferHandle buffer, aru::base::Flags<PipelineStageFlag> srcStage, aru::base::Flags<PipelineStageFlag> dstStage) const;
            [[nodiscard]] aru::base::Result<void> beginSwapchainRendering(const handle::Swapchain& swapchain, uint32_t imageIndex, const ColorAttachmentDesc& colorAttachment) const;
            [[nodiscard]] aru::base::Result<void> beginSwapchainRendering(const handle::Swapchain& swapchain, uint32_t imageIndex, const ColorAttachmentDesc& colorAttachment, ImageHandle depthTarget, const DepthAttachmentDesc& depthAttachment) const;
            [[nodiscard]] aru::base::Result<void> beginRendering(ImageHandle colorTarget, const ColorAttachmentDesc& colorAttachment) const;
            [[nodiscard]] aru::base::Result<void> beginRendering(ImageHandle colorTarget, const ColorAttachmentDesc& colorAttachment, ImageHandle depthTarget, const DepthAttachmentDesc& depthAttachment) const;
            void                                  endRendering() const noexcept;
            void                                  setViewport(const Viewport& viewport) const noexcept;
            void                                  setScissor(const Rect2D& scissor) const noexcept;
            [[nodiscard]] aru::base::Result<void> bindGraphicsPipeline(PipelineHandle pipeline) const;
            [[nodiscard]] aru::base::Result<void> pushConstants(PipelineHandle pipeline, aru::base::Flags<ShaderStageFlag> stages, uint32_t offset, std::span<const std::byte> data) const;
            [[nodiscard]] aru::base::Result<void> bindIndexBuffer(BufferHandle buffer, uint64_t offset = 0u, IndexType indexType = IndexType::Uint32) const;
            void                                  draw(uint32_t vertexCount, uint32_t instanceCount = 1u, uint32_t firstVertex = 0u, uint32_t firstInstance = 0u) const noexcept;
            void                                  drawIndexed(uint32_t indexCount, uint32_t instanceCount = 1u, uint32_t firstIndex = 0u, int32_t vertexOffset = 0, uint32_t firstInstance = 0u) const noexcept;
        };

        class CommandPool {
            aru::graphics::CommandPool& basePool;

            friend struct aru::graphics::CommandInternal;
            friend class aru::graphics::Device;
            friend class aru::graphics::Queue;
            friend class Device;
            friend class Queue;

            public:
            explicit CommandPool(aru::graphics::CommandPool& target) noexcept;

            CommandPool(const CommandPool&) noexcept = default;
            CommandPool(CommandPool&&) noexcept      = default;

            [[nodiscard]] uint32_t                         id() const noexcept;
            [[nodiscard]] bool                             isValid() const noexcept;
            [[nodiscard]] uint32_t                         queueFamilyIndex() const noexcept;
            [[nodiscard]] aru::base::Result<void>          reset() const;
            [[nodiscard]] aru::base::Result<CommandBuffer> allocateCommandBuffer();
            [[nodiscard]] size_t                           commandBufferCount() const noexcept;
        };
    }
}
