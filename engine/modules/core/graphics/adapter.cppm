module;
#include <cstdint>
#include <span>
#include <string>
#include <vector>

export module aru.core:graphics.Adapter;

import :base.Types;
import :base.Owner;
import :base.Flags;
import :graphics.Types;
import :graphics.Surface;

namespace aru::graphics {
    struct AdapterInternal;
}

export namespace aru::graphics {
    struct AdapterInfo {
        uint32_t                      adapterIndex{0u};
        std::string                   name{};
        uint32_t                      vendorId{0u};
        uint32_t                      deviceId{0u};
        AdapterType                   type{AdapterType::Unknown};
        ApiVersion                    apiVersion{};
        uint64_t                      dedicatedVideoMemoryBytes{0u};
        aru::base::Flags<FeatureFlag> supportedFeatures{};
        uint32_t                      graphicsQueueFamily{aru::base::invalidIndex};
        uint32_t                      computeQueueFamily{aru::base::invalidIndex};
        uint32_t                      transferQueueFamily{aru::base::invalidIndex};

        [[nodiscard]] bool meetsMinimumRequirements() const noexcept;
    };

    namespace handle {
        class Adapter;
        class Instance;
    }

    class Instance;

    class Adapter {
        void*                        nativeHandle{};
        void*                        ownerInstanceState{};
        AdapterInfo                  info{};
        std::vector<QueueFamilyInfo> queueFamilies{};

        Adapter(void* rawHandle, void* instanceState, AdapterInfo adapterInfo, std::vector<QueueFamilyInfo> families) noexcept;

        friend struct AdapterInternal;
        friend class handle::Adapter;
        friend class handle::Instance;
        friend class Instance;

        public:
        ~Adapter() noexcept;

        Adapter(const Adapter&)            = delete;
        Adapter& operator=(const Adapter&) = delete;

        Adapter(Adapter&&) noexcept            = delete;
        Adapter& operator=(Adapter&&) noexcept = delete;
    };

    using AdapterOwner = aru::base::Owner<Adapter>;

    namespace handle {
        class Adapter {
            aru::graphics::Adapter& baseAdapter;

            public:
            explicit Adapter(aru::graphics::Adapter& target) noexcept;

            Adapter(const Adapter&) noexcept = default;
            Adapter(Adapter&&) noexcept      = default;

            [[nodiscard]] const AdapterInfo&               info() const noexcept;
            [[nodiscard]] std::span<const QueueFamilyInfo> queueFamilies() const noexcept;
            [[nodiscard]] bool                             supportsFeature(FeatureFlag feature) const noexcept;
            [[nodiscard]] bool                             supportsPresent(const Surface& surface) const noexcept;
        };
    }
}
