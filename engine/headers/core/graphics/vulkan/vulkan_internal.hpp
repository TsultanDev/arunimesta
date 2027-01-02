#pragma once

#include <atomic>
#include <bit>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#ifndef VK_USE_PLATFORM_WIN32_KHR
#define VK_USE_PLATFORM_WIN32_KHR
#endif
#endif

#include <vulkan/vulkan.h>

namespace aru::graphics::detail {
    inline constexpr uint32_t vulkanApiVersion13 = VK_API_VERSION_1_3;
    inline constexpr uint32_t vulkanApiVersion14 = VK_MAKE_API_VERSION(0u, 1u, 4u, 0u);

    struct RawApiVersion {
        uint32_t major{0u};
        uint32_t minor{0u};
        uint32_t patch{0u};
    };

    struct GlobalDispatch {
        PFN_vkGetInstanceProcAddr                  getInstanceProcAddr{};
        PFN_vkEnumerateInstanceVersion           enumerateInstanceVersion{};
        PFN_vkEnumerateInstanceExtensionProperties enumerateInstanceExtensionProperties{};
        PFN_vkEnumerateInstanceLayerProperties     enumerateInstanceLayerProperties{};
        PFN_vkCreateInstance                       createInstance{};
    };

    struct InstanceDispatch {
        PFN_vkGetInstanceProcAddr                    getInstanceProcAddr{};
        PFN_vkDestroyInstance                        destroyInstance{};
        PFN_vkCreateDebugUtilsMessengerEXT           createDebugUtilsMessengerExt{};
        PFN_vkDestroyDebugUtilsMessengerEXT          destroyDebugUtilsMessengerExt{};
        PFN_vkDestroySurfaceKHR                      destroySurfaceKhr{};
#if defined(_WIN32)
        PFN_vkCreateWin32SurfaceKHR                  createWin32SurfaceKhr{};
#endif
        PFN_vkEnumeratePhysicalDevices               enumeratePhysicalDevices{};
        PFN_vkGetPhysicalDeviceProperties            getPhysicalDeviceProperties{};
        PFN_vkGetPhysicalDeviceProperties2           getPhysicalDeviceProperties2{};
        PFN_vkGetPhysicalDeviceFeatures2             getPhysicalDeviceFeatures2{};
        PFN_vkGetPhysicalDeviceMemoryProperties      getPhysicalDeviceMemoryProperties{};
        PFN_vkGetPhysicalDeviceMemoryProperties2     getPhysicalDeviceMemoryProperties2{};
        PFN_vkGetPhysicalDeviceQueueFamilyProperties getPhysicalDeviceQueueFamilyProperties{};
        PFN_vkEnumerateDeviceExtensionProperties     getPhysicalDeviceExtensionProperties{};
        PFN_vkGetPhysicalDeviceSurfaceSupportKHR      getPhysicalDeviceSurfaceSupportKhr{};
        PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR getPhysicalDeviceSurfaceCapabilitiesKhr{};
        PFN_vkGetPhysicalDeviceSurfaceFormatsKHR      getPhysicalDeviceSurfaceFormatsKhr{};
        PFN_vkGetPhysicalDeviceSurfacePresentModesKHR getPhysicalDeviceSurfacePresentModesKhr{};
        PFN_vkCreateDevice                            createDevice{};
        PFN_vkGetDeviceProcAddr                       getDeviceProcAddr{};
    };

