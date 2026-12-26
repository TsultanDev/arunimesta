#include "test_harness.hpp"

#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

import aru;

namespace {
    namespace base = aru::base;
    namespace win  = aru::windowing;
    namespace gfx  = aru::graphics;
}

static_assert(base::PinnedDataClass<gfx::Loader>);
static_assert(base::PinnedDataClass<gfx::Surface>);
static_assert(base::PinnedDataClass<gfx::Adapter>);
static_assert(base::PinnedDataClass<gfx::Queue>);
static_assert(base::PinnedDataClass<gfx::Device>);
static_assert(base::PinnedDataClass<gfx::Instance>);

static_assert(!std::is_polymorphic_v<gfx::Loader>);
static_assert(!std::is_polymorphic_v<gfx::Surface>);
static_assert(!std::is_polymorphic_v<gfx::Adapter>);
static_assert(!std::is_polymorphic_v<gfx::Queue>);
static_assert(!std::is_polymorphic_v<gfx::Device>);
static_assert(!std::is_polymorphic_v<gfx::Instance>);

static_assert(!std::is_polymorphic_v<gfx::handle::Loader>);
static_assert(!std::is_polymorphic_v<gfx::handle::Surface>);
static_assert(!std::is_polymorphic_v<gfx::handle::Adapter>);
static_assert(!std::is_polymorphic_v<gfx::handle::Queue>);
static_assert(!std::is_polymorphic_v<gfx::handle::Device>);
static_assert(!std::is_polymorphic_v<gfx::handle::Instance>);

static_assert(gfx::ApiVersion{1u, 3u, 0u} == gfx::ApiVersion{1u, 3u, 0u});
static_assert(!(gfx::ApiVersion{1u, 3u, 0u} == gfx::ApiVersion{1u, 3u, 1u}));
static_assert(gfx::ApiVersion{1u, 2u, 99u} < gfx::ApiVersion{1u, 3u, 0u});
static_assert(gfx::ApiVersion{1u, 3u, 0u} < gfx::ApiVersion{1u, 3u, 1u});
static_assert(gfx::ApiVersion{1u, 3u, 999u} < gfx::ApiVersion{1u, 4u, 0u});
static_assert(gfx::ApiVersion{1u, 4u, 0u} < gfx::ApiVersion{2u, 0u, 0u});
static_assert(gfx::ApiVersion{1u, 3u, 0u}.isAtLeast(1u, 3u));
static_assert(gfx::ApiVersion{1u, 4u, 0u}.isAtLeast(1u, 3u));
static_assert(gfx::ApiVersion{2u, 0u, 0u}.isAtLeast(1u, 4u));
static_assert(!gfx::ApiVersion{1u, 2u, 99u}.isAtLeast(1u, 3u));
static_assert(!gfx::ApiVersion{0u, 9u, 0u}.isAtLeast(1u, 0u));

ARU_TEST("graphics.ApiVersion comparison and formatting") {
    constexpr gfx::ApiVersion v130{1u, 3u, 0u};
    constexpr gfx::ApiVersion v13290{1u, 3u, 290u};
    constexpr gfx::ApiVersion v140{1u, 4u, 0u};

    ARU_EXPECT_EQ(v130, (gfx::ApiVersion{1u, 3u, 0u}));
    ARU_EXPECT(v130 < v13290);
    ARU_EXPECT(v13290 < v140);
    ARU_EXPECT(v130.isAtLeast(1u, 3u));
    ARU_EXPECT(v140.isAtLeast(1u, 3u));
    ARU_EXPECT(!v130.isAtLeast(1u, 4u));
    ARU_EXPECT_EQ(v130.format(), std::string{"1.3.0"});
    ARU_EXPECT_EQ(v13290.format(), std::string{"1.3.290"});
    ARU_EXPECT_EQ(v140.format(), std::string{"1.4.0"});
}

