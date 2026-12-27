module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

export module aru.core:graphics.Device;

import :base.Types;
import :base.Owner;
import :base.Error;
import :base.Flags;
import :base.Pool;
import :graphics.Types;
import :graphics.Surface;
import :graphics.Adapter;
import :graphics.Sync;
import :graphics.Swapchain;
import :graphics.Buffer;
import :graphics.Image;
import :graphics.Shader;
import :graphics.Pipeline;
import :graphics.Command;
import :graphics.Queue;

namespace aru::graphics {
    struct DeviceInternal;
}

export namespace aru::graphics {
    struct DeviceDesc {
        uint32_t adapterIndex{0u};
        bool     enableApi14IfSupported{true};
        bool     requestDedicatedTransferQueue{true};
        bool     requestDedicatedComputeQueue{true};
    };

    namespace handle {
        class Device;
        class Instance;
    }

    class Instance;

    class Device {
        uint32_t                      id{0u};
        void*                         nativeState{};
        AdapterInfo                   adapterInfo{};
        ApiVersion                    activeApiVersion{};
        aru::base::Flags<FeatureFlag> enabledFeatures{};
        std::vector<QueueOwner>             queues{};
        uint32_t                            graphicsQueueIndex{aru::base::invalidIndex};
        uint32_t                            presentQueueIndex{aru::base::invalidIndex};
        uint32_t                            computeQueueIndex{aru::base::invalidIndex};
        uint32_t                            transferQueueIndex{aru::base::invalidIndex};
        uint32_t                            nextSwapchainId{1u};
        uint32_t                            nextCommandPoolId{1u};
        uint32_t                            nextSemaphoreId{1u};
        std::vector<BinarySemaphoreOwner>   binarySemaphores{};
        std::vector<TimelineSemaphoreOwner> timelineSemaphores{};
        std::vector<SwapchainOwner>                  swapchains{};
        std::vector<CommandPoolOwner>                commandPools{};
        aru::base::ResourcePool<BufferRecord, BufferTag>     bufferPool{};
        std::vector<PendingBufferDestroy>                    deferredBufferDestructions{};
        aru::base::ResourcePool<ImageRecord, ImageTag>       imagePool{};
        std::vector<PendingImageDestroy>                     deferredImageDestructions{};
        aru::base::ResourcePool<SamplerRecord, SamplerTag>   samplerPool{};
        std::vector<uint32_t>                                freeBindlessSlots{};
        std::vector<bool>                                    activeBindlessSlots{};
        aru::base::ResourcePool<ShaderRecord, ShaderTag>     shaderPool{};
        aru::base::ResourcePool<PipelineRecord, PipelineTag> pipelinePool{};
        std::vector<PendingPipelineDestroy>                  deferredPipelineDestructions{};

        Device(uint32_t deviceId, void* state, AdapterInfo info, ApiVersion apiVersion, aru::base::Flags<FeatureFlag> features) noexcept;

        [[nodiscard]] static QueueOwner createQueue(void* rawHandle, void* deviceState, uint32_t queueFamilyIndex, uint32_t indexInFamily, aru::base::Flags<QueueFlag> queueFlags);

        friend struct DeviceInternal;
        friend class handle::Device;
        friend class handle::CommandBuffer;
        friend class handle::Instance;
        friend class Instance;

        public:
        ~Device() noexcept;

        Device(const Device&)            = delete;
        Device& operator=(const Device&) = delete;

        Device(Device&&) noexcept            = delete;
        Device& operator=(Device&&) noexcept = delete;
    };

    using DeviceOwner = aru::base::Owner<Device>;

    namespace handle {
        class Device {
            aru::graphics::Device& baseDevice;

            public:
            explicit Device(aru::graphics::Device& target) noexcept;

            Device(const Device&) noexcept = default;
            Device(Device&&) noexcept      = default;

