module;
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

export module aru.core:graphics.Instance;

import :base.Types;
import :base.Owner;
import :base.Error;
import :base.Flags;
import :windowing.Window;
import :graphics.Types;
import :graphics.Loader;
import :graphics.Surface;
import :graphics.Adapter;
import :graphics.Device;

namespace aru::graphics {
    struct InstanceInternal;
}

export namespace aru::graphics {
    enum class ValidationMode : uint32_t {
        Auto     = 0,
        Enabled  = 1,
        Disabled = 2
    };

    struct InstanceDesc {
        std::string    applicationName{"Arunimesta"};
        ApiVersion     applicationVersion{0u, 1u, 0u};
        ValidationMode validation{ValidationMode::Auto};
        bool           requireValidation{false};
        bool           enableSurfaceExtensions{true};
        std::string    overrideLibraryPath{};
    };

    namespace handle {
        class Instance;
    }

    class Instance;
    using InstanceOwner = aru::base::Owner<Instance>;

    [[nodiscard]] aru::base::Result<InstanceOwner> createInstance(const InstanceDesc& desc = {});

    class Instance {
        LoaderOwner               loader{};
        void*                     nativeState{};
        ApiVersion                negotiatedApiVersion{};
        bool                      validationActive{false};
        uint32_t                  nextSurfaceId{1u};
        uint32_t                  nextDeviceId{1u};
        std::vector<AdapterOwner> adapters{};
        std::vector<SurfaceOwner> surfaces{};
        std::vector<DeviceOwner>  devices{};

        Instance(LoaderOwner loadedRuntime, void* state, ApiVersion apiVersion, bool isValidationActive) noexcept;

        [[nodiscard]] static aru::base::Result<InstanceOwner> create(const InstanceDesc& desc);

        friend struct InstanceInternal;
        friend class handle::Instance;
        friend aru::base::Result<InstanceOwner> createInstance(const InstanceDesc& desc);

        public:
        ~Instance() noexcept;

        Instance(const Instance&)            = delete;
        Instance& operator=(const Instance&) = delete;

        Instance(Instance&&) noexcept            = delete;
        Instance& operator=(Instance&&) noexcept = delete;
    };

    namespace handle {
        class Instance {
            aru::graphics::Instance& baseInstance;

            public:
            explicit Instance(aru::graphics::Instance& target) noexcept;

            Instance(const Instance&) noexcept = default;
            Instance(Instance&&) noexcept      = default;

            [[nodiscard]] ApiVersion                 apiVersion() const noexcept;
            [[nodiscard]] bool                       isValidationActive() const noexcept;
            [[nodiscard]] uint64_t                   validationErrorCount() const noexcept;
            [[nodiscard]] uint64_t                   validationWarningCount() const noexcept;
            [[nodiscard]] size_t                     adapterCount() const noexcept;
            [[nodiscard]] aru::base::Result<Adapter> adapter(size_t index) const;
            [[nodiscard]] aru::base::Result<Adapter> selectBestAdapter(AdapterPreference pref = AdapterPreference::HighPerformance, const Surface* optionalSurface = nullptr) const;
            [[nodiscard]] aru::base::Result<Surface> createSurface(const aru::windowing::NativeSurfaceHandle& windowSurface);
            [[nodiscard]] bool                       destroySurface(uint32_t surfaceId) noexcept;
            [[nodiscard]] aru::base::Result<Device>  createDevice(const DeviceDesc& desc, const Surface* presentSurface = nullptr);
            [[nodiscard]] bool                       destroyDevice(uint32_t deviceId) noexcept;
            [[nodiscard]] size_t                     surfaceCount() const noexcept;
            [[nodiscard]] size_t                     deviceCount() const noexcept;
        };
    }
}