    struct DeviceDispatch {
        PFN_vkDestroyDevice                   destroyDevice{};
        PFN_vkGetDeviceQueue                  getDeviceQueue{};
        PFN_vkDeviceWaitIdle                  deviceWaitIdle{};
        PFN_vkQueueWaitIdle                   queueWaitIdle{};
        PFN_vkCreateSwapchainKHR              createSwapchainKhr{};
        PFN_vkDestroySwapchainKHR             destroySwapchainKhr{};
        PFN_vkGetSwapchainImagesKHR           getSwapchainImagesKhr{};
        PFN_vkAcquireNextImageKHR             acquireNextImageKhr{};
        PFN_vkQueuePresentKHR                 queuePresentKhr{};
        PFN_vkCreateImageView                 createImageView{};
        PFN_vkDestroyImageView                destroyImageView{};
        PFN_vkCreateSemaphore                 createSemaphore{};
        PFN_vkDestroySemaphore                destroySemaphore{};
        PFN_vkWaitSemaphores                  waitSemaphores{};
        PFN_vkSignalSemaphore                 signalSemaphore{};
        PFN_vkGetSemaphoreCounterValue        getSemaphoreCounterValue{};
        PFN_vkCreateCommandPool               createCommandPool{};
        PFN_vkDestroyCommandPool              destroyCommandPool{};
        PFN_vkResetCommandPool                resetCommandPool{};
        PFN_vkAllocateCommandBuffers          allocateCommandBuffers{};
        PFN_vkResetCommandBuffer              resetCommandBuffer{};
        PFN_vkBeginCommandBuffer              beginCommandBuffer{};
        PFN_vkEndCommandBuffer                endCommandBuffer{};
        PFN_vkCmdPipelineBarrier2             cmdPipelineBarrier2{};
        PFN_vkCmdBeginRendering               cmdBeginRendering{};
        PFN_vkCmdEndRendering                 cmdEndRendering{};
        PFN_vkQueueSubmit2                    queueSubmit2{};
        PFN_vkAllocateMemory                  allocateMemory{};
        PFN_vkFreeMemory                      freeMemory{};
        PFN_vkMapMemory                       mapMemory{};
        PFN_vkUnmapMemory                     unmapMemory{};
        PFN_vkFlushMappedMemoryRanges         flushMappedMemoryRanges{};
        PFN_vkInvalidateMappedMemoryRanges    invalidateMappedMemoryRanges{};
        PFN_vkBindBufferMemory                bindBufferMemory{};
        PFN_vkBindImageMemory                 bindImageMemory{};
        PFN_vkBindBufferMemory2               bindBufferMemory2{};
        PFN_vkBindImageMemory2                bindImageMemory2{};
        PFN_vkGetBufferMemoryRequirements     getBufferMemoryRequirements{};
        PFN_vkGetImageMemoryRequirements      getImageMemoryRequirements{};
        PFN_vkGetBufferMemoryRequirements2    getBufferMemoryRequirements2{};
        PFN_vkGetImageMemoryRequirements2     getImageMemoryRequirements2{};
        PFN_vkGetDeviceBufferMemoryRequirements getDeviceBufferMemoryRequirements{};
        PFN_vkGetDeviceImageMemoryRequirements  getDeviceImageMemoryRequirements{};
        PFN_vkCreateBuffer                    createBuffer{};
        PFN_vkDestroyBuffer                   destroyBuffer{};
        PFN_vkCreateImage                     createImage{};
        PFN_vkDestroyImage                    destroyImage{};
        PFN_vkCreateSampler                   createSampler{};
        PFN_vkDestroySampler                  destroySampler{};
        PFN_vkCmdCopyBuffer                   cmdCopyBuffer{};
        PFN_vkCmdCopyBufferToImage            cmdCopyBufferToImage{};
        PFN_vkGetBufferDeviceAddress          getBufferDeviceAddress{};
        PFN_vkCreateDescriptorSetLayout       createDescriptorSetLayout{};
        PFN_vkDestroyDescriptorSetLayout      destroyDescriptorSetLayout{};
        PFN_vkCreateDescriptorPool            createDescriptorPool{};
        PFN_vkDestroyDescriptorPool           destroyDescriptorPool{};
        PFN_vkAllocateDescriptorSets          allocateDescriptorSets{};
        PFN_vkUpdateDescriptorSets            updateDescriptorSets{};
        PFN_vkCmdBindDescriptorSets           cmdBindDescriptorSets{};
        PFN_vkCreateShaderModule              createShaderModule{};
        PFN_vkDestroyShaderModule             destroyShaderModule{};
        PFN_vkCreatePipelineLayout            createPipelineLayout{};
        PFN_vkDestroyPipelineLayout           destroyPipelineLayout{};
        PFN_vkCreateGraphicsPipelines         createGraphicsPipelines{};
        PFN_vkDestroyPipeline                 destroyPipeline{};
        PFN_vkCmdSetViewport                  cmdSetViewport{};
        PFN_vkCmdSetScissor                   cmdSetScissor{};
        PFN_vkCmdBindPipeline                 cmdBindPipeline{};
        PFN_vkCmdPushConstants                cmdPushConstants{};
        PFN_vkCmdBindIndexBuffer              cmdBindIndexBuffer{};
        PFN_vkCmdDraw                         cmdDraw{};
        PFN_vkCmdDrawIndexed                  cmdDrawIndexed{};
        PFN_vkCreatePipelineCache             createPipelineCache{};
        PFN_vkDestroyPipelineCache            destroyPipelineCache{};
        PFN_vkGetPipelineCacheData            getPipelineCacheData{};
        PFN_vkCreateQueryPool                 createQueryPool{};
        PFN_vkDestroyQueryPool                destroyQueryPool{};
        PFN_vkGetQueryPoolResults             getQueryPoolResults{};
        PFN_vkCmdResetQueryPool               cmdResetQueryPool{};
        PFN_vkCmdWriteTimestamp2              cmdWriteTimestamp2{};
    };

