module;
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <vector>

export module aru.core:graphics.Device;

import :base.Types;
import :base.Handle;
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
import :graphics.Query;
import :graphics.Command;
import :graphics.Queue;

namespace aru::graphics {
    struct DeviceInternal;
}

export namespace aru::graphics {
    struct DeviceDesc {
        uint32_t adapter_index{0u};
        bool     enable_api_14_if_supported{true};
        bool     request_dedicated_transfer_queue{true};
        bool     request_dedicated_compute_queue{true};
    };

    class Instance;

    class Device {
        uint32_t                                             device_id{0u};
        void*                                                native_state{};
        Instance*                                            owner_instance{};
        AdapterInfo                                          adapter_info{};
        ApiVersion                                           active_api_version{};
        aru::base::Flags<FeatureFlag>                        enabled_features{};
        std::vector<QueueHandle>                             queues{};
        uint32_t                                             graphics_queue_index{aru::base::invalid_index};
        uint32_t                                             present_queue_index{aru::base::invalid_index};
        uint32_t                                             compute_queue_index{aru::base::invalid_index};
        uint32_t                                             transfer_queue_index{aru::base::invalid_index};
        uint32_t                                             next_swapchain_id{1u};
        uint32_t                                             next_command_pool_id{1u};
        uint32_t                                             next_semaphore_id{1u};
        std::vector<BinarySemaphore*>                        binary_semaphores{};
        std::vector<TimelineSemaphore*>                      timeline_semaphores{};
        std::vector<Swapchain*>                              swapchains{};
        std::vector<CommandPool*>                            command_pools{};
        aru::base::ResourcePool<BufferRecord, BufferTag>     buffer_pool{};
        std::vector<PendingBufferDestroy>                    deferred_buffer_destructions{};
        aru::base::ResourcePool<ImageRecord, ImageTag>       image_pool{};
        std::vector<PendingImageDestroy>                     deferred_image_destructions{};
        aru::base::ResourcePool<SamplerRecord, SamplerTag>   sampler_pool{};
        std::vector<uint32_t>                                free_bindless_slots{};
        std::vector<bool>                                    active_bindless_slots{};
        aru::base::ResourcePool<ShaderRecord, ShaderTag>     shader_pool{};
        aru::base::ResourcePool<PipelineRecord, PipelineTag> pipeline_pool{};
        std::vector<PendingPipelineDestroy>                  deferred_pipeline_destructions{};
        aru::base::ResourcePool<QueryPoolRecord, QueryPoolTag> query_pool_storage{};

        Device(uint32_t id_value, void* state, Instance* instance_ptr, AdapterInfo info_value, ApiVersion api_version, aru::base::Flags<FeatureFlag> features) noexcept;
        void teardownResources() noexcept;

        [[nodiscard]] static QueueHandle createQueue(void* raw_handle, void* device_state, uint32_t queue_family_index, uint32_t index_in_family, aru::base::Flags<QueueFlag> flags_value);

        friend struct DeviceInternal;
        friend class CommandBuffer;
        friend class Instance;

        public:
        ~Device() noexcept;

        Device(const Device&)            = delete("Pinned engine object; manage via Handle<T>");
        Device& operator=(const Device&) = delete("Pinned engine object; manage via Handle<T>");

