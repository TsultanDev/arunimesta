module;
#include "vulkan_internal.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <string>
#include <utility>
#include <vector>

module aru.core;

import :base.Types;
import :base.Owner;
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
            const VkFormat preferredVk = detail::toVkFormat(static_cast<uint32_t>(preferred));
            if (preferredVk != VK_FORMAT_UNDEFINED) {
                for (const VkSurfaceFormatKHR& candidate : formats) {
                    if (candidate.format == preferredVk && candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                        return candidate;
                    }
                }
            }

            for (const VkSurfaceFormatKHR& candidate : formats) {
                if (candidate.format == VK_FORMAT_B8G8R8A8_SRGB && candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                    return candidate;
                }
            }

            for (const VkSurfaceFormatKHR& candidate : formats) {
                if (candidate.format == VK_FORMAT_R8G8B8A8_SRGB && candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                    return candidate;
                }
            }

            return formats.front();
        }

        [[nodiscard]] VkPresentModeKHR choosePresentMode(const std::vector<VkPresentModeKHR>& modes, PresentMode preferred) noexcept {
            const VkPresentModeKHR preferredVk = detail::toVkPresentMode(static_cast<uint32_t>(preferred));
            for (const VkPresentModeKHR mode : modes) {
                if (mode == preferredVk) {
                    return mode;
                }
            }
            return VK_PRESENT_MODE_FIFO_KHR;
        }

        [[nodiscard]] VkCompositeAlphaFlagBitsKHR chooseCompositeAlpha(VkCompositeAlphaFlagsKHR supported) noexcept {
            constexpr std::array<VkCompositeAlphaFlagBitsKHR, 4> priority{
                VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
                VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
                VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
                VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
            };
            for (const VkCompositeAlphaFlagBitsKHR flag : priority) {
                if ((supported & flag) != 0u) {
                    return flag;
                }
            }
            return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        }

        void destroySwapchainState(detail::DeviceNativeState* deviceState, detail::SwapchainNativeState* swapchainState) noexcept {
            if (swapchainState == nullptr) {
                return;
            }
            if (deviceState != nullptr && deviceState->device != VK_NULL_HANDLE) {
                if (deviceState->dispatch.destroyImageView != nullptr) {
                    for (VkImageView view : swapchainState->imageViews) {
                        if (view != VK_NULL_HANDLE) {
                            deviceState->dispatch.destroyImageView(deviceState->device, view, nullptr);
                        }
                    }
                }
                if (swapchainState->swapchain != VK_NULL_HANDLE && deviceState->dispatch.destroySwapchainKhr != nullptr) {
                    deviceState->dispatch.destroySwapchainKhr(deviceState->device, swapchainState->swapchain, nullptr);
                }
            }
            swapchainState->imageViews.clear();
            swapchainState->images.clear();
            swapchainState->swapchain = VK_NULL_HANDLE;
            delete swapchainState;
        }
    }

    struct SwapchainInternal {
        struct BuiltSwapchain {
            detail::SwapchainNativeState*     state{};
            std::vector<BinarySemaphoreOwner> semaphores{};
            Extent2D                          extent{};
            Format                            format{Format::Unknown};
            PresentMode                       presentMode{PresentMode::Fifo};
            uint32_t                          imageCount{0u};
        };

        template <typename CreateSemaphoreFn>
        [[nodiscard]] static aru::base::Result<BuiltSwapchain> buildSwapchain(
            detail::DeviceNativeState* deviceState,
            VkSurfaceKHR               vkSurface,
            uint32_t                   graphicsFamilyIndex,
            uint32_t                   presentFamilyIndex,
            const SwapchainDesc&       desc,
            VkSwapchainKHR             oldSwapchain,
            bool&                      oldSwapchainRetired,
            CreateSemaphoreFn&&        createSemaphore
        ) {
            oldSwapchainRetired = false;

            if (desc.desiredExtent.width == 0u || desc.desiredExtent.height == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain desired extent must be non-zero");
            }

            if (deviceState == nullptr || deviceState->device == VK_NULL_HANDLE || deviceState->physicalDevice == VK_NULL_HANDLE) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device native state is not initialized");
            }
            if (deviceState->ownerInstanceState == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device owner instance state is null");
            }
            if (vkSurface == VK_NULL_HANDLE) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Surface handle is null");
            }

            const detail::InstanceDispatch& instanceDispatch = deviceState->ownerInstanceState->dispatch;
            const detail::DeviceDispatch&   deviceDispatch   = deviceState->dispatch;
            if (instanceDispatch.getPhysicalDeviceSurfaceCapabilitiesKhr == nullptr || instanceDispatch.getPhysicalDeviceSurfaceFormatsKhr == nullptr || instanceDispatch.getPhysicalDeviceSurfacePresentModesKhr == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Instance dispatch table is missing surface query functions");
            }
            if (deviceDispatch.createSwapchainKhr == nullptr || deviceDispatch.destroySwapchainKhr == nullptr || deviceDispatch.getSwapchainImagesKhr == nullptr || deviceDispatch.createImageView == nullptr || deviceDispatch.destroyImageView == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device dispatch table is missing swapchain/imageView functions");
            }

            VkSurfaceCapabilitiesKHR capabilities{};
            VkResult                 result = instanceDispatch.getPhysicalDeviceSurfaceCapabilitiesKhr(deviceState->physicalDevice, vkSurface, &capabilities);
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

            uint32_t formatCount = 0u;
            result               = instanceDispatch.getPhysicalDeviceSurfaceFormatsKhr(deviceState->physicalDevice, vkSurface, &formatCount, nullptr);
            if (result != VK_SUCCESS || formatCount == 0u) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkGetPhysicalDeviceSurfaceFormatsKHR (count) failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }

            std::vector<VkSurfaceFormatKHR> surfaceFormats(formatCount);
            result = instanceDispatch.getPhysicalDeviceSurfaceFormatsKhr(deviceState->physicalDevice, vkSurface, &formatCount, surfaceFormats.data());
            if (result != VK_SUCCESS || formatCount == 0u) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkGetPhysicalDeviceSurfaceFormatsKHR failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }
            surfaceFormats.resize(formatCount);

            uint32_t presentModeCount = 0u;
            result                    = instanceDispatch.getPhysicalDeviceSurfacePresentModesKhr(deviceState->physicalDevice, vkSurface, &presentModeCount, nullptr);
            if (result != VK_SUCCESS || presentModeCount == 0u) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkGetPhysicalDeviceSurfacePresentModesKHR (count) failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }

            std::vector<VkPresentModeKHR> presentModes(presentModeCount);
            result = instanceDispatch.getPhysicalDeviceSurfacePresentModesKhr(deviceState->physicalDevice, vkSurface, &presentModeCount, presentModes.data());
            if (result != VK_SUCCESS || presentModeCount == 0u) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkGetPhysicalDeviceSurfacePresentModesKHR failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }
            presentModes.resize(presentModeCount);

            const VkImageUsageFlags vkUsage = detail::toVkImageUsageFlags(desc.imageUsage.bits());
            if (vkUsage == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain imageUsage must not be empty");
            }
            if ((vkUsage & capabilities.supportedUsageFlags) != vkUsage) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Requested swapchain imageUsage flags are not supported by this surface");
            }

            VkExtent2D chosenExtent{};
            if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
                chosenExtent = capabilities.currentExtent;
            }
            else {
                chosenExtent.width  = std::clamp(desc.desiredExtent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
                chosenExtent.height = std::clamp(desc.desiredExtent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
            }
            if (chosenExtent.width == 0u || chosenExtent.height == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Resolved swapchain extent is zero");
            }

            uint32_t minImageCount = std::max(desc.preferredImageCount, capabilities.minImageCount);
            if (capabilities.maxImageCount > 0u && minImageCount > capabilities.maxImageCount) {
                minImageCount = capabilities.maxImageCount;
            }

            const VkSurfaceFormatKHR chosenFormat      = chooseSurfaceFormat(surfaceFormats, desc.preferredFormat);
            const VkPresentModeKHR   chosenPresentMode = choosePresentMode(presentModes, desc.preferredPresentMode);
            const auto               compositeAlpha    = chooseCompositeAlpha(capabilities.supportedCompositeAlpha);

            const std::array<uint32_t, 2> familyIndices{graphicsFamilyIndex, presentFamilyIndex};

            VkSwapchainCreateInfoKHR createInfo{};
            createInfo.sType            = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
            createInfo.surface          = vkSurface;
            createInfo.minImageCount    = minImageCount;
            createInfo.imageFormat      = chosenFormat.format;
            createInfo.imageColorSpace  = chosenFormat.colorSpace;
            createInfo.imageExtent      = chosenExtent;
            createInfo.imageArrayLayers = 1u;
            createInfo.imageUsage       = vkUsage;
            createInfo.preTransform     = capabilities.currentTransform;
            createInfo.compositeAlpha   = compositeAlpha;
            createInfo.presentMode      = chosenPresentMode;
            createInfo.clipped          = desc.clipped ? VK_TRUE : VK_FALSE;
            createInfo.oldSwapchain     = oldSwapchain;

            if (graphicsFamilyIndex != presentFamilyIndex) {
                createInfo.imageSharingMode      = VK_SHARING_MODE_CONCURRENT;
                createInfo.queueFamilyIndexCount = static_cast<uint32_t>(familyIndices.size());
                createInfo.pQueueFamilyIndices   = familyIndices.data();
            }
            else {
                createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
            }

            VkSwapchainKHR vkSwapchain = VK_NULL_HANDLE;
            result                     = deviceDispatch.createSwapchainKhr(deviceState->device, &createInfo, nullptr, &vkSwapchain);
            if (result != VK_SUCCESS || vkSwapchain == VK_NULL_HANDLE) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkCreateSwapchainKHR failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }

            // Once vkCreateSwapchainKHR succeeds with a non-null oldSwapchain, Vulkan marks oldSwapchain retired.
            oldSwapchainRetired = (oldSwapchain != VK_NULL_HANDLE);

            auto* newState        = new detail::SwapchainNativeState{};
            newState->swapchain   = vkSwapchain;
            newState->surface     = vkSurface;
            newState->format      = chosenFormat.format;
            newState->colorSpace  = chosenFormat.colorSpace;
            newState->presentMode = chosenPresentMode;
            newState->extent      = chosenExtent;

            uint32_t imageCount = 0u;
            result              = deviceDispatch.getSwapchainImagesKhr(deviceState->device, vkSwapchain, &imageCount, nullptr);
            if (result != VK_SUCCESS || imageCount == 0u) {
                destroySwapchainState(deviceState, newState);
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkGetSwapchainImagesKHR (count) failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }

            newState->images.resize(imageCount, VK_NULL_HANDLE);
            result = deviceDispatch.getSwapchainImagesKhr(deviceState->device, vkSwapchain, &imageCount, newState->images.data());
            if (result != VK_SUCCESS || imageCount == 0u) {
                destroySwapchainState(deviceState, newState);
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkGetSwapchainImagesKHR failed: "} + std::string{detail::vkResultName(result)},
                    static_cast<int64_t>(result)
                );
            }
            newState->images.resize(imageCount);

            newState->imageViews.reserve(imageCount);
            for (VkImage image : newState->images) {
                VkImageViewCreateInfo viewInfo{};
                viewInfo.sType                           = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
                viewInfo.image                           = image;
                viewInfo.viewType                        = VK_IMAGE_VIEW_TYPE_2D;
                viewInfo.format                          = chosenFormat.format;
                viewInfo.components.r                    = VK_COMPONENT_SWIZZLE_IDENTITY;
                viewInfo.components.g                    = VK_COMPONENT_SWIZZLE_IDENTITY;
                viewInfo.components.b                    = VK_COMPONENT_SWIZZLE_IDENTITY;
                viewInfo.components.a                    = VK_COMPONENT_SWIZZLE_IDENTITY;
                viewInfo.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
                viewInfo.subresourceRange.baseMipLevel   = 0u;
                viewInfo.subresourceRange.levelCount     = 1u;
                viewInfo.subresourceRange.baseArrayLayer = 0u;
                viewInfo.subresourceRange.layerCount     = 1u;

                VkImageView view = VK_NULL_HANDLE;
                result           = deviceDispatch.createImageView(deviceState->device, &viewInfo, nullptr, &view);
                if (result != VK_SUCCESS || view == VK_NULL_HANDLE) {
                    destroySwapchainState(deviceState, newState);
                    return aru::base::makeUnexpected(
                        aru::base::ErrorCode::GraphicsFailure,
                        std::string{"vkCreateImageView failed: "} + std::string{detail::vkResultName(result)},
                        static_cast<int64_t>(result)
                    );
                }
                newState->imageViews.push_back(view);
            }

            std::vector<BinarySemaphoreOwner> newSemaphores{};
            newSemaphores.reserve(imageCount);
            for (uint32_t i = 0u; i < imageCount; ++i) {
                auto semResult = createSemaphore(i + 1u);
                if (!semResult.has_value()) {
                    while (!newSemaphores.empty()) {
                        newSemaphores.pop_back();
                    }
                    destroySwapchainState(deviceState, newState);
                    return std::unexpected(semResult.error());
                }
                newSemaphores.push_back(std::move(semResult.value()));
            }

            return BuiltSwapchain{
                .state       = newState,
                .semaphores  = std::move(newSemaphores),
                .extent      = Extent2D{.width = chosenExtent.width, .height = chosenExtent.height},
                .format      = static_cast<Format>(detail::fromVkFormat(chosenFormat.format)),
                .presentMode = static_cast<PresentMode>(detail::fromVkPresentMode(chosenPresentMode)),
                .imageCount  = imageCount
            };
        }
    };

    Swapchain::Swapchain(
        uint32_t                          swapchainId,
        void*                             state,
        void*                             deviceState,
        uint32_t                          gfxFamilyIndex,
        uint32_t                          prsFamilyIndex,
        Extent2D                          extent,
        Format                            format,
        PresentMode                       presentMode,
        uint32_t                          imageCount,
        std::vector<BinarySemaphoreOwner> semaphores
    ) noexcept
        : id{swapchainId},
          nativeState{state},
          ownerDeviceState{deviceState},
          graphicsFamilyIndex{gfxFamilyIndex},
          presentFamilyIndex{prsFamilyIndex},
          currentExtent{extent},
          currentFormat{format},
          currentPresentMode{presentMode},
          swapchainImageCount{imageCount},
          presentSemaphores{std::move(semaphores)} {}

    Swapchain::~Swapchain() noexcept {
        while (!presentSemaphores.empty()) {
            presentSemaphores.pop_back();
        }

        auto* deviceState    = static_cast<detail::DeviceNativeState*>(ownerDeviceState);
        auto* swapchainState = static_cast<detail::SwapchainNativeState*>(nativeState);
        destroySwapchainState(deviceState, swapchainState);

        nativeState         = nullptr;
        ownerDeviceState    = nullptr;
        swapchainImageCount = 0u;
    }

    handle::Swapchain::Swapchain(aru::graphics::Swapchain& target) noexcept
        : baseSwapchain{target} {}

    uint32_t handle::Swapchain::id() const noexcept {
        return baseSwapchain.id;
    }

    bool handle::Swapchain::isValid() const noexcept {
        if (baseSwapchain.nativeState == nullptr || baseSwapchain.ownerDeviceState == nullptr) {
            return false;
        }
        auto* state = static_cast<detail::SwapchainNativeState*>(baseSwapchain.nativeState);
        return state->swapchain != VK_NULL_HANDLE;
    }

    Extent2D handle::Swapchain::extent() const noexcept {
        return baseSwapchain.currentExtent;
    }

    Format handle::Swapchain::format() const noexcept {
        return baseSwapchain.currentFormat;
    }

    PresentMode handle::Swapchain::presentMode() const noexcept {
        return baseSwapchain.currentPresentMode;
    }

    uint32_t handle::Swapchain::imageCount() const noexcept {
        return baseSwapchain.swapchainImageCount;
    }

    aru::base::Result<handle::BinarySemaphore> handle::Swapchain::renderFinishedSemaphore(uint32_t imageIndex) const {
        if (imageIndex >= baseSwapchain.presentSemaphores.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Swapchain image index is out of range for renderFinishedSemaphore");
        }
        return handle::BinarySemaphore{*baseSwapchain.presentSemaphores[imageIndex]};
    }

    aru::base::Result<AcquiredImage> handle::Swapchain::acquireNextImage(const handle::BinarySemaphore& signalSemaphore, uint64_t timeoutNanoseconds) {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Swapchain handle is not valid");
        }
        if (!signalSemaphore.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Acquire signal semaphore handle is not valid");
        }
        if (signalSemaphore.baseSemaphore.ownerDeviceState != baseSwapchain.ownerDeviceState) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Acquire signal semaphore does not belong to the same device as the swapchain");
        }

        auto* deviceState    = static_cast<detail::DeviceNativeState*>(baseSwapchain.ownerDeviceState);
        auto* swapchainState = static_cast<detail::SwapchainNativeState*>(baseSwapchain.nativeState);
        if (deviceState->dispatch.acquireNextImageKhr == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkAcquireNextImageKHR is not resolved");
        }

        uint32_t       imageIndex = aru::base::invalidIndex;
        const VkResult result     = deviceState->dispatch.acquireNextImageKhr(
            deviceState->device,
            swapchainState->swapchain,
            timeoutNanoseconds,
            detail::uint64ToHandle<VkSemaphore>(signalSemaphore.baseSemaphore.nativeHandle),
            VK_NULL_HANDLE,
            &imageIndex
        );

        if (result == VK_SUCCESS) {
            return AcquiredImage{.imageIndex = imageIndex, .status = SwapchainStatus::Ok};
        }
        if (result == VK_SUBOPTIMAL_KHR) {
            return AcquiredImage{.imageIndex = imageIndex, .status = SwapchainStatus::Suboptimal};
        }
        if (result == VK_ERROR_OUT_OF_DATE_KHR) {
            return AcquiredImage{.imageIndex = aru::base::invalidIndex, .status = SwapchainStatus::OutOfDate};
        }

        return aru::base::makeUnexpected(
            aru::base::ErrorCode::GraphicsFailure,
            std::string{"vkAcquireNextImageKHR failed: "} + std::string{detail::vkResultName(result)},
            static_cast<int64_t>(result)
        );
    }

    aru::base::Result<void> handle::Swapchain::recreate(const SwapchainDesc& desc) {
        if (desc.desiredExtent.width == 0u || desc.desiredExtent.height == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain recreate extent must be non-zero");
        }
        if (baseSwapchain.nativeState == nullptr || baseSwapchain.ownerDeviceState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Swapchain is not initialized");
        }

        auto* deviceState = static_cast<detail::DeviceNativeState*>(baseSwapchain.ownerDeviceState);
        auto* oldState    = static_cast<detail::SwapchainNativeState*>(baseSwapchain.nativeState);
        if (deviceState->device == VK_NULL_HANDLE || deviceState->dispatch.deviceWaitIdle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const VkResult waitResult = deviceState->dispatch.deviceWaitIdle(deviceState->device);
        if (waitResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkDeviceWaitIdle before swapchain recreate failed: "} + std::string{detail::vkResultName(waitResult)},
                static_cast<int64_t>(waitResult)
            );
        }

        bool       oldSwapchainRetired = false;
        const auto makeSemaphore       = [deviceState](uint32_t semaphoreId) {
            return aru::graphics::BinarySemaphore::create(semaphoreId, static_cast<void*>(deviceState));
        };
        auto builtResult = SwapchainInternal::buildSwapchain(
            deviceState,
            oldState->surface,
            baseSwapchain.graphicsFamilyIndex,
            baseSwapchain.presentFamilyIndex,
            desc,
            oldState->swapchain,
            oldSwapchainRetired,
            makeSemaphore
        );
        if (!builtResult.has_value()) {
            if (oldSwapchainRetired) {
                while (!baseSwapchain.presentSemaphores.empty()) {
                    baseSwapchain.presentSemaphores.pop_back();
                }
                const VkSurfaceKHR savedSurface = oldState->surface;
                destroySwapchainState(deviceState, oldState);
                auto* emptyState    = new detail::SwapchainNativeState{};
                emptyState->surface = savedSurface;
                baseSwapchain.nativeState         = static_cast<void*>(emptyState);
                baseSwapchain.swapchainImageCount = 0u;
                baseSwapchain.currentExtent       = Extent2D{};
            }
            return std::unexpected(builtResult.error());
        }

        SwapchainInternal::BuiltSwapchain built = std::move(builtResult.value());

        while (!baseSwapchain.presentSemaphores.empty()) {
            baseSwapchain.presentSemaphores.pop_back();
        }
        destroySwapchainState(deviceState, oldState);

        baseSwapchain.nativeState         = static_cast<void*>(built.state);
        baseSwapchain.presentSemaphores   = std::move(built.semaphores);
        baseSwapchain.currentExtent       = built.extent;
        baseSwapchain.currentFormat       = built.format;
        baseSwapchain.currentPresentMode  = built.presentMode;
        baseSwapchain.swapchainImageCount = built.imageCount;

        return {};
    }

    aru::base::Result<handle::Swapchain> handle::Device::createSwapchain(const handle::Surface& surface, const SwapchainDesc& desc) {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }
        if (!surface.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Surface handle is not valid");
        }

        auto* deviceState = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        if (deviceState->ownerInstanceState == nullptr || surface.baseSurface.ownerInstanceState != static_cast<void*>(deviceState->ownerInstanceState)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Surface does not belong to the same instance as this device");
        }
        if (baseDevice.graphicsQueueIndex == aru::base::invalidIndex || baseDevice.graphicsQueueIndex >= baseDevice.queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device does not have a graphics queue");
        }
        if (baseDevice.presentQueueIndex == aru::base::invalidIndex || baseDevice.presentQueueIndex >= baseDevice.queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device does not have a present queue");
        }

        const uint32_t graphicsFamilyIndex = handle::Queue{*baseDevice.queues[baseDevice.graphicsQueueIndex]}.familyIndex();
        const uint32_t presentFamilyIndex  = handle::Queue{*baseDevice.queues[baseDevice.presentQueueIndex]}.familyIndex();

        bool       oldSwapchainRetired = false;
        const auto makeSemaphore       = [deviceState](uint32_t semaphoreId) {
            return aru::graphics::BinarySemaphore::create(semaphoreId, static_cast<void*>(deviceState));
        };
        auto builtResult = SwapchainInternal::buildSwapchain(
            deviceState,
            detail::uint64ToSurface(surface.baseSurface.nativeHandle),
            graphicsFamilyIndex,
            presentFamilyIndex,
            desc,
            VK_NULL_HANDLE,
            oldSwapchainRetired,
            makeSemaphore
        );
        if (!builtResult.has_value()) {
            return std::unexpected(builtResult.error());
        }

        SwapchainInternal::BuiltSwapchain built       = std::move(builtResult.value());
        const uint32_t                    swapchainId = baseDevice.nextSwapchainId;

        SwapchainOwner swapchainOwner = aru::base::adoptOwner(new aru::graphics::Swapchain(
            swapchainId,
            static_cast<void*>(built.state),
            baseDevice.nativeState,
            graphicsFamilyIndex,
            presentFamilyIndex,
            built.extent,
            built.format,
            built.presentMode,
            built.imageCount,
            std::move(built.semaphores)
        ));

        ++baseDevice.nextSwapchainId;
        baseDevice.swapchains.push_back(std::move(swapchainOwner));

        return handle::Swapchain{*baseDevice.swapchains.back()};
    }

    bool handle::Device::destroySwapchain(uint32_t swapchainId) noexcept {
        for (size_t i = 0u; i < baseDevice.swapchains.size(); ++i) {
            if (baseDevice.swapchains[i]->id == swapchainId) {
                baseDevice.swapchains.erase(baseDevice.swapchains.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
        }
        return false;
    }

    size_t handle::Device::swapchainCount() const noexcept {
        return baseDevice.swapchains.size();
    }
}