    struct LoaderNativeState {
        GlobalDispatch dispatch{};
        uint32_t       runtimeApiVersion{VK_API_VERSION_1_0};
    };

    struct InstanceNativeState {
        VkInstance               instance{VK_NULL_HANDLE};
        InstanceDispatch         dispatch{};
        VkDebugUtilsMessengerEXT debugMessenger{VK_NULL_HANDLE};
        std::atomic<uint64_t>    validationErrorCount{0u};
        std::atomic<uint64_t>    validationWarningCount{0u};
    };

    struct DeviceNativeState {
        VkDevice             device{VK_NULL_HANDLE};
        VkPhysicalDevice     physicalDevice{VK_NULL_HANDLE};
        InstanceNativeState* ownerInstanceState{};
        void*                allocatorHandle{};
        void*                ownerDevicePtr{};
        uint32_t             activeVulkanApiVersion{vulkanApiVersion13};
        uint32_t              maxPushConstantsSize{128u};
        bool                  fillModeNonSolid{false};
        VkDescriptorSetLayout bindlessSetLayout{VK_NULL_HANDLE};
        VkDescriptorPool      bindlessPool{VK_NULL_HANDLE};
        VkDescriptorSet       bindlessSet{VK_NULL_HANDLE};
        bool                  bindlessUpdateAfterBind{false};
        VkPipelineCache       pipelineCache{VK_NULL_HANDLE};
        float                 timestampPeriodNs{0.0f};
        bool                  timestampSupported{false};
        DeviceDispatch        dispatch{};
    };

    struct SwapchainNativeState {
        VkSwapchainKHR           swapchain{VK_NULL_HANDLE};
        VkSurfaceKHR             surface{VK_NULL_HANDLE};
        VkFormat                 format{VK_FORMAT_UNDEFINED};
        VkColorSpaceKHR          colorSpace{VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
        VkPresentModeKHR         presentMode{VK_PRESENT_MODE_FIFO_KHR};
        VkExtent2D               extent{};
        std::vector<VkImage>     images{};
        std::vector<VkImageView> imageViews{};
    };

    template <typename HandleT>
    [[nodiscard]] inline uint64_t handleToUint64(HandleT handle) noexcept {
        if constexpr (std::is_pointer_v<HandleT>) {
            return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(handle));
        }
        else {
            return static_cast<uint64_t>(handle);
        }
    }

    template <typename HandleT>
    [[nodiscard]] inline HandleT uint64ToHandle(uint64_t value) noexcept {
        if constexpr (std::is_pointer_v<HandleT>) {
            return reinterpret_cast<HandleT>(static_cast<uintptr_t>(value));
        }
        else {
            return static_cast<HandleT>(value);
        }
    }

    template <typename SurfaceHandleT = VkSurfaceKHR>
    [[nodiscard]] inline SurfaceHandleT uint64ToSurface(uint64_t value) noexcept {
        return uint64ToHandle<SurfaceHandleT>(value);
    }

