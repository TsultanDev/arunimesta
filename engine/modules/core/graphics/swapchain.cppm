module;
#include <cstdint>
#include <vector>

export module aru.core:graphics.Swapchain;

import :base.Types;
import :base.Owner;
import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Surface;
import :graphics.Sync;

namespace aru::graphics {
    struct SwapchainInternal;
}

export namespace aru::graphics {
    struct SwapchainDesc {
        Extent2D                         desiredExtent{1280u, 720u};
        Format                           preferredFormat{Format::B8G8R8A8Srgb};
        PresentMode                      preferredPresentMode{PresentMode::Fifo};
        uint32_t                         preferredImageCount{3u};
        aru::base::Flags<ImageUsageFlag> imageUsage{ImageUsageFlag::ColorAttachment};
        bool                             clipped{true};
    };

    struct AcquiredImage {
        uint32_t        imageIndex{aru::base::invalidIndex};
        SwapchainStatus status{SwapchainStatus::Ok};
    };

    namespace handle {
        class Device;
        class Queue;
        class CommandBuffer;
        class Swapchain;
    }

    class Device;
    class Queue;
    class CommandBuffer;

    class Swapchain {
        uint32_t                          id{0u};
        void*                             nativeState{};
        void*                             ownerDeviceState{};
        uint32_t                          graphicsFamilyIndex{aru::base::invalidIndex};
        uint32_t                          presentFamilyIndex{aru::base::invalidIndex};
        Extent2D                          currentExtent{};
        Format                            currentFormat{Format::Unknown};
        PresentMode                       currentPresentMode{PresentMode::Fifo};
        uint32_t                          swapchainImageCount{0u};
        std::vector<BinarySemaphoreOwner> presentSemaphores{};

        Swapchain(
            uint32_t    swapchainId,
            void*       state,
            void*       deviceState,
            uint32_t    gfxFamilyIndex,
            uint32_t    prsFamilyIndex,
            Extent2D    extent,
            Format      format,
            PresentMode presentMode,
            uint32_t    imageCount,
            std::vector<BinarySemaphoreOwner> semaphores
        ) noexcept;

        friend struct SwapchainInternal;
        friend class handle::Device;
        friend class handle::Queue;
        friend class handle::CommandBuffer;
        friend class handle::Swapchain;
        friend class Device;
        friend class Queue;
        friend class CommandBuffer;

        public:
        ~Swapchain() noexcept;

        Swapchain(const Swapchain&)            = delete;
        Swapchain& operator=(const Swapchain&) = delete;

        Swapchain(Swapchain&&) noexcept            = delete;
        Swapchain& operator=(Swapchain&&) noexcept = delete;
    };

    using SwapchainOwner = aru::base::Owner<Swapchain>;

    namespace handle {
        class Swapchain {
            aru::graphics::Swapchain& baseSwapchain;

            friend struct aru::graphics::SwapchainInternal;
            friend class aru::graphics::Device;
            friend class aru::graphics::Queue;
            friend class aru::graphics::CommandBuffer;
            friend class Device;
            friend class Queue;
            friend class CommandBuffer;

            public:
            explicit Swapchain(aru::graphics::Swapchain& target) noexcept;

            Swapchain(const Swapchain&) noexcept = default;
            Swapchain(Swapchain&&) noexcept      = default;

            [[nodiscard]] uint32_t                           id() const noexcept;
            [[nodiscard]] bool                               isValid() const noexcept;
            [[nodiscard]] Extent2D                           extent() const noexcept;
            [[nodiscard]] Format                             format() const noexcept;
            [[nodiscard]] PresentMode                        presentMode() const noexcept;
            [[nodiscard]] uint32_t                           imageCount() const noexcept;
            [[nodiscard]] aru::base::Result<BinarySemaphore> renderFinishedSemaphore(uint32_t imageIndex) const;
            [[nodiscard]] aru::base::Result<AcquiredImage>   acquireNextImage(const handle::BinarySemaphore& signalSemaphore, uint64_t timeoutNanoseconds = infiniteTimeout);
            [[nodiscard]] aru::base::Result<void>            recreate(const SwapchainDesc& desc);
        };
    }
}
