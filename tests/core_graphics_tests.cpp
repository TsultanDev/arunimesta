#include "test_harness.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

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
static_assert(base::PinnedDataClass<gfx::BinarySemaphore>);
static_assert(base::PinnedDataClass<gfx::TimelineSemaphore>);
static_assert(base::PinnedDataClass<gfx::Swapchain>);
static_assert(base::PinnedDataClass<gfx::CommandBuffer>);
static_assert(base::PinnedDataClass<gfx::CommandPool>);
static_assert(base::PinnedDataClass<gfx::Device>);
static_assert(base::PinnedDataClass<gfx::Instance>);

static_assert(!std::is_polymorphic_v<gfx::Loader>);
static_assert(!std::is_polymorphic_v<gfx::Surface>);
static_assert(!std::is_polymorphic_v<gfx::Adapter>);
static_assert(!std::is_polymorphic_v<gfx::Queue>);
static_assert(!std::is_polymorphic_v<gfx::BinarySemaphore>);
static_assert(!std::is_polymorphic_v<gfx::TimelineSemaphore>);
static_assert(!std::is_polymorphic_v<gfx::Swapchain>);
static_assert(!std::is_polymorphic_v<gfx::CommandBuffer>);
static_assert(!std::is_polymorphic_v<gfx::CommandPool>);
static_assert(!std::is_polymorphic_v<gfx::Device>);
static_assert(!std::is_polymorphic_v<gfx::Instance>);

static_assert(!std::is_polymorphic_v<gfx::handle::Loader>);
static_assert(!std::is_polymorphic_v<gfx::handle::Surface>);
static_assert(!std::is_polymorphic_v<gfx::handle::Adapter>);
static_assert(!std::is_polymorphic_v<gfx::handle::Queue>);
static_assert(!std::is_polymorphic_v<gfx::handle::BinarySemaphore>);
static_assert(!std::is_polymorphic_v<gfx::handle::TimelineSemaphore>);
static_assert(!std::is_polymorphic_v<gfx::handle::Swapchain>);
static_assert(!std::is_polymorphic_v<gfx::handle::CommandBuffer>);
static_assert(!std::is_polymorphic_v<gfx::handle::CommandPool>);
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