    [[nodiscard]] constexpr VkFormat toVkFormat(uint32_t formatValue) noexcept {
        switch (formatValue) {
            case 1u:
                return VK_FORMAT_R8G8B8A8_UNORM;
            case 2u:
                return VK_FORMAT_R8G8B8A8_SRGB;
            case 3u:
                return VK_FORMAT_B8G8R8A8_UNORM;
            case 4u:
                return VK_FORMAT_B8G8R8A8_SRGB;
            case 5u:
                return VK_FORMAT_D32_SFLOAT;
            case 6u:
                return VK_FORMAT_D24_UNORM_S8_UINT;
            case 7u:
                return VK_FORMAT_R16G16B16A16_SFLOAT;
            case 0u:
            default:
                return VK_FORMAT_UNDEFINED;
        }
    }

    [[nodiscard]] constexpr uint32_t fromVkFormat(VkFormat format) noexcept {
        switch (format) {
            case VK_FORMAT_R8G8B8A8_UNORM:
                return 1u;
            case VK_FORMAT_R8G8B8A8_SRGB:
                return 2u;
            case VK_FORMAT_B8G8R8A8_UNORM:
                return 3u;
            case VK_FORMAT_B8G8R8A8_SRGB:
                return 4u;
            case VK_FORMAT_D32_SFLOAT:
                return 5u;
            case VK_FORMAT_D24_UNORM_S8_UINT:
                return 6u;
            case VK_FORMAT_R16G16B16A16_SFLOAT:
                return 7u;
            case VK_FORMAT_UNDEFINED:
            default:
                return 0u;
        }
    }

    [[nodiscard]] constexpr uint32_t imageFormatBytesPerPixel(uint32_t formatValue) noexcept {
        switch (formatValue) {
            case 1u:
            case 2u:
            case 3u:
            case 4u:
            case 5u:
            case 6u:
                return 4u;
            case 7u:
                return 8u;
            default:
                return 0u;
        }
    }

    [[nodiscard]] constexpr VkImageAspectFlags depthStencilAspectMask(uint32_t formatValue, bool includeStencil) noexcept {
        if (formatValue == 5u) {
            return VK_IMAGE_ASPECT_DEPTH_BIT;
        }
        if (formatValue == 6u) {
            return includeStencil
                ? static_cast<VkImageAspectFlags>(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT)
                : static_cast<VkImageAspectFlags>(VK_IMAGE_ASPECT_DEPTH_BIT);
        }
        return VK_IMAGE_ASPECT_COLOR_BIT;
    }

    [[nodiscard]] constexpr VkCompareOp toVkCompareOp(uint32_t compareOpValue) noexcept {
        switch (compareOpValue) {
            case 0u:
                return VK_COMPARE_OP_NEVER;
            case 1u:
                return VK_COMPARE_OP_LESS;
            case 2u:
                return VK_COMPARE_OP_EQUAL;
            case 3u:
                return VK_COMPARE_OP_LESS_OR_EQUAL;
            case 4u:
                return VK_COMPARE_OP_GREATER;
            case 5u:
                return VK_COMPARE_OP_NOT_EQUAL;
            case 6u:
                return VK_COMPARE_OP_GREATER_OR_EQUAL;
            case 7u:
            default:
                return VK_COMPARE_OP_ALWAYS;
        }
    }

    [[nodiscard]] constexpr VkFilter toVkFilter(uint32_t filterValue) noexcept {
        switch (filterValue) {
            case 0u:
                return VK_FILTER_NEAREST;
            case 1u:
            default:
                return VK_FILTER_LINEAR;
        }
    }

    [[nodiscard]] constexpr VkSamplerAddressMode toVkSamplerAddressMode(uint32_t addressModeValue) noexcept {
        switch (addressModeValue) {
            case 1u:
                return VK_SAMPLER_ADDRESS_MODE_REPEAT;
            case 0u:
            default:
                return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        }
    }

    [[nodiscard]] constexpr VkPresentModeKHR toVkPresentMode(uint32_t modeValue) noexcept {
        switch (modeValue) {
            case 0u:
                return VK_PRESENT_MODE_IMMEDIATE_KHR;
            case 1u:
                return VK_PRESENT_MODE_MAILBOX_KHR;
            case 3u:
                return VK_PRESENT_MODE_FIFO_RELAXED_KHR;
            case 2u:
            default:
                return VK_PRESENT_MODE_FIFO_KHR;
        }
    }