ARU_TEST("graphics.Loader default load and missing library failure") {
    auto loaderResult = gfx::createLoader();
    ARU_EXPECT(loaderResult.has_value());
    if (loaderResult.has_value()) {
        gfx::LoaderOwner loaderOwner = std::move(loaderResult.value());
        gfx::handle::Loader loader{*loaderOwner};
        ARU_EXPECT(loader.isLoaded());
        ARU_EXPECT(!loader.libraryPath().empty());
        ARU_EXPECT(loader.runtimeApiVersion().isAtLeast(1u, 3u));
        std::println("  [info] loader path='{}' runtimeApi={}", loader.libraryPath(), loader.runtimeApiVersion().format());
    }

    const auto missingLoader = gfx::createLoader("arunimesta_nonexistent_vulkan_loader_xyz.dll");
    ARU_EXPECT(!missingLoader.has_value());
    if (!missingLoader.has_value()) {
        ARU_EXPECT_EQ(missingLoader.error().code, base::ErrorCode::LibraryLoadFailed);
    }
}

ARU_TEST("graphics.Instance validation modes and adapter enumeration") {
    {
        auto autoResult = gfx::createInstance();
        ARU_EXPECT(autoResult.has_value());
        if (!autoResult.has_value()) {
            return;
        }

        gfx::InstanceOwner instOwner = std::move(autoResult.value());
        gfx::handle::Instance inst{*instOwner};
        ARU_EXPECT(inst.apiVersion().isAtLeast(1u, 3u));

#if ARU_DEBUG == 1
        ARU_EXPECT(inst.isValidationActive());
#elif ARU_DEBUG == 0
        ARU_EXPECT(!inst.isValidationActive());
#else
    #error "ARU_DEBUG must be defined as 0 or 1"
#endif

        ARU_EXPECT(inst.adapterCount() >= static_cast<size_t>(1u));

        const auto outOfRange = inst.adapter(9999u);
        ARU_EXPECT(!outOfRange.has_value());
        if (!outOfRange.has_value()) {
            ARU_EXPECT_EQ(outOfRange.error().code, base::ErrorCode::OutOfRange);
        }

        const auto bestResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance);
        ARU_EXPECT(bestResult.has_value());
        if (bestResult.has_value()) {
            const gfx::handle::Adapter adapter = bestResult.value();
            ARU_EXPECT(adapter.info().meetsMinimumRequirements());
            ARU_EXPECT(!adapter.info().name.empty());
            std::println(
                "  [info] auto instance api={} validation={} warnings={} bestAdapter='{}' ({})",
                inst.apiVersion().format(),
                inst.isValidationActive(),
                inst.validationWarningCount(),
                adapter.info().name,
                gfx::adapterTypeName(adapter.info().type)
            );
        }

        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
    }

    {
        const gfx::InstanceDesc disabledDesc{
            .validation = gfx::ValidationMode::Disabled
        };
        auto disabledResult = gfx::createInstance(disabledDesc);
        ARU_EXPECT(disabledResult.has_value());
        if (disabledResult.has_value()) {
            gfx::InstanceOwner instOwner = std::move(disabledResult.value());
            gfx::handle::Instance inst{*instOwner};
            ARU_EXPECT(!inst.isValidationActive());
            ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        }
    }

    {
        const gfx::InstanceDesc enabledDesc{
            .validation        = gfx::ValidationMode::Enabled,
            .requireValidation = false
        };
        auto enabledResult = gfx::createInstance(enabledDesc);
        ARU_EXPECT(enabledResult.has_value());
        if (enabledResult.has_value()) {
            gfx::InstanceOwner instOwner = std::move(enabledResult.value());
            gfx::handle::Instance inst{*instOwner};
            ARU_EXPECT(inst.isValidationActive());
            ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
            std::println("  [info] enabled validation warnings={}", inst.validationWarningCount());
        }
    }
}