            [[nodiscard]] uint32_t                        id() const noexcept;
            [[nodiscard]] const AdapterInfo&              adapterInfo() const noexcept;
            [[nodiscard]] ApiVersion                      activeApiVersion() const noexcept;
            [[nodiscard]] aru::base::Flags<FeatureFlag>   enabledFeatures() const noexcept;
            [[nodiscard]] aru::base::Result<Queue>             graphicsQueue() const;
            [[nodiscard]] aru::base::Result<Queue>             presentQueue() const;
            [[nodiscard]] aru::base::Result<Queue>             computeQueue() const;
            [[nodiscard]] aru::base::Result<Queue>             transferQueue() const;
            [[nodiscard]] aru::base::Result<Swapchain>         createSwapchain(const handle::Surface& surface, const SwapchainDesc& desc = {});
            [[nodiscard]] bool                                 destroySwapchain(uint32_t swapchainId) noexcept;
            [[nodiscard]] aru::base::Result<CommandPool>       createCommandPool(const CommandPoolDesc& desc = {});
            [[nodiscard]] bool                                 destroyCommandPool(uint32_t poolId) noexcept;
            [[nodiscard]] aru::base::Result<BinarySemaphore>   createBinarySemaphore();
            [[nodiscard]] bool                                 destroyBinarySemaphore(uint32_t semaphoreId) noexcept;
            [[nodiscard]] aru::base::Result<TimelineSemaphore> createTimelineSemaphore(uint64_t initialValue = 0u);
            [[nodiscard]] bool                                 destroyTimelineSemaphore(uint32_t semaphoreId) noexcept;
            [[nodiscard]] aru::base::Result<BufferHandle>      createBuffer(const BufferDesc& desc);
            [[nodiscard]] bool                                 isBufferAlive(BufferHandle buffer) const noexcept;
            [[nodiscard]] aru::base::Result<BufferInfo>        bufferInfo(BufferHandle buffer) const;
            [[nodiscard]] aru::base::Result<void>              writeBuffer(BufferHandle buffer, uint64_t offset, std::span<const std::byte> data) const;
            [[nodiscard]] aru::base::Result<void>              readBuffer(BufferHandle buffer, uint64_t offset, std::span<std::byte> outData) const;
            [[nodiscard]] bool                                 destroyBuffer(BufferHandle buffer) noexcept;
            [[nodiscard]] aru::base::Result<void>              deferDestroyBuffer(BufferHandle buffer, const handle::TimelineSemaphore& timeline, uint64_t retireValue);
            size_t                                             collectDeferredDestructions() noexcept;
            [[nodiscard]] aru::base::Result<void>              uploadBufferData(BufferHandle dstBuffer, uint64_t dstOffset, std::span<const std::byte> data) const;
            [[nodiscard]] aru::base::Result<ImageHandle>       createImage(const ImageDesc& desc);
            [[nodiscard]] bool                                 isImageAlive(ImageHandle image) const noexcept;
            [[nodiscard]] aru::base::Result<ImageInfo>         imageInfo(ImageHandle image) const;
            [[nodiscard]] bool                                 destroyImage(ImageHandle image) noexcept;
            [[nodiscard]] aru::base::Result<void>              deferDestroyImage(ImageHandle image, const handle::TimelineSemaphore& timeline, uint64_t retireValue);
            [[nodiscard]] aru::base::Result<void>              uploadImageData(ImageHandle dstImage, std::span<const std::byte> pixelData, ImageLayout finalLayout = ImageLayout::ShaderReadOnly) const;
            [[nodiscard]] size_t                               imageCount() const noexcept;
            [[nodiscard]] aru::base::Result<SamplerHandle>     createSampler(const SamplerDesc& desc = {});
            [[nodiscard]] bool                                 isSamplerAlive(SamplerHandle sampler) const noexcept;
            [[nodiscard]] bool                                 destroySampler(SamplerHandle sampler) noexcept;
            [[nodiscard]] size_t                               samplerCount() const noexcept;
            [[nodiscard]] aru::base::Result<uint32_t>          registerBindlessTexture(ImageHandle image, SamplerHandle sampler);
            [[nodiscard]] bool                                 unregisterBindlessTexture(uint32_t bindlessIndex) noexcept;
            [[nodiscard]] size_t                               bindlessTextureCount() const noexcept;
            [[nodiscard]] aru::base::Result<ShaderHandle>      createShader(const ShaderDesc& desc);
            [[nodiscard]] bool                                 isShaderAlive(ShaderHandle shader) const noexcept;
            [[nodiscard]] bool                                 destroyShader(ShaderHandle shader) noexcept;
            [[nodiscard]] aru::base::Result<PipelineHandle>    createGraphicsPipeline(const GraphicsPipelineDesc& desc);
            [[nodiscard]] bool                                 isPipelineAlive(PipelineHandle pipeline) const noexcept;
            [[nodiscard]] bool                                 destroyPipeline(PipelineHandle pipeline) noexcept;
            [[nodiscard]] aru::base::Result<void>              deferDestroyPipeline(PipelineHandle pipeline, const handle::TimelineSemaphore& timeline, uint64_t retireValue);
            [[nodiscard]] size_t                               swapchainCount() const noexcept;
            [[nodiscard]] size_t                               commandPoolCount() const noexcept;
            [[nodiscard]] size_t                               bufferCount() const noexcept;
            [[nodiscard]] size_t                               shaderCount() const noexcept;
            [[nodiscard]] size_t                               pipelineCount() const noexcept;
            [[nodiscard]] size_t                               pendingDestructionCount() const noexcept;
            [[nodiscard]] MemoryStats                          memoryStats() const noexcept;
            [[nodiscard]] aru::base::Result<void>              waitIdle() const;
        };
    }
}