    [[nodiscard]] constexpr uint32_t fromVkPresentMode(VkPresentModeKHR mode) noexcept {
        switch (mode) {
            case VK_PRESENT_MODE_IMMEDIATE_KHR:
                return 0u;
            case VK_PRESENT_MODE_MAILBOX_KHR:
                return 1u;
            case VK_PRESENT_MODE_FIFO_RELAXED_KHR:
                return 3u;
            case VK_PRESENT_MODE_FIFO_KHR:
            default:
                return 2u;
        }
    }

    [[nodiscard]] constexpr VkImageUsageFlags toVkImageUsageFlags(uint32_t usageBits) noexcept {
        VkImageUsageFlags vkFlags = 0u;
        if ((usageBits & 0x00000001u) != 0u) {
            vkFlags |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        }
        if ((usageBits & 0x00000002u) != 0u) {
            vkFlags |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        }
        if ((usageBits & 0x00000004u) != 0u) {
            vkFlags |= VK_IMAGE_USAGE_SAMPLED_BIT;
        }
        if ((usageBits & 0x00000008u) != 0u) {
            vkFlags |= VK_IMAGE_USAGE_STORAGE_BIT;
        }
        if ((usageBits & 0x00000010u) != 0u) {
            vkFlags |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        }
        if ((usageBits & 0x00000020u) != 0u) {
            vkFlags |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
        }
        return vkFlags;
    }

    [[nodiscard]] constexpr VkImageLayout toVkImageLayout(uint32_t layoutValue) noexcept {
        switch (layoutValue) {
            case 1u:
                return VK_IMAGE_LAYOUT_GENERAL;
            case 2u:
                return VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            case 3u:
                return VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            case 4u:
                return VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            case 5u:
                return VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            case 6u:
                return VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            case 7u:
                return VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
            case 0u:
            default:
                return VK_IMAGE_LAYOUT_UNDEFINED;
        }
    }

    [[nodiscard]] constexpr VkAttachmentLoadOp toVkLoadOp(uint32_t loadOpValue) noexcept {
        switch (loadOpValue) {
            case 0u:
                return VK_ATTACHMENT_LOAD_OP_LOAD;
            case 1u:
                return VK_ATTACHMENT_LOAD_OP_CLEAR;
            case 2u:
            default:
                return VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        }
    }

    [[nodiscard]] constexpr VkAttachmentStoreOp toVkStoreOp(uint32_t storeOpValue) noexcept {
        switch (storeOpValue) {
            case 0u:
                return VK_ATTACHMENT_STORE_OP_STORE;
            case 1u:
            default:
                return VK_ATTACHMENT_STORE_OP_DONT_CARE;
        }
    }

    [[nodiscard]] constexpr VkPipelineStageFlags2 toVkPipelineStageFlags2(uint32_t stageBits) noexcept {
        VkPipelineStageFlags2 vkStages = VK_PIPELINE_STAGE_2_NONE;
        if ((stageBits & 0x00000001u) != 0u) {
            vkStages |= VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
        }
        if ((stageBits & 0x00000002u) != 0u) {
            vkStages |= VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        }
        if ((stageBits & 0x00000004u) != 0u) {
            vkStages |= VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        }
        if ((stageBits & 0x00000008u) != 0u) {
            vkStages |= VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT;
        }
        if ((stageBits & 0x00000010u) != 0u) {
            vkStages |= VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        }
        if ((stageBits & 0x00000020u) != 0u) {
            vkStages |= VK_PIPELINE_STAGE_2_HOST_BIT;
        }
        if ((stageBits & 0x00000040u) != 0u) {
            vkStages |= VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
        }
        if ((stageBits & 0x00000080u) != 0u) {
            vkStages |= VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        }
        if ((stageBits & 0x00000100u) != 0u) {
            vkStages |= VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT;
        }
        if ((stageBits & 0x00000200u) != 0u) {
            vkStages |= VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        }
        return vkStages;
    }

