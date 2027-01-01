module;
#include <cstdint>
#include <span>
#include <string>
#include <vector>

export module aru.core:graphics.Adapter;

import :base.Types;
import :base.Handle;
import :base.Flags;
import :graphics.Types;
import :graphics.Surface;

namespace aru::graphics {
    struct AdapterInternal;
}

export namespace aru::graphics {
    struct AdapterInfo {
        uint32_t                      adapter_index{0u};
        std::string                   name{};
        uint32_t                      vendor_id{0u};
        uint32_t                      device_id{0u};
        AdapterType                   type{AdapterType::Unknown};
        ApiVersion                    api_version{};
        uint64_t                      dedicated_video_memory_bytes{0u};
        aru::base::Flags<FeatureFlag> supported_features{};
        uint32_t                      graphics_queue_family{aru::base::invalid_index};
        uint32_t                      compute_queue_family{aru::base::invalid_index};
        uint32_t                      transfer_queue_family{aru::base::invalid_index};

        [[nodiscard]] bool meetsMinimumRequirements() const noexcept;
    };

    class Instance;

    class Adapter {
        void*                        native_handle{};
        void*                        owner_instance_state{};
        AdapterInfo                  adapter_info{};
        std::vector<QueueFamilyInfo> queue_families{};

        Adapter(void* raw_handle, void* instance_state, AdapterInfo info_value, std::vector<QueueFamilyInfo> families) noexcept;

        friend struct AdapterInternal;
        friend class Instance;

        public:
        ~Adapter() noexcept;

        Adapter(const Adapter&)            = delete("Pinned engine object; manage via Handle<T>");
        Adapter& operator=(const Adapter&) = delete("Pinned engine object; manage via Handle<T>");

        Adapter(Adapter&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        Adapter& operator=(Adapter&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] const AdapterInfo&               info() const noexcept;
        [[nodiscard]] std::span<const QueueFamilyInfo> queueFamilies() const noexcept;
        [[nodiscard]] bool                             supportsFeature(FeatureFlag feature) const noexcept;
        [[nodiscard]] bool                             supportsPresent(const Surface& surface) const noexcept;
    };

    using AdapterHandle = aru::base::Handle<Adapter>;
}
