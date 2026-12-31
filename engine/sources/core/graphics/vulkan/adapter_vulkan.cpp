module;
#include "vulkan_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

module aru.core;

import :base.Types;
import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Surface;
import :graphics.Adapter;
import :graphics.Instance;

namespace aru::graphics {
    namespace {
        [[nodiscard]] int32_t scoreAdapterType(AdapterType type, AdapterPreference preference) noexcept {
            switch (preference) {
                case AdapterPreference::LowPower:
                    switch (type) {
                        case AdapterType::Integrated:
                            return 40;
                        case AdapterType::Discrete:
                            return 30;
                        case AdapterType::Virtual:
                            return 20;
                        case AdapterType::Cpu:
                            return 10;
                        case AdapterType::Unknown:
                        default:
                            return 0;
                    }
                case AdapterPreference::HighPerformance:
                case AdapterPreference::Any:
                default:
                    switch (type) {
                        case AdapterType::Discrete:
                            return 40;
                        case AdapterType::Integrated:
                            return 30;
                        case AdapterType::Virtual:
                            return 20;
                        case AdapterType::Cpu:
                            return 10;
                        case AdapterType::Unknown:
                        default:
                            return 0;
                    }
            }
        }
    }

    bool AdapterInfo::meetsMinimumRequirements() const noexcept {
        if (!apiVersion.isAtLeast(1u, 3u)) {
            return false;
        }
        if (graphicsQueueFamily == aru::base::invalidIndex) {
            return false;
        }

        aru::base::Flags<FeatureFlag> required{};
        required.set(FeatureFlag::DynamicRendering)
            .set(FeatureFlag::Synchronization2)
            .set(FeatureFlag::TimelineSemaphore)
            .set(FeatureFlag::BufferDeviceAddress)
            .set(FeatureFlag::DescriptorIndexing)
            .set(FeatureFlag::Swapchain);

        return supportedFeatures.hasAll(required);
    }

    Adapter::Adapter(void* rawHandle, void* instanceState, AdapterInfo adapterInfo, std::vector<QueueFamilyInfo> families) noexcept
        : nativeHandle{rawHandle},
          ownerInstanceState{instanceState},
          info{std::move(adapterInfo)},
          queueFamilies{std::move(families)} {}

    Adapter::~Adapter() noexcept {
        nativeHandle       = nullptr;
        ownerInstanceState = nullptr;
        queueFamilies.clear();
    }

    handle::Adapter::Adapter(aru::graphics::Adapter& target) noexcept
        : baseAdapter{target} {}

    const AdapterInfo& handle::Adapter::info() const noexcept {
        return baseAdapter.info;
    }

    std::span<const QueueFamilyInfo> handle::Adapter::queueFamilies() const noexcept {
        return baseAdapter.queueFamilies;
    }

    bool handle::Adapter::supportsFeature(FeatureFlag feature) const noexcept {
        return baseAdapter.info.supportedFeatures.has(feature);
    }

    bool handle::Adapter::supportsPresent(const Surface& surface) const noexcept {
        if (baseAdapter.nativeHandle == nullptr || baseAdapter.ownerInstanceState == nullptr) {
            return false;
        }
        if (surface.baseSurface.nativeHandle == 0u || surface.baseSurface.ownerInstanceState != baseAdapter.ownerInstanceState) {
            return false;
        }

        auto* state = static_cast<detail::InstanceNativeState*>(baseAdapter.ownerInstanceState);
        if (state->dispatch.getPhysicalDeviceSurfaceSupportKhr == nullptr) {
            return false;
        }

        auto         physicalDevice = static_cast<VkPhysicalDevice>(baseAdapter.nativeHandle);
        VkSurfaceKHR vkSurface      = detail::uint64ToSurface(surface.baseSurface.nativeHandle);

        if (baseAdapter.info.graphicsQueueFamily != aru::base::invalidIndex) {
            VkBool32       supported = VK_FALSE;
            const VkResult res       = state->dispatch.getPhysicalDeviceSurfaceSupportKhr(physicalDevice, baseAdapter.info.graphicsQueueFamily, vkSurface, &supported);
            if (res == VK_SUCCESS && supported == VK_TRUE) {
                return true;
            }
        }

        for (const QueueFamilyInfo& family : baseAdapter.queueFamilies) {
            if (family.familyIndex == aru::base::invalidIndex || family.familyIndex == baseAdapter.info.graphicsQueueFamily) {
                continue;
            }
            VkBool32       supported = VK_FALSE;
            const VkResult res       = state->dispatch.getPhysicalDeviceSurfaceSupportKhr(physicalDevice, family.familyIndex, vkSurface, &supported);
            if (res == VK_SUCCESS && supported == VK_TRUE) {
                return true;
            }
        }

        return false;
    }

    size_t handle::Instance::adapterCount() const noexcept {
        return baseInstance.adapters.size();
    }

    aru::base::Result<handle::Adapter> handle::Instance::adapter(size_t index) const {
        if (index >= baseInstance.adapters.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Adapter index is out of range");
        }
        return handle::Adapter{*baseInstance.adapters[index]};
    }

    aru::base::Result<handle::Adapter> handle::Instance::selectBestAdapter(AdapterPreference pref, const Surface* optionalSurface) const {
        if (baseInstance.adapters.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "No graphics adapters were enumerated");
        }

        size_t   bestIndex = baseInstance.adapters.size();
        int32_t  bestScore = -1;
        uint64_t bestVram  = 0u;

        for (size_t i = 0u; i < baseInstance.adapters.size(); ++i) {
            aru::graphics::Adapter& candidate = *baseInstance.adapters[i];
            if (!candidate.info.meetsMinimumRequirements()) {
                continue;
            }
            if (optionalSurface != nullptr) {
                if (!handle::Adapter{candidate}.supportsPresent(*optionalSurface)) {
                    continue;
                }
            }

            const int32_t  score = scoreAdapterType(candidate.info.type, pref);
            const uint64_t vram  = candidate.info.dedicatedVideoMemoryBytes;

            if (bestIndex == baseInstance.adapters.size() || score > bestScore || (score == bestScore && vram > bestVram)) {
                bestIndex = i;
                bestScore = score;
                bestVram  = vram;
            }
        }

        if (bestIndex == baseInstance.adapters.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "No graphics adapter meets minimum Vulkan 1.3 and surface requirements");
        }

        return handle::Adapter{*baseInstance.adapters[bestIndex]};
    }
}
