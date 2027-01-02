module;
#include "vulkan_internal.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <string>
#include <utility>
#include <vector>

module aru.core;

import :base.Types;
import :base.Handle;
import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Surface;
import :graphics.Sync;
import :graphics.Swapchain;
import :graphics.Queue;
import :graphics.Device;

namespace aru::graphics {
    namespace {
        static_assert(detail::toVkFormat(static_cast<uint32_t>(Format::Unknown)) == VK_FORMAT_UNDEFINED);
        static_assert(detail::toVkFormat(static_cast<uint32_t>(Format::R8G8B8A8Unorm)) == VK_FORMAT_R8G8B8A8_UNORM);
        static_assert(detail::toVkFormat(static_cast<uint32_t>(Format::R8G8B8A8Srgb)) == VK_FORMAT_R8G8B8A8_SRGB);
        static_assert(detail::toVkFormat(static_cast<uint32_t>(Format::B8G8R8A8Unorm)) == VK_FORMAT_B8G8R8A8_UNORM);
        static_assert(detail::toVkFormat(static_cast<uint32_t>(Format::B8G8R8A8Srgb)) == VK_FORMAT_B8G8R8A8_SRGB);
        static_assert(detail::toVkFormat(static_cast<uint32_t>(Format::D32Sfloat)) == VK_FORMAT_D32_SFLOAT);
        static_assert(detail::toVkFormat(static_cast<uint32_t>(Format::D24UnormS8Uint)) == VK_FORMAT_D24_UNORM_S8_UINT);
        static_assert(detail::toVkFormat(static_cast<uint32_t>(Format::R16G16B16A16Sfloat)) == VK_FORMAT_R16G16B16A16_SFLOAT);

        static_assert(detail::toVkPresentMode(static_cast<uint32_t>(PresentMode::Immediate)) == VK_PRESENT_MODE_IMMEDIATE_KHR);
        static_assert(detail::toVkPresentMode(static_cast<uint32_t>(PresentMode::Mailbox)) == VK_PRESENT_MODE_MAILBOX_KHR);
        static_assert(detail::toVkPresentMode(static_cast<uint32_t>(PresentMode::Fifo)) == VK_PRESENT_MODE_FIFO_KHR);
        static_assert(detail::toVkPresentMode(static_cast<uint32_t>(PresentMode::FifoRelaxed)) == VK_PRESENT_MODE_FIFO_RELAXED_KHR);

