module;
#include <cstdint>
#include <functional>
#include <vector>

export module aru.core:graphics.Swapchain;

import :base.Types;
import :base.Handle;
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
        Extent2D                         desired_extent{1280u, 720u};
        Format                           preferred_format{Format::B8G8R8A8Srgb};
        PresentMode                      preferred_present_mode{PresentMode::Fifo};
        uint32_t                         preferred_image_count{3u};
        aru::base::Flags<ImageUsageFlag> image_usage{ImageUsageFlag::ColorAttachment};
        bool                             clipped{true};
    };

    struct AcquiredImage {
        uint32_t        image_index{aru::base::invalid_index};
        SwapchainStatus status{SwapchainStatus::Ok};
    };

    class Device;
    class Queue;
    class CommandBuffer;

    class Swapchain {
        uint32_t                           swapchain_id{0u};
        void*                              native_state{};
        Device*                            owner_device{};
        void*                              owner_device_state{};
        uint32_t                           graphics_family_index{aru::base::invalid_index};
        uint32_t                           present_family_index{aru::base::invalid_index};
        Extent2D                           current_extent{};
        Format                             current_format{Format::Unknown};
        PresentMode                        current_present_mode{PresentMode::Fifo};
        uint32_t                           swapchain_image_count{0u};
        std::vector<BinarySemaphoreHandle> present_semaphores{};

        Swapchain(
            uint32_t                           id_value,
            void*                              state,
            Device*                            owner,
            void*                              device_state,
            uint32_t                           gfx_family_index,
            uint32_t                           prs_family_index,
            Extent2D                           extent_value,
            Format                             format_value,
            PresentMode                        present_mode_value,
            uint32_t                           image_count_value,
            std::vector<BinarySemaphoreHandle> semaphores
        ) noexcept;
        void teardownResources() noexcept;

        friend struct SwapchainInternal;
        friend class Device;
        friend class Queue;
        friend class CommandBuffer;

        public:
        ~Swapchain() noexcept;

        Swapchain(const Swapchain&)            = delete("Pinned engine object; manage via Handle<T>");
        Swapchain& operator=(const Swapchain&) = delete("Pinned engine object; manage via Handle<T>");

        Swapchain(Swapchain&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        Swapchain& operator=(Swapchain&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] uint32_t                                                       id() const noexcept;
        [[nodiscard]] bool                                                           isValid() const noexcept;
        [[nodiscard]] Extent2D                                                       extent() const noexcept;
        [[nodiscard]] Format                                                         format() const noexcept;
        [[nodiscard]] PresentMode                                                    presentMode() const noexcept;
        [[nodiscard]] uint32_t                                                       imageCount() const noexcept;
        [[nodiscard]] aru::base::Result<std::reference_wrapper<const BinarySemaphore>> renderFinishedSemaphore(uint32_t image_index) const;
        [[nodiscard]] aru::base::Result<AcquiredImage>                               acquireNextImage(const BinarySemaphore& signal_semaphore, uint64_t timeout_nanoseconds = infinite_timeout);
        [[nodiscard]] aru::base::Result<void>                                        recreate(const SwapchainDesc& desc);
    };

    using SwapchainHandle = aru::base::Handle<Swapchain>;
}