        Device(Device&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        Device& operator=(Device&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] uint32_t                                             id() const noexcept;
        [[nodiscard]] const AdapterInfo&                                   adapterInfo() const noexcept;
        [[nodiscard]] ApiVersion                                           activeApiVersion() const noexcept;
        [[nodiscard]] aru::base::Flags<FeatureFlag>                        enabledFeatures() const noexcept;
        [[nodiscard]] aru::base::Result<std::reference_wrapper<Queue>>     graphicsQueue() const;
        [[nodiscard]] aru::base::Result<std::reference_wrapper<Queue>>     presentQueue() const;
        [[nodiscard]] aru::base::Result<std::reference_wrapper<Queue>>     computeQueue() const;
        [[nodiscard]] aru::base::Result<std::reference_wrapper<Queue>>     transferQueue() const;
        [[nodiscard]] aru::base::Result<SwapchainHandle>                   createSwapchain(const Surface& surface, const SwapchainDesc& desc = {});
        [[nodiscard]] aru::base::Result<CommandPoolHandle>                 createCommandPool(const CommandPoolDesc& desc = {});
        [[nodiscard]] aru::base::Result<BinarySemaphoreHandle>             createBinarySemaphore();
        [[nodiscard]] aru::base::Result<TimelineSemaphoreHandle>           createTimelineSemaphore(uint64_t initial_value = 0u);
        [[nodiscard]] aru::base::Result<BufferHandle>                      createBuffer(const BufferDesc& desc);
        [[nodiscard]] bool                                                 isBufferAlive(BufferHandle buffer) const noexcept;
        [[nodiscard]] aru::base::Result<BufferInfo>                        bufferInfo(BufferHandle buffer) const;
        [[nodiscard]] aru::base::Result<void>                              writeBuffer(BufferHandle buffer, uint64_t offset, std::span<const std::byte> data) const;
        [[nodiscard]] aru::base::Result<void>                              readBuffer(BufferHandle buffer, uint64_t offset, std::span<std::byte> out_data) const;
        [[nodiscard]] bool                                                 destroyBuffer(BufferHandle buffer) noexcept;
        [[nodiscard]] aru::base::Result<void>                              deferDestroyBuffer(BufferHandle buffer, const TimelineSemaphore& timeline, uint64_t retire_value);
        size_t                                                             collectDeferredDestructions() noexcept;
        [[nodiscard]] aru::base::Result<void>                              uploadBufferData(BufferHandle dst_buffer, uint64_t dst_offset, std::span<const std::byte> data) const;
        [[nodiscard]] aru::base::Result<ImageHandle>                       createImage(const ImageDesc& desc);
        [[nodiscard]] bool                                                 isImageAlive(ImageHandle image) const noexcept;
        [[nodiscard]] aru::base::Result<ImageInfo>                         imageInfo(ImageHandle image) const;
        [[nodiscard]] bool                                                 destroyImage(ImageHandle image) noexcept;
        [[nodiscard]] aru::base::Result<void>                              deferDestroyImage(ImageHandle image, const TimelineSemaphore& timeline, uint64_t retire_value);
        [[nodiscard]] aru::base::Result<void>                              uploadImageData(ImageHandle dst_image, std::span<const std::byte> pixel_data, ImageLayout final_layout = ImageLayout::ShaderReadOnly) const;
        [[nodiscard]] size_t                                               imageCount() const noexcept;
        [[nodiscard]] aru::base::Result<SamplerHandle>                     createSampler(const SamplerDesc& desc = {});
        [[nodiscard]] bool                                                 isSamplerAlive(SamplerHandle sampler) const noexcept;
        [[nodiscard]] bool                                                 destroySampler(SamplerHandle sampler) noexcept;
        [[nodiscard]] size_t                                               samplerCount() const noexcept;
        [[nodiscard]] aru::base::Result<uint32_t>                          registerBindlessTexture(ImageHandle image, SamplerHandle sampler);
        [[nodiscard]] bool                                                 unregisterBindlessTexture(uint32_t bindless_index) noexcept;
        [[nodiscard]] size_t                                               bindlessTextureCount() const noexcept;
        [[nodiscard]] aru::base::Result<ShaderHandle>                      createShader(const ShaderDesc& desc);
        [[nodiscard]] bool                                                 isShaderAlive(ShaderHandle shader) const noexcept;
        [[nodiscard]] bool                                                 destroyShader(ShaderHandle shader) noexcept;
        [[nodiscard]] aru::base::Result<PipelineHandle>                    createGraphicsPipeline(const GraphicsPipelineDesc& desc);
        [[nodiscard]] bool                                                 isPipelineAlive(PipelineHandle pipeline) const noexcept;
        [[nodiscard]] bool                                                 destroyPipeline(PipelineHandle pipeline) noexcept;
        [[nodiscard]] aru::base::Result<void>                              deferDestroyPipeline(PipelineHandle pipeline, const TimelineSemaphore& timeline, uint64_t retire_value);
        [[nodiscard]] bool                                                 hasPipelineCache() const noexcept;
        [[nodiscard]] aru::base::Result<void>                              loadPipelineCacheData(std::span<const std::byte> initial_data);
        [[nodiscard]] aru::base::Result<std::vector<std::byte>>            savePipelineCacheData() const;
        [[nodiscard]] aru::base::Result<void>                              loadPipelineCacheFile(std::string_view file_path);
        [[nodiscard]] aru::base::Result<void>                              savePipelineCacheFile(std::string_view file_path) const;
        [[nodiscard]] bool                                                 isTimestampQuerySupported() const noexcept;
        [[nodiscard]] float                                                timestampPeriodNs() const noexcept;
        [[nodiscard]] aru::base::Result<QueryPoolHandle>                   createTimestampQueryPool(const TimestampQueryPoolDesc& desc = {});
        [[nodiscard]] bool                                                 isQueryPoolAlive(QueryPoolHandle pool) const noexcept;
        [[nodiscard]] aru::base::Result<TimestampQueryPoolInfo>            queryPoolInfo(QueryPoolHandle pool) const;
        [[nodiscard]] aru::base::Result<bool>                              readTimestampQueryResults(QueryPoolHandle pool, uint32_t first_query, std::span<uint64_t> out_timestamps, bool wait = false) const;
        [[nodiscard]] bool                                                 destroyQueryPool(QueryPoolHandle pool) noexcept;
        [[nodiscard]] size_t                                               queryPoolCount() const noexcept;
        [[nodiscard]] size_t                                               swapchainCount() const noexcept;
        [[nodiscard]] size_t                                               commandPoolCount() const noexcept;
        [[nodiscard]] size_t                                               bufferCount() const noexcept;
        [[nodiscard]] size_t                                               shaderCount() const noexcept;
        [[nodiscard]] size_t                                               pipelineCount() const noexcept;
        [[nodiscard]] size_t                                               pendingDestructionCount() const noexcept;
        [[nodiscard]] MemoryStats                                          memoryStats() const noexcept;
        [[nodiscard]] aru::base::Result<void>                              waitIdle() const;
    };

    using DeviceHandle = aru::base::Handle<Device>;
}

namespace aru::graphics {
    struct DeviceInternal {
        static void detachSwapchain(Device& device, Swapchain* swapchain) noexcept;
        static void detachCommandPool(Device& device, CommandPool* pool) noexcept;
        static void detachBinarySemaphore(Device& device, BinarySemaphore* semaphore) noexcept;
        static void detachTimelineSemaphore(Device& device, TimelineSemaphore* semaphore) noexcept;
    };
}