ARU_TEST("graphics.Instance end-to-end Surface, Adapter, Device, and Queue lifecycle") {
    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    win::ContextOwner ctxOwner = std::move(ctxResult.value());
    win::handle::Context ctx{*ctxOwner};

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsTestHidden",
        .extent = win::WindowExtent{640u, 360u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }

    win::handle::Window window = winResult.value();
    ARU_EXPECT(!window.isVisible());
    ARU_EXPECT(window.nativeSurfaceHandle().isValid());

    // Inner scope guarantees InstanceOwner is destroyed BEFORE ContextOwner.
    {
        const gfx::InstanceDesc instDesc{
            .applicationName         = "ArunimestaGraphicsTests",
            .validation              = gfx::ValidationMode::Auto,
            .requireValidation       = false,
            .enableSurfaceExtensions = true
        };
        auto instResult = gfx::createInstance(instDesc);
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        gfx::InstanceOwner instOwner = std::move(instResult.value());
        gfx::handle::Instance inst{*instOwner};

        const auto invalidSurface = inst.createSurface(win::NativeSurfaceHandle{});
        ARU_EXPECT(!invalidSurface.has_value());
        if (!invalidSurface.has_value()) {
            ARU_EXPECT_EQ(invalidSurface.error().code, base::ErrorCode::InvalidArgument);
        }
        ARU_EXPECT_EQ(inst.surfaceCount(), static_cast<size_t>(0u));

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }

        gfx::handle::Surface surface = surfaceResult.value();
        const uint32_t surfaceId = surface.id();
        ARU_EXPECT(surface.isValid());
        ARU_EXPECT(surfaceId > 0u);
        ARU_EXPECT_EQ(inst.surfaceCount(), static_cast<size_t>(1u));

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        const gfx::handle::Adapter adapter = adapterResult.value();
        ARU_EXPECT(adapter.supportsPresent(surface));

        const gfx::DeviceDesc deviceDesc{
            .adapterIndex                  = adapter.info().adapterIndex,
            .enableApi14IfSupported        = true,
            .requestDedicatedTransferQueue = true,
            .requestDedicatedComputeQueue  = true
        };
        auto deviceResult = inst.createDevice(deviceDesc, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }

        gfx::handle::Device device = deviceResult.value();
        const uint32_t deviceId = device.id();
        ARU_EXPECT(deviceId > 0u);
        ARU_EXPECT_EQ(inst.deviceCount(), static_cast<size_t>(1u));
        ARU_EXPECT(device.activeApiVersion().isAtLeast(1u, 3u));

        const base::Flags<gfx::FeatureFlag> features = device.enabledFeatures();
        ARU_EXPECT(features.has(gfx::FeatureFlag::DynamicRendering));
        ARU_EXPECT(features.has(gfx::FeatureFlag::Synchronization2));
        ARU_EXPECT(features.has(gfx::FeatureFlag::TimelineSemaphore));
        ARU_EXPECT(features.has(gfx::FeatureFlag::BufferDeviceAddress));
        ARU_EXPECT(features.has(gfx::FeatureFlag::DescriptorIndexing));
        ARU_EXPECT(features.has(gfx::FeatureFlag::Swapchain));

        const auto gfxQueueResult = device.graphicsQueue();
        ARU_EXPECT(gfxQueueResult.has_value());
        if (gfxQueueResult.has_value()) {
            const gfx::handle::Queue gfxQueue = gfxQueueResult.value();
            ARU_EXPECT(gfxQueue.isValid());
            const auto waitResult = gfxQueue.waitIdle();
            ARU_EXPECT(waitResult.has_value());
        }

        const auto presentQueueResult = device.presentQueue();
        ARU_EXPECT(presentQueueResult.has_value());
        if (presentQueueResult.has_value()) {
            const gfx::handle::Queue presentQueue = presentQueueResult.value();
            ARU_EXPECT(presentQueue.isValid());
            const auto waitResult = presentQueue.waitIdle();
            ARU_EXPECT(waitResult.has_value());
        }

        const auto deviceWaitResult = device.waitIdle();
        ARU_EXPECT(deviceWaitResult.has_value());

        ARU_EXPECT(inst.destroyDevice(deviceId));
        ARU_EXPECT(!inst.destroyDevice(deviceId));
        ARU_EXPECT(!inst.destroyDevice(0u));
        ARU_EXPECT_EQ(inst.deviceCount(), static_cast<size_t>(0u));

        ARU_EXPECT(inst.destroySurface(surfaceId));
        ARU_EXPECT(!inst.destroySurface(surfaceId));
        ARU_EXPECT(!inst.destroySurface(0u));
        ARU_EXPECT_EQ(inst.surfaceCount(), static_cast<size_t>(0u));

        const gfx::DeviceDesc api13Desc{
            .adapterIndex                  = adapter.info().adapterIndex,
            .enableApi14IfSupported        = false,
            .requestDedicatedTransferQueue = true,
            .requestDedicatedComputeQueue  = true
        };
        auto api13DeviceResult = inst.createDevice(api13Desc, nullptr);
        ARU_EXPECT(api13DeviceResult.has_value());
        if (api13DeviceResult.has_value()) {
            gfx::handle::Device api13Device = api13DeviceResult.value();
            const uint32_t api13DeviceId = api13Device.id();
            ARU_EXPECT(!api13Device.enabledFeatures().has(gfx::FeatureFlag::Api14));
            ARU_EXPECT_EQ(api13Device.activeApiVersion().major, 1u);
            ARU_EXPECT_EQ(api13Device.activeApiVersion().minor, 3u);

            const auto noPresentQueue = api13Device.presentQueue();
            ARU_EXPECT(!noPresentQueue.has_value());
            if (!noPresentQueue.has_value()) {
                ARU_EXPECT_EQ(noPresentQueue.error().code, base::ErrorCode::NotFound);
            }

            const auto api13Wait = api13Device.waitIdle();
            ARU_EXPECT(api13Wait.has_value());
            ARU_EXPECT(inst.destroyDevice(api13DeviceId));
            ARU_EXPECT_EQ(inst.deviceCount(), static_cast<size_t>(0u));
        }

        std::println(
            "  [info] end-to-end validationErrors={} validationWarnings={}",
            inst.validationErrorCount(),
            inst.validationWarningCount()
        );
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
    }
}