        static_assert(detail::toVkImageUsageFlags(static_cast<uint32_t>(ImageUsageFlag::TransferSrc)) == VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
        static_assert(detail::toVkImageUsageFlags(static_cast<uint32_t>(ImageUsageFlag::TransferDst)) == VK_IMAGE_USAGE_TRANSFER_DST_BIT);
        static_assert(detail::toVkImageUsageFlags(static_cast<uint32_t>(ImageUsageFlag::Sampled)) == VK_IMAGE_USAGE_SAMPLED_BIT);
        static_assert(detail::toVkImageUsageFlags(static_cast<uint32_t>(ImageUsageFlag::Storage)) == VK_IMAGE_USAGE_STORAGE_BIT);
        static_assert(detail::toVkImageUsageFlags(static_cast<uint32_t>(ImageUsageFlag::ColorAttachment)) == VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
        static_assert(detail::toVkImageUsageFlags(static_cast<uint32_t>(ImageUsageFlag::DepthStencilAttachment)) == VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);

        [[nodiscard]] VkSurfaceFormatKHR chooseSurfaceFormat(const std::vector<VkSurfaceFormatKHR>& formats, Format preferred) noexcept {
            const auto preferred_vk = detail::toVkFormat(static_cast<uint32_t>(preferred));
            if (preferred_vk != VK_FORMAT_UNDEFINED) {
                for (const auto& candidate : formats) {
                    if (candidate.format == preferred_vk && candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                        return candidate;
                    }
                }
            }

            for (const auto& candidate : formats) {
                if (candidate.format == VK_FORMAT_B8G8R8A8_SRGB && candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                    return candidate;
                }
            }

            for (const auto& candidate : formats) {
                if (candidate.format == VK_FORMAT_R8G8B8A8_SRGB && candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                    return candidate;
                }
            }

            return formats.front();
        }

        [[nodiscard]] VkPresentModeKHR choosePresentMode(const std::vector<VkPresentModeKHR>& modes, PresentMode preferred) noexcept {
            const auto preferred_vk = detail::toVkPresentMode(static_cast<uint32_t>(preferred));
            for (const auto mode : modes) {
                if (mode == preferred_vk) {
                    return mode;
                }
            }
            return VK_PRESENT_MODE_FIFO_KHR;
        }

        [[nodiscard]] VkCompositeAlphaFlagBitsKHR chooseCompositeAlpha(VkCompositeAlphaFlagsKHR supported) noexcept {
            constexpr auto priority = std::array<VkCompositeAlphaFlagBitsKHR, 4>{
                VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
                VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
                VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
                VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
            };
            for (const auto flag : priority) {
                if ((supported & flag) != 0u) {
                    return flag;
                }
            }
            return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        }

        void destroySwapchainState(detail::DeviceNativeState* device_state, detail::SwapchainNativeState* swapchain_state) noexcept {
            if (swapchain_state == nullptr) {
                return;
            }
            if (device_state != nullptr && device_state->device != VK_NULL_HANDLE) {
                if (device_state->dispatch.destroyImageView != nullptr) {
                    for (auto view : swapchain_state->imageViews) {
                        if (view != VK_NULL_HANDLE) {
                            device_state->dispatch.destroyImageView(device_state->device, view, nullptr);
                        }
                    }
                }
                if (swapchain_state->swapchain != VK_NULL_HANDLE && device_state->dispatch.destroySwapchainKhr != nullptr) {
                    device_state->dispatch.destroySwapchainKhr(device_state->device, swapchain_state->swapchain, nullptr);
                }
            }
            swapchain_state->imageViews.clear();
            swapchain_state->images.clear();
            swapchain_state->swapchain = VK_NULL_HANDLE;
            delete swapchain_state;
        }
    }

    struct SwapchainInternal {
        struct BuiltSwapchain {
            detail::SwapchainNativeState*      state{};
            std::vector<BinarySemaphoreHandle> semaphores{};
            Extent2D                           extent{};
            Format                             format{Format::Unknown};
            PresentMode                        present_mode{PresentMode::Fifo};
            uint32_t                           image_count{0u};
        };

        template <typename CreateSemaphoreFn>
        [[nodiscard]] static aru::base::Result<BuiltSwapchain> buildSwapchain(
            detail::DeviceNativeState* device_state,
            VkSurfaceKHR               vk_surface,
            uint32_t                   graphics_family_index,
            uint32_t                   present_family_index,
            const SwapchainDesc&       desc,
            VkSwapchainKHR             old_swapchain,
            bool&                      old_swapchain_retired,
            CreateSemaphoreFn&&        create_semaphore
        ) {
            old_swapchain_retired = false;

            if (desc.desired_extent.width == 0u || desc.desired_extent.height == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain desired extent must be non-zero");
            }

            if (device_state == nullptr || device_state->device == VK_NULL_HANDLE || device_state->physicalDevice == VK_NULL_HANDLE) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device native state is not initialized");
            }
            if (device_state->ownerInstanceState == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device owner instance state is null");
            }
            if (vk_surface == VK_NULL_HANDLE) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Surface handle is null");
            }

            const auto& instance_dispatch = device_state->ownerInstanceState->dispatch;
            const auto& device_dispatch   = device_state->dispatch;
            if (instance_dispatch.getPhysicalDeviceSurfaceCapabilitiesKhr == nullptr || instance_dispatch.getPhysicalDeviceSurfaceFormatsKhr == nullptr || instance_dispatch.getPhysicalDeviceSurfacePresentModesKhr == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Instance dispatch table is missing surface query functions");
            }
            if (device_dispatch.createSwapchainKhr == nullptr || device_dispatch.destroySwapchainKhr == nullptr || device_dispatch.getSwapchainImagesKhr == nullptr || device_dispatch.createImageView == nullptr || device_dispatch.destroyImageView == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device dispatch table is missing swapchain/imageView functions");
            }

            auto capabilities = VkSurfaceCapabilitiesKHR{};
            auto result       = instance_dispatch.getPhysicalDeviceSurfaceCapabilitiesKhr(device_state->physicalDevice, vk_surface, &capabilities);
            if (result != VK_SUCCESS) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkGetPhysicalDeviceSurfaceCapabilitiesKHR failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }

            if (capabilities.currentExtent.width == 0u || capabilities.currentExtent.height == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Surface current extent is zero");
            }

            auto format_count = uint32_t{0u};
            result            = instance_dispatch.getPhysicalDeviceSurfaceFormatsKhr(device_state->physicalDevice, vk_surface, &format_count, nullptr);
            if (result != VK_SUCCESS || format_count == 0u) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkGetPhysicalDeviceSurfaceFormatsKHR (count) failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }

            auto surface_formats = std::vector<VkSurfaceFormatKHR>(format_count);
            result               = instance_dispatch.getPhysicalDeviceSurfaceFormatsKhr(device_state->physicalDevice, vk_surface, &format_count, surface_formats.data());
            if (result != VK_SUCCESS || format_count == 0u) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkGetPhysicalDeviceSurfaceFormatsKHR failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }
            surface_formats.resize(format_count);

            auto present_mode_count = uint32_t{0u};
            result                  = instance_dispatch.getPhysicalDeviceSurfacePresentModesKhr(device_state->physicalDevice, vk_surface, &present_mode_count, nullptr);
            if (result != VK_SUCCESS || present_mode_count == 0u) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkGetPhysicalDeviceSurfacePresentModesKHR (count) failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }

            auto present_modes = std::vector<VkPresentModeKHR>(present_mode_count);
            result             = instance_dispatch.getPhysicalDeviceSurfacePresentModesKhr(device_state->physicalDevice, vk_surface, &present_mode_count, present_modes.data());
            if (result != VK_SUCCESS || present_mode_count == 0u) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkGetPhysicalDeviceSurfacePresentModesKHR failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }
            present_modes.resize(present_mode_count);

            const auto vk_usage = detail::toVkImageUsageFlags(desc.image_usage.bits());
            if (vk_usage == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain image_usage must not be empty");
            }
            if ((vk_usage & capabilities.supportedUsageFlags) != vk_usage) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Requested swapchain image_usage flags are not supported by this surface");
            }

            auto chosen_extent = VkExtent2D{};
            if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
                chosen_extent = capabilities.currentExtent;
            }
            else {
                chosen_extent.width  = std::clamp(desc.desired_extent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
                chosen_extent.height = std::clamp(desc.desired_extent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
            }
            if (chosen_extent.width == 0u || chosen_extent.height == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Resolved swapchain extent is zero");
            }

            auto min_image_count = std::max(desc.preferred_image_count, capabilities.minImageCount);
            if (capabilities.maxImageCount > 0u && min_image_count > capabilities.maxImageCount) {
                min_image_count = capabilities.maxImageCount;
            }

            const auto chosen_format       = chooseSurfaceFormat(surface_formats, desc.preferred_format);
            const auto chosen_present_mode = choosePresentMode(present_modes, desc.preferred_present_mode);
            const auto composite_alpha     = chooseCompositeAlpha(capabilities.supportedCompositeAlpha);

            const auto family_indices = std::array<uint32_t, 2>{graphics_family_index, present_family_index};

            auto create_info             = VkSwapchainCreateInfoKHR{};
            create_info.sType            = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
            create_info.surface          = vk_surface;
            create_info.minImageCount    = min_image_count;
            create_info.imageFormat      = chosen_format.format;
            create_info.imageColorSpace  = chosen_format.colorSpace;
            create_info.imageExtent      = chosen_extent;
            create_info.imageArrayLayers = 1u;
            create_info.imageUsage       = vk_usage;
            create_info.preTransform     = capabilities.currentTransform;
            create_info.compositeAlpha   = composite_alpha;
            create_info.presentMode      = chosen_present_mode;
            create_info.clipped          = desc.clipped ? VK_TRUE : VK_FALSE;
            create_info.oldSwapchain     = old_swapchain;

            if (graphics_family_index != present_family_index) {
                create_info.imageSharingMode      = VK_SHARING_MODE_CONCURRENT;
                create_info.queueFamilyIndexCount = static_cast<uint32_t>(family_indices.size());
                create_info.pQueueFamilyIndices   = family_indices.data();
            }
            else {
                create_info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
            }

            auto vk_swapchain = VkSwapchainKHR{VK_NULL_HANDLE};
            result            = device_dispatch.createSwapchainKhr(device_state->device, &create_info, nullptr, &vk_swapchain);
            if (result != VK_SUCCESS || vk_swapchain == VK_NULL_HANDLE) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkCreateSwapchainKHR failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }

            // Once vkCreateSwapchainKHR succeeds with a non-null old_swapchain, Vulkan marks old_swapchain retired.
            old_swapchain_retired = (old_swapchain != VK_NULL_HANDLE);

            auto* new_state        = new detail::SwapchainNativeState{};
            new_state->swapchain   = vk_swapchain;
            new_state->surface     = vk_surface;
            new_state->format      = chosen_format.format;
            new_state->colorSpace  = chosen_format.colorSpace;
            new_state->presentMode = chosen_present_mode;
            new_state->extent      = chosen_extent;

            auto image_count = uint32_t{0u};
            result           = device_dispatch.getSwapchainImagesKhr(device_state->device, vk_swapchain, &image_count, nullptr);
            if (result != VK_SUCCESS || image_count == 0u) {
                destroySwapchainState(device_state, new_state);
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkGetSwapchainImagesKHR (count) failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }

            new_state->images.resize(image_count, VK_NULL_HANDLE);
            result = device_dispatch.getSwapchainImagesKhr(device_state->device, vk_swapchain, &image_count, new_state->images.data());
            if (result != VK_SUCCESS || image_count == 0u) {
                destroySwapchainState(device_state, new_state);
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkGetSwapchainImagesKHR failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }
            new_state->images.resize(image_count);

            new_state->imageViews.reserve(image_count);
            for (auto image : new_state->images) {
                auto view_info                            = VkImageViewCreateInfo{};
                view_info.sType                           = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
                view_info.image                           = image;
                view_info.viewType                        = VK_IMAGE_VIEW_TYPE_2D;
                view_info.format                          = chosen_format.format;
                view_info.components.r                    = VK_COMPONENT_SWIZZLE_IDENTITY;
                view_info.components.g                    = VK_COMPONENT_SWIZZLE_IDENTITY;
                view_info.components.b                    = VK_COMPONENT_SWIZZLE_IDENTITY;
                view_info.components.a                    = VK_COMPONENT_SWIZZLE_IDENTITY;
                view_info.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
                view_info.subresourceRange.baseMipLevel   = 0u;
                view_info.subresourceRange.levelCount     = 1u;
                view_info.subresourceRange.baseArrayLayer = 0u;
                view_info.subresourceRange.layerCount     = 1u;

                auto view = VkImageView{VK_NULL_HANDLE};
                result    = device_dispatch.createImageView(device_state->device, &view_info, nullptr, &view);
                if (result != VK_SUCCESS || view == VK_NULL_HANDLE) {
                    destroySwapchainState(device_state, new_state);
                    return aru::base::makeUnexpected(
                        aru::base::ErrorCode::GraphicsFailure,
                        std::string{"vkCreateImageView failed: "} + std::string{detail::vkResultName(result)},
                        static_cast<int64_t>(result)
                    );
                }
                new_state->imageViews.push_back(view);
            }

            auto new_semaphores = std::vector<BinarySemaphoreHandle>{};
            new_semaphores.reserve(image_count);
            for (auto i = uint32_t{0u}; i < image_count; ++i) {
                auto sem_result = create_semaphore(i + 1u);
                if (!sem_result.has_value()) {
                    while (!new_semaphores.empty()) {
                        new_semaphores.pop_back();
                    }
                    destroySwapchainState(device_state, new_state);
                    return std::unexpected(sem_result.error());
                }
                new_semaphores.push_back(std::move(sem_result.value()));
            }

            return BuiltSwapchain{
                .state        = new_state,
                .semaphores   = std::move(new_semaphores),
                .extent       = Extent2D{.width = chosen_extent.width, .height = chosen_extent.height},
                .format       = static_cast<Format>(detail::fromVkFormat(chosen_format.format)),
                .present_mode = static_cast<PresentMode>(detail::fromVkPresentMode(chosen_present_mode)),
                .image_count  = image_count
            };
        }
    };

    Swapchain::Swapchain(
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
    ) noexcept
        : swapchain_id{id_value},
          native_state{state},
          owner_device{owner},
          owner_device_state{device_state},
          graphics_family_index{gfx_family_index},
          present_family_index{prs_family_index},
          current_extent{extent_value},
          current_format{format_value},
          current_present_mode{present_mode_value},
          swapchain_image_count{image_count_value},
          present_semaphores{std::move(semaphores)} {}

    void Swapchain::teardownResources() noexcept {
        while (!present_semaphores.empty()) {
            present_semaphores.pop_back();
        }

        auto* device_state    = static_cast<detail::DeviceNativeState*>(owner_device_state);
        auto* swapchain_state = static_cast<detail::SwapchainNativeState*>(native_state);
        destroySwapchainState(device_state, swapchain_state);

        native_state          = nullptr;
        owner_device_state    = nullptr;
        swapchain_image_count = 0u;
    }

    Swapchain::~Swapchain() noexcept {
        teardownResources();
        if (owner_device != nullptr) {
            DeviceInternal::detachSwapchain(*owner_device, this);
            owner_device = nullptr;
        }
    }

    uint32_t Swapchain::id() const noexcept {
        return swapchain_id;
    }

    bool Swapchain::isValid() const noexcept {
        if (native_state == nullptr || owner_device_state == nullptr) {
            return false;
        }
        auto* state = static_cast<detail::SwapchainNativeState*>(native_state);
        return state->swapchain != VK_NULL_HANDLE;
    }

    Extent2D Swapchain::extent() const noexcept {
        return current_extent;
    }

    Format Swapchain::format() const noexcept {
        return current_format;
    }

    PresentMode Swapchain::presentMode() const noexcept {
        return current_present_mode;
    }

    uint32_t Swapchain::imageCount() const noexcept {
        return swapchain_image_count;
    }

    aru::base::Result<std::reference_wrapper<const BinarySemaphore>> Swapchain::renderFinishedSemaphore(uint32_t image_index) const {
        if (image_index >= present_semaphores.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Swapchain image index is out of range for renderFinishedSemaphore");
        }
        return std::cref(*present_semaphores[image_index]);
    }

    aru::base::Result<AcquiredImage> Swapchain::acquireNextImage(const BinarySemaphore& signal_semaphore, uint64_t timeout_nanoseconds) {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Swapchain is not valid");
        }
        if (!signal_semaphore.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Acquire signal semaphore is not valid");
        }
        if (signal_semaphore.owner_device_state != owner_device_state) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Acquire signal semaphore does not belong to the same device as the swapchain");
        }

        auto* device_state    = static_cast<detail::DeviceNativeState*>(owner_device_state);
        auto* swapchain_state = static_cast<detail::SwapchainNativeState*>(native_state);
        if (device_state->dispatch.acquireNextImageKhr == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkAcquireNextImageKHR is not resolved");
        }

        auto       image_index = uint32_t{aru::base::invalid_index};
        const auto result      = device_state->dispatch.acquireNextImageKhr(
            device_state->device,
            swapchain_state->swapchain,
            timeout_nanoseconds,
            detail::uint64ToHandle<VkSemaphore>(signal_semaphore.native_handle),
            VK_NULL_HANDLE,
            &image_index
        );

        if (result == VK_SUCCESS) {
            return AcquiredImage{.image_index = image_index, .status = SwapchainStatus::Ok};
        }
        if (result == VK_SUBOPTIMAL_KHR) {
            return AcquiredImage{.image_index = image_index, .status = SwapchainStatus::Suboptimal};
        }
        if (result == VK_ERROR_OUT_OF_DATE_KHR) {
            return AcquiredImage{.image_index = aru::base::invalid_index, .status = SwapchainStatus::OutOfDate};
        }

        return aru::base::makeUnexpected(
            aru::base::ErrorCode::GraphicsFailure,
            std::string{"vkAcquireNextImageKHR failed: "} + std::string{detail::vkResultName(result)},
            static_cast<int64_t>(result)
        );
    }

    aru::base::Result<void> Swapchain::recreate(const SwapchainDesc& desc) {
        if (desc.desired_extent.width == 0u || desc.desired_extent.height == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain recreate extent must be non-zero");
        }
        if (native_state == nullptr || owner_device_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Swapchain is not initialized");
        }

        auto* device_state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        auto* old_state    = static_cast<detail::SwapchainNativeState*>(native_state);
        if (device_state->device == VK_NULL_HANDLE || device_state->dispatch.deviceWaitIdle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const auto wait_result = device_state->dispatch.deviceWaitIdle(device_state->device);
        if (wait_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkDeviceWaitIdle before swapchain recreate failed: "} + std::string{detail::vkResultName(wait_result)},
                static_cast<int64_t>(wait_result)
            );
        }

        auto       old_swapchain_retired = bool{false};
        const auto make_semaphore        = [device_state](uint32_t semaphore_id) {
            return BinarySemaphore::create(semaphore_id, nullptr, static_cast<void*>(device_state));
        };
        auto built_result = SwapchainInternal::buildSwapchain(
            device_state,
            old_state->surface,
            graphics_family_index,
            present_family_index,
            desc,
            old_state->swapchain,
            old_swapchain_retired,
            make_semaphore
        );
        if (!built_result.has_value()) {
            if (old_swapchain_retired) {
                while (!present_semaphores.empty()) {
                    present_semaphores.pop_back();
                }
                const auto saved_surface = old_state->surface;
                destroySwapchainState(device_state, old_state);
                auto* empty_state     = new detail::SwapchainNativeState{};
                empty_state->surface  = saved_surface;
                native_state          = static_cast<void*>(empty_state);
                swapchain_image_count = 0u;
                current_extent        = Extent2D{};
            }
            return std::unexpected(built_result.error());
        }

        auto built = std::move(built_result.value());

        while (!present_semaphores.empty()) {
            present_semaphores.pop_back();
        }
        destroySwapchainState(device_state, old_state);

        native_state          = static_cast<void*>(built.state);
        present_semaphores    = std::move(built.semaphores);
        current_extent        = built.extent;
        current_format        = built.format;
        current_present_mode  = built.present_mode;
        swapchain_image_count = built.image_count;

        return {};
    }

    aru::base::Result<SwapchainHandle> Device::createSwapchain(const Surface& surface, const SwapchainDesc& desc) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }
        if (!surface.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Surface is not valid");
        }

        auto* device_state = static_cast<detail::DeviceNativeState*>(native_state);
        if (device_state->ownerInstanceState == nullptr || surface.owner_instance_state != static_cast<void*>(device_state->ownerInstanceState)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Surface does not belong to the same instance as this device");
        }
        if (graphics_queue_index == aru::base::invalid_index || graphics_queue_index >= queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device does not have a graphics queue");
        }
        if (present_queue_index == aru::base::invalid_index || present_queue_index >= queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device does not have a present queue");
        }

        const auto gfx_family_index = queues[graphics_queue_index]->familyIndex();
        const auto prs_family_index = queues[present_queue_index]->familyIndex();

        auto       old_swapchain_retired = bool{false};
        const auto make_semaphore        = [device_state](uint32_t semaphore_id) {
            return BinarySemaphore::create(semaphore_id, nullptr, static_cast<void*>(device_state));
        };
        auto built_result = SwapchainInternal::buildSwapchain(
            device_state,
            detail::uint64ToSurface(surface.native_handle),
            gfx_family_index,
            prs_family_index,
            desc,
            VK_NULL_HANDLE,
            old_swapchain_retired,
            make_semaphore
        );
        if (!built_result.has_value()) {
            return std::unexpected(built_result.error());
        }

        auto       built    = std::move(built_result.value());
        const auto id_value = next_swapchain_id;

        auto swapchain = aru::base::adoptHandle(new Swapchain(
            id_value,
            static_cast<void*>(built.state),
            this,
            native_state,
            gfx_family_index,
            prs_family_index,
            built.extent,
            built.format,
            built.present_mode,
            built.image_count,
            std::move(built.semaphores)
        ));

        ++next_swapchain_id;
        swapchains.push_back(swapchain.get());

        return swapchain;
    }

    size_t Device::swapchainCount() const noexcept {
        return swapchains.size();
    }
}
