module;
#include "vulkan_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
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
        if (!api_version.isAtLeast(1u, 3u)) {
            return false;
        }
        if (graphics_queue_family == aru::base::invalid_index) {
            return false;
        }

        auto required = aru::base::Flags<FeatureFlag>{};
        required.set(FeatureFlag::DynamicRendering)
            .set(FeatureFlag::Synchronization2)
            .set(FeatureFlag::TimelineSemaphore)
            .set(FeatureFlag::BufferDeviceAddress)
            .set(FeatureFlag::DescriptorIndexing)
            .set(FeatureFlag::Swapchain);

        return supported_features.hasAll(required);
    }

    Adapter::Adapter(void* raw_handle, void* instance_state, AdapterInfo info_value, std::vector<QueueFamilyInfo> families) noexcept
        : native_handle{raw_handle},
          owner_instance_state{instance_state},
          adapter_info{std::move(info_value)},
          queue_families{std::move(families)} {}

    Adapter::~Adapter() noexcept {
        native_handle        = nullptr;
        owner_instance_state = nullptr;
        queue_families.clear();
    }

    const AdapterInfo& Adapter::info() const noexcept {
        return adapter_info;
    }

    std::span<const QueueFamilyInfo> Adapter::queueFamilies() const noexcept {
        return queue_families;
    }

    bool Adapter::supportsFeature(FeatureFlag feature) const noexcept {
        return adapter_info.supported_features.has(feature);
    }

    bool Adapter::supportsPresent(const Surface& surface) const noexcept {
        if (native_handle == nullptr || owner_instance_state == nullptr) {
            return false;
        }
        if (surface.native_handle == 0u || surface.owner_instance_state != owner_instance_state) {
            return false;
        }

        auto* state = static_cast<detail::InstanceNativeState*>(owner_instance_state);
        if (state->dispatch.getPhysicalDeviceSurfaceSupportKhr == nullptr) {
            return false;
        }

        auto physical_device = static_cast<VkPhysicalDevice>(native_handle);
        auto vk_surface      = detail::uint64ToSurface(surface.native_handle);

        if (adapter_info.graphics_queue_family != aru::base::invalid_index) {
            auto       supported = VkBool32{VK_FALSE};
            const auto res       = state->dispatch.getPhysicalDeviceSurfaceSupportKhr(physical_device, adapter_info.graphics_queue_family, vk_surface, &supported);
            if (res == VK_SUCCESS && supported == VK_TRUE) {
                return true;
            }
        }

        for (const auto& family : queue_families) {
            if (family.family_index == aru::base::invalid_index || family.family_index == adapter_info.graphics_queue_family) {
                continue;
            }
            auto       supported = VkBool32{VK_FALSE};
            const auto res       = state->dispatch.getPhysicalDeviceSurfaceSupportKhr(physical_device, family.family_index, vk_surface, &supported);
            if (res == VK_SUCCESS && supported == VK_TRUE) {
                return true;
            }
        }

        return false;
    }

    size_t Instance::adapterCount() const noexcept {
        return adapters.size();
    }

    aru::base::Result<std::reference_wrapper<const Adapter>> Instance::adapter(size_t index) const {
        if (index >= adapters.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Adapter index is out of range");
        }
        return std::cref(*adapters[index]);
    }

    aru::base::Result<std::reference_wrapper<const Adapter>> Instance::selectBestAdapter(AdapterPreference pref, const Surface* optional_surface) const {
        if (adapters.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "No graphics adapters were enumerated");
        }

        auto best_index = adapters.size();
        auto best_score = int32_t{-1};
        auto best_vram  = uint64_t{0u};

        for (auto i = size_t{0u}; i < adapters.size(); ++i) {
            const auto& candidate = *adapters[i];
            if (!candidate.adapter_info.meetsMinimumRequirements()) {
                continue;
            }
            if (optional_surface != nullptr && !candidate.supportsPresent(*optional_surface)) {
                continue;
            }

            const auto score = scoreAdapterType(candidate.adapter_info.type, pref);
            const auto vram  = candidate.adapter_info.dedicated_video_memory_bytes;

            if (best_index == adapters.size() || score > best_score || (score == best_score && vram > best_vram)) {
                best_index = i;
                best_score = score;
                best_vram  = vram;
            }
        }

        if (best_index == adapters.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "No graphics adapter meets minimum Vulkan 1.3 and surface requirements");
        }

        return std::cref(*adapters[best_index]);
    }
}