    [[nodiscard]] constexpr VkShaderStageFlags toVkShaderStageFlags(uint32_t stageBits) noexcept {
        VkShaderStageFlags vkFlags = 0u;
        if ((stageBits & 0x00000001u) != 0u) {
            vkFlags |= VK_SHADER_STAGE_VERTEX_BIT;
        }
        if ((stageBits & 0x00000002u) != 0u) {
            vkFlags |= VK_SHADER_STAGE_FRAGMENT_BIT;
        }
        if ((stageBits & 0x00000004u) != 0u) {
            vkFlags |= VK_SHADER_STAGE_COMPUTE_BIT;
        }
        return vkFlags;
    }

    [[nodiscard]] constexpr VkPrimitiveTopology toVkPrimitiveTopology(uint32_t topologyValue) noexcept {
        switch (topologyValue) {
            case 1u:
                return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
            case 2u:
                return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
            case 3u:
                return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
            case 0u:
            default:
                return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        }
    }

    [[nodiscard]] constexpr VkPolygonMode toVkPolygonMode(uint32_t modeValue) noexcept {
        switch (modeValue) {
            case 1u:
                return VK_POLYGON_MODE_LINE;
            case 0u:
            default:
                return VK_POLYGON_MODE_FILL;
        }
    }

    [[nodiscard]] constexpr VkCullModeFlags toVkCullModeFlags(uint32_t modeValue) noexcept {
        switch (modeValue) {
            case 1u:
                return VK_CULL_MODE_FRONT_BIT;
            case 2u:
                return VK_CULL_MODE_BACK_BIT;
            case 0u:
            default:
                return VK_CULL_MODE_NONE;
        }
    }

    [[nodiscard]] constexpr VkFrontFace toVkFrontFace(uint32_t faceValue) noexcept {
        switch (faceValue) {
            case 1u:
                return VK_FRONT_FACE_CLOCKWISE;
            case 0u:
            default:
                return VK_FRONT_FACE_COUNTER_CLOCKWISE;
        }
    }

    [[nodiscard]] constexpr VkIndexType toVkIndexType(uint32_t indexTypeValue) noexcept {
        switch (indexTypeValue) {
            case 0u:
                return VK_INDEX_TYPE_UINT16;
            case 1u:
            default:
                return VK_INDEX_TYPE_UINT32;
        }
    }

    [[nodiscard]] constexpr VkBufferUsageFlags toVkBufferUsageFlags(uint32_t usageBits) noexcept {
        VkBufferUsageFlags vkFlags = 0u;
        if ((usageBits & 0x00000001u) != 0u) {
            vkFlags |= VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        }
        if ((usageBits & 0x00000002u) != 0u) {
            vkFlags |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        }
        if ((usageBits & 0x00000004u) != 0u) {
            vkFlags |= VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
        }
        if ((usageBits & 0x00000008u) != 0u) {
            vkFlags |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        }
        if ((usageBits & 0x00000010u) != 0u) {
            vkFlags |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
        }
        if ((usageBits & 0x00000020u) != 0u) {
            vkFlags |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
        }
        if ((usageBits & 0x00000040u) != 0u) {
            vkFlags |= VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
        }
        if ((usageBits & 0x00000080u) != 0u) {
            vkFlags |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
        }
        return vkFlags;
    }

    [[nodiscard]] constexpr RawApiVersion decodeApiVersion(uint32_t rawVersion) noexcept {
        return RawApiVersion{
            .major = VK_API_VERSION_MAJOR(rawVersion),
            .minor = VK_API_VERSION_MINOR(rawVersion),
            .patch = VK_API_VERSION_PATCH(rawVersion)
        };
    }

    template <typename FnPtr>
    [[nodiscard]] inline FnPtr loadGlobalProc(PFN_vkGetInstanceProcAddr getInstanceProcAddr, const char* symbolName) noexcept {
        static_assert(std::is_pointer_v<FnPtr> && std::is_function_v<std::remove_pointer_t<FnPtr>>, "loadGlobalProc requires a function pointer type");
        if (getInstanceProcAddr == nullptr || symbolName == nullptr) {
            return nullptr;
        }
        const PFN_vkVoidFunction proc = getInstanceProcAddr(nullptr, symbolName);
        return (proc != nullptr) ? std::bit_cast<FnPtr>(proc) : nullptr;
    }

