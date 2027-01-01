module;
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

export module aru.core:graphics.Instance;

import :base.Types;
import :base.Handle;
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
        std::string    application_name{"Arunimesta"};
        ApiVersion     application_version{0u, 1u, 0u};
        ValidationMode validation{ValidationMode::Auto};
        bool           require_validation{false};
        bool           enable_surface_extensions{true};
        std::string    override_library_path{};
    };

    class Instance;
    using InstanceHandle = aru::base::Handle<Instance>;

    [[nodiscard]] aru::base::Result<InstanceHandle> createInstance(const InstanceDesc& desc = {});

    class Instance {
        LoaderHandle               loader{};
        void*                      native_state{};
        ApiVersion                 negotiated_api_version{};
        bool                       validation_active{false};
        uint32_t                   next_surface_id{1u};
        uint32_t                   next_device_id{1u};
        std::vector<AdapterHandle> adapters{};
        std::vector<Surface*>      surfaces{};
        std::vector<Device*>       devices{};

        Instance(LoaderHandle loaded_runtime, void* state, ApiVersion api_version, bool is_validation_active) noexcept;

        [[nodiscard]] static aru::base::Result<InstanceHandle> create(const InstanceDesc& desc);

        friend struct InstanceInternal;
        friend aru::base::Result<InstanceHandle> createInstance(const InstanceDesc& desc);

        public:
        ~Instance() noexcept;

        Instance(const Instance&)            = delete("Pinned engine object; manage via Handle<T>");
        Instance& operator=(const Instance&) = delete("Pinned engine object; manage via Handle<T>");

        Instance(Instance&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        Instance& operator=(Instance&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] ApiVersion                                                    apiVersion() const noexcept;
        [[nodiscard]] bool                                                          isValidationActive() const noexcept;
        [[nodiscard]] uint64_t                                                      validationErrorCount() const noexcept;
        [[nodiscard]] uint64_t                                                      validationWarningCount() const noexcept;
        [[nodiscard]] size_t                                                        adapterCount() const noexcept;
        [[nodiscard]] aru::base::Result<std::reference_wrapper<const Adapter>>      adapter(size_t index) const;
        [[nodiscard]] aru::base::Result<std::reference_wrapper<const Adapter>>      selectBestAdapter(AdapterPreference pref = AdapterPreference::HighPerformance, const Surface* optional_surface = nullptr) const;
        [[nodiscard]] aru::base::Result<SurfaceHandle>                              createSurface(const aru::windowing::NativeSurfaceHandle& window_surface);
        [[nodiscard]] aru::base::Result<DeviceHandle>                               createDevice(const DeviceDesc& desc, const Surface* present_surface = nullptr);
        [[nodiscard]] size_t                                                        surfaceCount() const noexcept;
        [[nodiscard]] size_t                                                        deviceCount() const noexcept;
    };
}

namespace aru::graphics {
    struct InstanceInternal {
        static void detachSurface(Instance& instance, Surface* surface) noexcept;
        static void detachDevice(Instance& instance, Device* device) noexcept;
    };
}