ARU_TEST("graphics.Sync") {
    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    win::ContextOwner    ctxOwner = std::move(ctxResult.value());
    win::handle::Context ctx{*ctxOwner};

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsSyncTestHidden",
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
            .applicationName         = "ArunimestaGraphicsSyncTests",
            .validation              = gfx::ValidationMode::Enabled,
            .requireValidation       = false,
            .enableSurfaceExtensions = true
        };
        auto instResult = gfx::createInstance(instDesc);
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        gfx::InstanceOwner    instOwner = std::move(instResult.value());
        gfx::handle::Instance inst{*instOwner};

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        gfx::handle::Surface surface = surfaceResult.value();

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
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
            return;
        }
        gfx::handle::Device device = deviceResult.value();

        // TimelineSemaphore checks
        auto timelineResult = device.createTimelineSemaphore(5u);
        ARU_EXPECT(timelineResult.has_value());
        if (timelineResult.has_value()) {
            gfx::handle::TimelineSemaphore timeline   = timelineResult.value();
            const uint32_t                 timelineId = timeline.id();
            ARU_EXPECT(timeline.isValid());
            ARU_EXPECT(timelineId > 0u);

            const auto initialValue = timeline.value();
            ARU_EXPECT(initialValue.has_value());
            if (initialValue.has_value()) {
                ARU_EXPECT_EQ(initialValue.value(), uint64_t{5u});
            }

            const auto waitInitial = timeline.wait(5u, 0u);
            ARU_EXPECT(waitInitial.has_value());
            if (waitInitial.has_value()) {
                ARU_EXPECT(waitInitial.value());
            }

            const auto waitTimeout = timeline.wait(10u, 1'000'000u);
            ARU_EXPECT(waitTimeout.has_value());
            if (waitTimeout.has_value()) {
                ARU_EXPECT(!waitTimeout.value());
            }

            const auto signalResult = timeline.signal(10u);
            ARU_EXPECT(signalResult.has_value());

            const auto updatedValue = timeline.value();
            ARU_EXPECT(updatedValue.has_value());
            if (updatedValue.has_value()) {
                ARU_EXPECT_EQ(updatedValue.value(), uint64_t{10u});
            }

            const auto waitUpdated = timeline.wait(10u, 0u);
            ARU_EXPECT(waitUpdated.has_value());
            if (waitUpdated.has_value()) {
                ARU_EXPECT(waitUpdated.value());
            }

            ARU_EXPECT(device.destroyTimelineSemaphore(timelineId));
            ARU_EXPECT(!device.destroyTimelineSemaphore(timelineId));
            ARU_EXPECT(!device.destroyTimelineSemaphore(0u));
        }

        // BinarySemaphore checks
        auto binaryResult = device.createBinarySemaphore();
        ARU_EXPECT(binaryResult.has_value());
        if (binaryResult.has_value()) {
            gfx::handle::BinarySemaphore binary   = binaryResult.value();
            const uint32_t               binaryId = binary.id();
            ARU_EXPECT(binary.isValid());
            ARU_EXPECT(binaryId > 0u);

            ARU_EXPECT(device.destroyBinarySemaphore(binaryId));
            ARU_EXPECT(!device.destroyBinarySemaphore(binaryId));
            ARU_EXPECT(!device.destroyBinarySemaphore(0u));
        }

        const auto waitIdleResult = device.waitIdle();
        ARU_EXPECT(waitIdleResult.has_value());

        std::println(
            "  [info] sync validationErrors={} validationWarnings={}",
            inst.validationErrorCount(),
            inst.validationWarningCount()
        );
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("graphics.Command") {
    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    win::ContextOwner    ctxOwner = std::move(ctxResult.value());
    win::handle::Context ctx{*ctxOwner};

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsCommandTestHidden",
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
            .applicationName         = "ArunimestaGraphicsCommandTests",
            .validation              = gfx::ValidationMode::Enabled,
            .requireValidation       = false,
            .enableSurfaceExtensions = true
        };
        auto instResult = gfx::createInstance(instDesc);
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        gfx::InstanceOwner    instOwner = std::move(instResult.value());
        gfx::handle::Instance inst{*instOwner};

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        gfx::handle::Surface surface = surfaceResult.value();

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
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
            return;
        }
        gfx::handle::Device device = deviceResult.value();

        const auto gfxQueueResult = device.graphicsQueue();
        ARU_EXPECT(gfxQueueResult.has_value());

        auto poolResult = device.createCommandPool();
        ARU_EXPECT(poolResult.has_value());
        if (poolResult.has_value()) {
            gfx::handle::CommandPool pool   = poolResult.value();
            const uint32_t           poolId = pool.id();
            ARU_EXPECT(pool.isValid());
            ARU_EXPECT(poolId > 0u);
            ARU_EXPECT_EQ(device.commandPoolCount(), static_cast<size_t>(1u));
            if (gfxQueueResult.has_value()) {
                ARU_EXPECT_EQ(pool.queueFamilyIndex(), gfxQueueResult.value().familyIndex());
            }

            auto cmdResult = pool.allocateCommandBuffer();
            ARU_EXPECT(cmdResult.has_value());
            if (cmdResult.has_value()) {
                gfx::handle::CommandBuffer cmd = cmdResult.value();
                ARU_EXPECT(cmd.isValid());
                ARU_EXPECT_EQ(pool.commandBufferCount(), static_cast<size_t>(1u));

                ARU_EXPECT(cmd.begin().has_value());
                ARU_EXPECT(cmd.end().has_value());
                ARU_EXPECT(cmd.reset().has_value());
            }

            ARU_EXPECT(pool.reset().has_value());

            ARU_EXPECT(device.destroyCommandPool(poolId));
            ARU_EXPECT(!device.destroyCommandPool(poolId));
            ARU_EXPECT(!device.destroyCommandPool(0u));
            ARU_EXPECT_EQ(device.commandPoolCount(), static_cast<size_t>(0u));
        }

        const auto waitIdleResult = device.waitIdle();
        ARU_EXPECT(waitIdleResult.has_value());

        std::println(
            "  [info] command validationErrors={} validationWarnings={}",
            inst.validationErrorCount(),
            inst.validationWarningCount()
        );
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("graphics.Swapchain and Clear Screen loop") {
    constexpr uint32_t maxFramesInFlight = 2u;

    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    win::ContextOwner    ctxOwner = std::move(ctxResult.value());
    win::handle::Context ctx{*ctxOwner};

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsSwapchainTestHidden",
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
            .applicationName         = "ArunimestaGraphicsSwapchainTests",
            .validation              = gfx::ValidationMode::Enabled,
            .requireValidation       = false,
            .enableSurfaceExtensions = true
        };
        auto instResult = gfx::createInstance(instDesc);
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        gfx::InstanceOwner    instOwner = std::move(instResult.value());
        gfx::handle::Instance inst{*instOwner};

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        gfx::handle::Surface surface = surfaceResult.value();

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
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
            return;
        }
        gfx::handle::Device device = deviceResult.value();

        auto gfxQueueResult     = device.graphicsQueue();
        auto presentQueueResult = device.presentQueue();
        ARU_EXPECT(gfxQueueResult.has_value());
        ARU_EXPECT(presentQueueResult.has_value());
        if (!gfxQueueResult.has_value() || !presentQueueResult.has_value()) {
            return;
        }
        gfx::handle::Queue graphicsQueue = gfxQueueResult.value();
        gfx::handle::Queue presentQueue  = presentQueueResult.value();

        gfx::SwapchainDesc swapchainDesc{
            .desiredExtent        = gfx::Extent2D{640u, 360u},
            .preferredPresentMode = gfx::PresentMode::Fifo
        };
        auto swapchainResult = device.createSwapchain(surface, swapchainDesc);
        ARU_EXPECT(swapchainResult.has_value());
        if (!swapchainResult.has_value()) {
            return;
        }
        gfx::handle::Swapchain swapchain   = swapchainResult.value();
        const uint32_t         swapchainId = swapchain.id();

        ARU_EXPECT(swapchain.isValid());
        ARU_EXPECT(swapchainId > 0u);
        ARU_EXPECT_EQ(device.swapchainCount(), static_cast<size_t>(1u));
        ARU_EXPECT_EQ(swapchain.extent(), (gfx::Extent2D{640u, 360u}));
        ARU_EXPECT(swapchain.imageCount() >= 2u);
        ARU_EXPECT_EQ(swapchain.presentMode(), gfx::PresentMode::Fifo);

        const auto validRenderFinished = swapchain.renderFinishedSemaphore(0u);
        ARU_EXPECT(validRenderFinished.has_value());
        if (validRenderFinished.has_value()) {
            ARU_EXPECT(validRenderFinished.value().isValid());
        }

        const auto oobRenderFinished = swapchain.renderFinishedSemaphore(swapchain.imageCount());
        ARU_EXPECT(!oobRenderFinished.has_value());
        if (!oobRenderFinished.has_value()) {
            ARU_EXPECT_EQ(oobRenderFinished.error().code, base::ErrorCode::OutOfRange);
        }

        // Zero extent recreate must fail with InvalidArgument and preserve old swapchain.
        const auto zeroRecreate = swapchain.recreate(gfx::SwapchainDesc{
            .desiredExtent = gfx::Extent2D{0u, 0u}
        });
        ARU_EXPECT(!zeroRecreate.has_value());
        if (!zeroRecreate.has_value()) {
            ARU_EXPECT_EQ(zeroRecreate.error().code, base::ErrorCode::InvalidArgument);
        }
        ARU_EXPECT(swapchain.isValid());
        ARU_EXPECT_EQ(swapchain.extent(), (gfx::Extent2D{640u, 360u}));

        // 2 frames-in-flight resources
        auto timelineResult = device.createTimelineSemaphore(0u);
        ARU_EXPECT(timelineResult.has_value());
        if (!timelineResult.has_value()) {
            return;
        }
        gfx::handle::TimelineSemaphore frameTimeline = timelineResult.value();

        std::vector<gfx::handle::CommandPool>     commandPools{};
        std::vector<gfx::handle::CommandBuffer>   commandBuffers{};
        std::vector<gfx::handle::BinarySemaphore> acquireSemaphores{};
        commandPools.reserve(maxFramesInFlight);
        commandBuffers.reserve(maxFramesInFlight);
        acquireSemaphores.reserve(maxFramesInFlight);

        for (uint32_t i = 0u; i < maxFramesInFlight; ++i) {
            auto poolResult = device.createCommandPool();
            ARU_EXPECT(poolResult.has_value());
            if (!poolResult.has_value()) {
                return;
            }
            commandPools.push_back(poolResult.value());

            auto cmdResult = commandPools.back().allocateCommandBuffer();
            ARU_EXPECT(cmdResult.has_value());
            if (!cmdResult.has_value()) {
                return;
            }
            commandBuffers.push_back(cmdResult.value());

            auto semResult = device.createBinarySemaphore();
            ARU_EXPECT(semResult.has_value());
            if (!semResult.has_value()) {
                return;
            }
            acquireSemaphores.push_back(semResult.value());
        }

        std::array<uint64_t, maxFramesInFlight> slotTimelineValues{0u, 0u};
        uint64_t                                nextTimelineValue = 1u;
        uint32_t                                slot              = 0u;

        const auto renderFrames = [&](uint32_t count) -> bool {
            uint32_t completed = 0u;
            uint32_t retries   = 0u;
            while (completed < count) {
                ctx.pollEvents();

                if (slotTimelineValues[slot] > 0u) {
                    const auto waitResult = frameTimeline.wait(slotTimelineValues[slot]);
                    ARU_EXPECT(waitResult.has_value());
                    if (!waitResult.has_value() || !waitResult.value()) {
                        return false;
                    }
                }

                auto acquireResult = swapchain.acquireNextImage(acquireSemaphores[slot]);
                ARU_EXPECT(acquireResult.has_value());
                if (!acquireResult.has_value()) {
                    return false;
                }

                const gfx::AcquiredImage acquired = acquireResult.value();
                if (acquired.status == gfx::SwapchainStatus::OutOfDate) {
                    if (++retries > 4u) {
                        ARU_EXPECT(false);
                        return false;
                    }
                    const auto recResult = swapchain.recreate(swapchainDesc);
                    ARU_EXPECT(recResult.has_value());
                    if (!recResult.has_value()) {
                        return false;
                    }
                    continue;
                }

                auto renderFinishedResult = swapchain.renderFinishedSemaphore(acquired.imageIndex);
                ARU_EXPECT(renderFinishedResult.has_value());
                if (!renderFinishedResult.has_value()) {
                    return false;
                }
                gfx::handle::BinarySemaphore renderFinished = renderFinishedResult.value();

                const auto poolReset = commandPools[slot].reset();
                ARU_EXPECT(poolReset.has_value());
                if (!poolReset.has_value()) {
                    return false;
                }

                const gfx::handle::CommandBuffer& cmd = commandBuffers[slot];
                ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
                ARU_EXPECT(cmd.transitionSwapchainImage(swapchain, acquired.imageIndex, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());

                const float                  phase = static_cast<float>(nextTimelineValue) * 0.15f;
                const gfx::ColorAttachmentDesc colorAttachment{
                    .loadOp     = gfx::LoadOp::Clear,
                    .storeOp    = gfx::StoreOp::Store,
                    .clearColor = gfx::ClearColor{
                        .r = 0.1f + 0.05f * phase,
                        .g = 0.2f,
                        .b = 0.35f,
                        .a = 1.0f
                    }
                };
                ARU_EXPECT(cmd.beginSwapchainRendering(swapchain, acquired.imageIndex, colorAttachment).has_value());
                cmd.endRendering();
                ARU_EXPECT(cmd.transitionSwapchainImage(swapchain, acquired.imageIndex, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc).has_value());
                ARU_EXPECT(cmd.end().has_value());

                const uint64_t                                 signalValue = nextTimelineValue;
                const std::array<gfx::handle::CommandBuffer, 1> cmdSpan{cmd};
                const std::array<gfx::BinarySemaphoreOp, 1>     waitBinary{
                    gfx::BinarySemaphoreOp{
                        .semaphore = acquireSemaphores[slot],
                        .stage     = gfx::PipelineStageFlag::ColorAttachmentOutput
                    }
                };
                const std::array<gfx::BinarySemaphoreOp, 1> signalBinary{
                    gfx::BinarySemaphoreOp{
                        .semaphore = renderFinished,
                        .stage     = gfx::PipelineStageFlag::AllCommands
                    }
                };
                const std::array<gfx::TimelineSemaphoreOp, 1> signalTimeline{
                    gfx::TimelineSemaphoreOp{
                        .semaphore = frameTimeline,
                        .value     = signalValue,
                        .stage     = gfx::PipelineStageFlag::AllCommands
                    }
                };

                const gfx::QueueSubmitDesc submitDesc{
                    .commandBuffers           = std::span{cmdSpan},
                    .waitBinarySemaphores     = std::span{waitBinary},
                    .signalBinarySemaphores   = std::span{signalBinary},
                    .signalTimelineSemaphores = std::span{signalTimeline}
                };
                const auto submitResult = graphicsQueue.submit(submitDesc);
                ARU_EXPECT(submitResult.has_value());
                if (!submitResult.has_value()) {
                    return false;
                }

                const std::array<gfx::handle::BinarySemaphore, 1> presentWaits{renderFinished};
                const gfx::QueuePresentDesc                       presentDesc{
                    .swapchain      = &swapchain,
                    .imageIndex     = acquired.imageIndex,
                    .waitSemaphores = std::span{presentWaits}
                };
                const auto presentResult = presentQueue.present(presentDesc);
                ARU_EXPECT(presentResult.has_value());
                if (!presentResult.has_value()) {
                    return false;
                }

                slotTimelineValues[slot] = signalValue;
                ++nextTimelineValue;
                slot = (slot + 1u) % maxFramesInFlight;
                ++completed;
                retries = 0u;

                if (acquired.status == gfx::SwapchainStatus::Suboptimal || presentResult.value() == gfx::SwapchainStatus::OutOfDate || presentResult.value() == gfx::SwapchainStatus::Suboptimal) {
                    const auto recResult = swapchain.recreate(swapchainDesc);
                    ARU_EXPECT(recResult.has_value());
                    if (!recResult.has_value()) {
                        return false;
                    }
                }
            }
            return true;
        };

        ARU_EXPECT(renderFrames(4u));

        swapchainDesc.desiredExtent = gfx::Extent2D{800u, 450u};
        const auto validRecreate    = swapchain.recreate(swapchainDesc);
        ARU_EXPECT(validRecreate.has_value());
        const gfx::Extent2D recreatedExtent = swapchain.extent();
        ARU_EXPECT(swapchain.isValid());
        ARU_EXPECT(recreatedExtent.width > 0u);
        ARU_EXPECT(recreatedExtent.height > 0u);
        ARU_EXPECT(swapchain.imageCount() >= 2u);

        ARU_EXPECT(renderFrames(2u));

        const auto waitIdleResult = device.waitIdle();
        ARU_EXPECT(waitIdleResult.has_value());

        // Present error-path checks
        const auto nullSwapchainPresent = presentQueue.present(gfx::QueuePresentDesc{
            .swapchain  = nullptr,
            .imageIndex = 0u
        });
        ARU_EXPECT(!nullSwapchainPresent.has_value());
        if (!nullSwapchainPresent.has_value()) {
            ARU_EXPECT_EQ(nullSwapchainPresent.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto oobImagePresent = presentQueue.present(gfx::QueuePresentDesc{
            .swapchain  = &swapchain,
            .imageIndex = swapchain.imageCount()
        });
        ARU_EXPECT(!oobImagePresent.has_value());
        if (!oobImagePresent.has_value()) {
            const base::ErrorCode errCode = oobImagePresent.error().code;
            ARU_EXPECT(errCode == base::ErrorCode::OutOfRange || errCode == base::ErrorCode::InvalidArgument);
        }

        ARU_EXPECT(device.destroySwapchain(swapchainId));
        ARU_EXPECT(!device.destroySwapchain(swapchainId));
        ARU_EXPECT(!device.destroySwapchain(0u));
        ARU_EXPECT_EQ(device.swapchainCount(), static_cast<size_t>(0u));

        std::println(
            "  [info] swapchain frames={} recreatedExtent={}x{} validationErrors={} validationWarnings={}",
            nextTimelineValue - 1u,
            recreatedExtent.width,
            recreatedExtent.height,
            inst.validationErrorCount(),
            inst.validationWarningCount()
        );
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

int main() {
    return aru::test::runAllTests();
}
