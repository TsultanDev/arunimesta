module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

export module aru.core:graphics.Command;

import :base.Types;
import :base.Handle;
import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Swapchain;
import :graphics.Buffer;
import :graphics.Image;
import :graphics.Pipeline;
import :graphics.Query;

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
        uint32_t                          queue_family_index{aru::base::invalid_index};
        aru::base::Flags<CommandPoolFlag> flags{CommandPoolFlag::ResetCommandBuffer};
    };

    enum class CommandBufferUsageFlag : uint32_t {
        None          = 0x00000000,
        OneTimeSubmit = 0x00000001,
        FlagMax       = 0xFFFFFFFF
    };

    using CommandBufferUsageFlagBits = uint32_t;

    struct ColorAttachmentDesc {
        LoadOp     load_op{LoadOp::Clear};
        StoreOp    store_op{StoreOp::Store};
        ClearColor clear_color{0.0f, 0.0f, 0.0f, 1.0f};
    };

    struct DepthAttachmentDesc {
        LoadOp            load_op{LoadOp::Clear};
        StoreOp           store_op{StoreOp::DontCare};
        ClearDepthStencil clear_value{};
    };

    class Device;
    class Queue;
    class CommandPool;

    class CommandBuffer {
        void*        native_handle{};
        CommandPool* owner_pool{};
        void*        owner_device_state{};

        CommandBuffer(void* raw_handle, CommandPool* pool_ptr, void* device_state) noexcept;

        friend struct CommandInternal;
        friend class Device;
        friend class Queue;
        friend class CommandPool;

        public:
        ~CommandBuffer() noexcept;

        CommandBuffer(const CommandBuffer&)            = delete("Pinned engine object; manage via Handle<T>");
        CommandBuffer& operator=(const CommandBuffer&) = delete("Pinned engine object; manage via Handle<T>");

        CommandBuffer(CommandBuffer&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        CommandBuffer& operator=(CommandBuffer&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] bool                    isValid() const noexcept;
        [[nodiscard]] aru::base::Result<void> reset() const;
        [[nodiscard]] aru::base::Result<void> begin(aru::base::Flags<CommandBufferUsageFlag> usage = CommandBufferUsageFlag::OneTimeSubmit) const;
        [[nodiscard]] aru::base::Result<void> end() const;
        [[nodiscard]] aru::base::Result<void> transitionSwapchainImage(const Swapchain& swapchain, uint32_t image_index, ImageLayout old_layout, ImageLayout new_layout) const;
        [[nodiscard]] aru::base::Result<void> transitionImage(ImageHandle image, ImageLayout old_layout, ImageLayout new_layout) const;
        [[nodiscard]] aru::base::Result<void> copyBuffer(BufferHandle src_buffer, BufferHandle dst_buffer, const BufferCopyRegion& region) const;
        [[nodiscard]] aru::base::Result<void> bufferBarrier(BufferHandle buffer, aru::base::Flags<PipelineStageFlag> src_stage, aru::base::Flags<PipelineStageFlag> dst_stage) const;
        [[nodiscard]] aru::base::Result<void> beginSwapchainRendering(const Swapchain& swapchain, uint32_t image_index, const ColorAttachmentDesc& color_attachment) const;
        [[nodiscard]] aru::base::Result<void> beginSwapchainRendering(const Swapchain& swapchain, uint32_t image_index, const ColorAttachmentDesc& color_attachment, ImageHandle depth_target, const DepthAttachmentDesc& depth_attachment) const;
        [[nodiscard]] aru::base::Result<void> beginRendering(ImageHandle color_target, const ColorAttachmentDesc& color_attachment) const;
        [[nodiscard]] aru::base::Result<void> beginRendering(ImageHandle color_target, const ColorAttachmentDesc& color_attachment, ImageHandle depth_target, const DepthAttachmentDesc& depth_attachment) const;
        [[nodiscard]] aru::base::Result<void> beginDepthRendering(ImageHandle depth_target, const DepthAttachmentDesc& depth_attachment) const;
        void                                  endRendering() const noexcept;
        void                                  setViewport(const Viewport& viewport) const noexcept;
        void                                  setScissor(const Rect2D& scissor) const noexcept;
        [[nodiscard]] aru::base::Result<void> bindGraphicsPipeline(PipelineHandle pipeline) const;
        [[nodiscard]] aru::base::Result<void> pushConstants(PipelineHandle pipeline, aru::base::Flags<ShaderStageFlag> stages, uint32_t offset, std::span<const std::byte> data) const;
        [[nodiscard]] aru::base::Result<void> bindIndexBuffer(BufferHandle buffer, uint64_t offset = 0u, IndexType index_type = IndexType::Uint32) const;
        void                                  draw(uint32_t vertex_count, uint32_t instance_count = 1u, uint32_t first_vertex = 0u, uint32_t first_instance = 0u) const noexcept;
        void                                  drawIndexed(uint32_t index_count, uint32_t instance_count = 1u, uint32_t first_index = 0u, int32_t vertex_offset = 0, uint32_t first_instance = 0u) const noexcept;
        [[nodiscard]] aru::base::Result<void> resetQueryPool(QueryPoolHandle pool, uint32_t first_query, uint32_t query_count) const;
        [[nodiscard]] aru::base::Result<void> writeTimestamp(QueryPoolHandle pool, uint32_t query_index, PipelineStageFlag stage = PipelineStageFlag::BottomOfPipe) const;
    };

    using CommandBufferHandle = aru::base::Handle<CommandBuffer>;

    class CommandPool {
        uint32_t                    pool_id{0u};
        uint64_t                    native_handle{0u};
        Device*                     owner_device{};
        void*                       owner_device_state{};
        uint32_t                    queue_family_index{aru::base::invalid_index};
        std::vector<CommandBuffer*> command_buffers{};

        CommandPool(uint32_t id_value, uint64_t raw_handle, Device* owner, void* device_state, uint32_t family_index) noexcept;
        void teardownResources() noexcept;

        friend struct CommandInternal;
        friend class Device;
        friend class Queue;

        public:
        ~CommandPool() noexcept;

        CommandPool(const CommandPool&)            = delete("Pinned engine object; manage via Handle<T>");
        CommandPool& operator=(const CommandPool&) = delete("Pinned engine object; manage via Handle<T>");

        CommandPool(CommandPool&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        CommandPool& operator=(CommandPool&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] uint32_t                               id() const noexcept;
        [[nodiscard]] bool                                   isValid() const noexcept;
        [[nodiscard]] uint32_t                               queueFamilyIndex() const noexcept;
        [[nodiscard]] aru::base::Result<void>                reset() const;
        [[nodiscard]] aru::base::Result<CommandBufferHandle> allocateCommandBuffer();
        [[nodiscard]] size_t                                 commandBufferCount() const noexcept;
    };

    using CommandPoolHandle = aru::base::Handle<CommandPool>;
}

namespace aru::graphics {
    struct CommandInternal {
        static void detachCommandBuffer(CommandPool& pool, CommandBuffer* buffer) noexcept;
    };
}
