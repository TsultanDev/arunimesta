module;
#include <cstddef>
#include <cstdint>
#include <vector>

export module aru.core:graphics.Device;

import :base.Types;
import :base.Owner;
import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Surface;
import :graphics.Adapter;
import :graphics.Sync;
import :graphics.Swapchain;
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
        std::vector<SwapchainOwner>         swapchains{};
        std::vector<CommandPoolOwner>       commandPools{};

        Device(uint32_t deviceId, void* state, AdapterInfo info, ApiVersion apiVersion, aru::base::Flags<FeatureFlag> features) noexcept;

        [[nodiscard]] static QueueOwner createQueue(void* rawHandle, void* deviceState, uint32_t queueFamilyIndex, uint32_t indexInFamily, aru::base::Flags<QueueFlag> queueFlags);

        friend struct DeviceInternal;
        friend class handle::Device;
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
            [[nodiscard]] size_t                               swapchainCount() const noexcept;
            [[nodiscard]] size_t                               commandPoolCount() const noexcept;
            [[nodiscard]] aru::base::Result<void>              waitIdle() const;
        };
    }
}