    template <typename FnPtr>
    [[nodiscard]] inline FnPtr loadInstanceProc(PFN_vkGetInstanceProcAddr getInstanceProcAddr, VkInstance instance, const char* symbolName) noexcept {
        static_assert(std::is_pointer_v<FnPtr> && std::is_function_v<std::remove_pointer_t<FnPtr>>, "loadInstanceProc requires a function pointer type");
        if (getInstanceProcAddr == nullptr || instance == VK_NULL_HANDLE || symbolName == nullptr) {
            return nullptr;
        }
        const PFN_vkVoidFunction proc = getInstanceProcAddr(instance, symbolName);
        return (proc != nullptr) ? std::bit_cast<FnPtr>(proc) : nullptr;
    }

    template <typename FnPtr>
    [[nodiscard]] inline FnPtr loadDeviceProc(PFN_vkGetDeviceProcAddr getDeviceProcAddr, VkDevice device, const char* symbolName) noexcept {
        static_assert(std::is_pointer_v<FnPtr> && std::is_function_v<std::remove_pointer_t<FnPtr>>, "loadDeviceProc requires a function pointer type");
        if (getDeviceProcAddr == nullptr || device == VK_NULL_HANDLE || symbolName == nullptr) {
            return nullptr;
        }
        const PFN_vkVoidFunction proc = getDeviceProcAddr(device, symbolName);
        return (proc != nullptr) ? std::bit_cast<FnPtr>(proc) : nullptr;
    }

    [[nodiscard]] constexpr std::string_view vkResultName(VkResult result) noexcept {
        switch (result) {
            case VK_SUCCESS:
                return "VK_SUCCESS";
            case VK_NOT_READY:
                return "VK_NOT_READY";
            case VK_TIMEOUT:
                return "VK_TIMEOUT";
            case VK_EVENT_SET:
                return "VK_EVENT_SET";
            case VK_EVENT_RESET:
                return "VK_EVENT_RESET";
            case VK_INCOMPLETE:
                return "VK_INCOMPLETE";
            case VK_ERROR_OUT_OF_HOST_MEMORY:
                return "VK_ERROR_OUT_OF_HOST_MEMORY";
            case VK_ERROR_OUT_OF_DEVICE_MEMORY:
                return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
            case VK_ERROR_INITIALIZATION_FAILED:
                return "VK_ERROR_INITIALIZATION_FAILED";
            case VK_ERROR_DEVICE_LOST:
                return "VK_ERROR_DEVICE_LOST";
            case VK_ERROR_MEMORY_MAP_FAILED:
                return "VK_ERROR_MEMORY_MAP_FAILED";
            case VK_ERROR_LAYER_NOT_PRESENT:
                return "VK_ERROR_LAYER_NOT_PRESENT";
            case VK_ERROR_EXTENSION_NOT_PRESENT:
                return "VK_ERROR_EXTENSION_NOT_PRESENT";
            case VK_ERROR_FEATURE_NOT_PRESENT:
                return "VK_ERROR_FEATURE_NOT_PRESENT";
            case VK_ERROR_INCOMPATIBLE_DRIVER:
                return "VK_ERROR_INCOMPATIBLE_DRIVER";
            case VK_ERROR_TOO_MANY_OBJECTS:
                return "VK_ERROR_TOO_MANY_OBJECTS";
            case VK_ERROR_FORMAT_NOT_SUPPORTED:
                return "VK_ERROR_FORMAT_NOT_SUPPORTED";
            case VK_ERROR_FRAGMENTED_POOL:
                return "VK_ERROR_FRAGMENTED_POOL";
            case VK_ERROR_UNKNOWN:
                return "VK_ERROR_UNKNOWN";
            case VK_ERROR_SURFACE_LOST_KHR:
                return "VK_ERROR_SURFACE_LOST_KHR";
            case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR:
                return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
            case VK_SUBOPTIMAL_KHR:
                return "VK_SUBOPTIMAL_KHR";
            case VK_ERROR_OUT_OF_DATE_KHR:
                return "VK_ERROR_OUT_OF_DATE_KHR";
            default:
                return "VK_RESULT_OTHER";
        }
    }
}