ARU_TEST("graphics.Instance repeated full lifecycle cycles") {
    for (int cycle = 0; cycle < 2; ++cycle) {
        auto ctxResult = win::createContext();
        ARU_EXPECT(ctxResult.has_value());
        if (!ctxResult.has_value()) {
            return;
        }

        win::ContextOwner ctxOwner = std::move(ctxResult.value());
        win::handle::Context ctx{*ctxOwner};

        auto winResult = ctx.createWindow(win::WindowDesc{
            .title  = (cycle == 0) ? "ArunimestaCycleOne" : "ArunimestaCycleTwo",
            .extent = win::WindowExtent{320u, 240u},
            .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
        });
        ARU_EXPECT(winResult.has_value());
        if (!winResult.has_value()) {
            return;
        }

        win::handle::Window window = winResult.value();
        ARU_EXPECT(!window.isVisible());
        ARU_EXPECT(window.nativeSurfaceHandle().isValid());

        auto instResult = gfx::createInstance();
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        gfx::InstanceOwner instOwner = std::move(instResult.value());
        gfx::handle::Instance inst{*instOwner};

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            instOwner.reset();
            return;
        }

        gfx::handle::Surface surface = surfaceResult.value();
        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            instOwner.reset();
            return;
        }

        const gfx::DeviceDesc deviceDesc{
            .adapterIndex                  = adapterResult.value().info().adapterIndex,
            .enableApi14IfSupported        = true,
            .requestDedicatedTransferQueue = true,
            .requestDedicatedComputeQueue  = true
        };
        auto deviceResult = inst.createDevice(deviceDesc, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            instOwner.reset();
            return;
        }

        gfx::handle::Device device = deviceResult.value();
        const auto waitResult = device.waitIdle();
        ARU_EXPECT(waitResult.has_value());

        std::println(
            "  [info] lifecycle cycle={} validationErrors={} validationWarnings={}",
            cycle,
            inst.validationErrorCount(),
            inst.validationWarningCount()
        );
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});

        // Explicit reverse teardown: Instance BEFORE Context.
        instOwner.reset();
        ctxOwner.reset();
    }
}

int main() {
    return aru::test::runAllTests();
}
