#include "test_harness.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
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

    struct alignas(16) TriangleVertex {
        float position[4];
        float color[4];
    };
    static_assert(sizeof(TriangleVertex) == 32u);

    struct TrianglePushConstants {
        uint64_t vertexBufferAddress{0u};
        float    time{0.0f};
        float    aspectRatio{1.0f};
    };
    static_assert(sizeof(TrianglePushConstants) == 16u);

    [[nodiscard]] std::vector<uint32_t> readSpirvFile(std::string_view path) {
        std::ifstream file{std::string{path}, std::ios::binary | std::ios::ate};
        if (!file.is_open()) {
            return {};
        }

        const std::streampos endPos = file.tellg();
        if (endPos <= 0) {
            return {};
        }

        const auto fileSize = static_cast<size_t>(endPos);
        if ((fileSize % sizeof(uint32_t)) != 0u) {
            return {};
        }

        std::vector<uint32_t> words(fileSize / sizeof(uint32_t));
        file.seekg(0, std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(words.data()), static_cast<std::streamsize>(fileSize))) {
            return {};
        }

        return words;
    }

    [[nodiscard]] std::vector<uint32_t> loadTriangleSpirv() {
#if defined(ARU_SHADERS_DIR)
        std::vector<uint32_t> words = readSpirvFile(ARU_SHADERS_DIR "/triangle.spv");
        if (!words.empty()) {
            return words;
        }
#endif
        return readSpirvFile("shaders/triangle.spv");
    }

    [[nodiscard]] std::vector<uint32_t> loadUiSpirv() {
#if defined(ARU_SHADERS_DIR)
        std::vector<uint32_t> words = readSpirvFile(ARU_SHADERS_DIR "/ui.spv");
        if (!words.empty()) {
            return words;
        }
#endif
        return readSpirvFile("shaders/ui.spv");
    }

    [[nodiscard]] std::vector<uint32_t> loadShadow3dSpirv() {
#if defined(ARU_SHADERS_DIR)
        auto words = readSpirvFile(ARU_SHADERS_DIR "/shadow3d.spv");
        if (!words.empty()) {
            return words;
        }
#endif
        return readSpirvFile("shaders/shadow3d.spv");
    }

    struct alignas(16) GpuUiPrimitive {
        float    bounds[4]{};
        float    clipRect[4]{};
        float    color[4]{};
        float    p0p1[4]{};
        float    p2p3[4]{};
        uint32_t kind{0u};
        uint32_t textureIndex{0u};
        float    cornerRadius{0.0f};
        float    thickness{1.0f};
    };
    static_assert(sizeof(GpuUiPrimitive) == 96u);

    struct alignas(16) UiPushConstants {
        uint64_t primitivesAddress{0u};
        float    viewportWidth{0.0f};
        float    viewportHeight{0.0f};
        uint32_t outputIsSrgb{0u};
        uint32_t pad0{0u};
        uint32_t pad1{0u};
        uint32_t pad2{0u};
    };
    static_assert(sizeof(UiPushConstants) == 32u);
}

static_assert(base::PinnedObject<gfx::Loader>);
static_assert(base::PinnedObject<gfx::Surface>);
static_assert(base::PinnedObject<gfx::Adapter>);
static_assert(base::PinnedObject<gfx::Queue>);
static_assert(base::PinnedObject<gfx::BinarySemaphore>);
static_assert(base::PinnedObject<gfx::TimelineSemaphore>);
static_assert(base::PinnedObject<gfx::Swapchain>);
static_assert(base::PinnedObject<gfx::CommandBuffer>);
static_assert(base::PinnedObject<gfx::CommandPool>);
static_assert(base::PinnedObject<gfx::Device>);
static_assert(base::PinnedObject<gfx::Instance>);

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

static_assert(!std::is_polymorphic_v<gfx::BufferHandle>);
static_assert(!std::is_polymorphic_v<gfx::BufferDesc>);
static_assert(!std::is_polymorphic_v<gfx::BufferInfo>);
static_assert(!std::is_polymorphic_v<gfx::BufferCopyRegion>);
static_assert(!std::is_polymorphic_v<gfx::MemoryStats>);
static_assert(!gfx::BufferHandle{}.isValid());

static_assert(!std::is_polymorphic_v<gfx::ShaderHandle>);
static_assert(!std::is_polymorphic_v<gfx::ShaderDesc>);
static_assert(!std::is_polymorphic_v<gfx::ShaderStageDesc>);
static_assert(!std::is_polymorphic_v<gfx::PipelineHandle>);
static_assert(!std::is_polymorphic_v<gfx::PushConstantRange>);
static_assert(!std::is_polymorphic_v<gfx::GraphicsPipelineDesc>);
static_assert(!std::is_polymorphic_v<gfx::Viewport>);
static_assert(!std::is_polymorphic_v<gfx::Rect2D>);
static_assert(!gfx::ShaderHandle{}.isValid());
static_assert(!gfx::PipelineHandle{}.isValid());

static_assert(!std::is_polymorphic_v<gfx::ImageHandle>);
static_assert(!std::is_polymorphic_v<gfx::SamplerHandle>);
static_assert(!std::is_polymorphic_v<gfx::ImageDesc>);
static_assert(!std::is_polymorphic_v<gfx::ImageInfo>);
static_assert(!std::is_polymorphic_v<gfx::SamplerDesc>);
static_assert(!gfx::ImageHandle{}.isValid());
static_assert(!gfx::SamplerHandle{}.isValid());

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
    auto loader_result = gfx::createLoader();
    ARU_EXPECT(loader_result.has_value());
    if (loader_result.has_value()) {
        auto  loader_owner = std::move(loader_result.value());
        auto& loader       = *loader_owner;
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

        auto  inst_owner = std::move(autoResult.value());
        auto& inst       = *inst_owner;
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
            const gfx::Adapter& adapter = bestResult.value().get();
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
            auto  inst_owner = std::move(disabledResult.value());
            auto& inst       = *inst_owner;
            ARU_EXPECT(!inst.isValidationActive());
            ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        }
    }

    {
        const gfx::InstanceDesc enabledDesc{
            .validation         = gfx::ValidationMode::Enabled,
            .require_validation = false
        };
        auto enabledResult = gfx::createInstance(enabledDesc);
        ARU_EXPECT(enabledResult.has_value());
        if (enabledResult.has_value()) {
            auto  inst_owner = std::move(enabledResult.value());
            auto& inst       = *inst_owner;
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

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsTestHidden",
        .extent = win::WindowExtent{640u, 360u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }

    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;
    ARU_EXPECT(!window.isVisible());
    ARU_EXPECT(window.nativeSurfaceHandle().isValid());

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        const auto inst_desc = gfx::InstanceDesc{
            .application_name          = "ArunimestaGraphicsTests",
            .validation                = gfx::ValidationMode::Auto,
            .require_validation        = false,
            .enable_surface_extensions = true
        };
        auto inst_result = gfx::createInstance(inst_desc);
        ARU_EXPECT(inst_result.has_value());
        if (!inst_result.has_value()) {
            return;
        }

        auto  inst_owner = std::move(inst_result.value());
        auto& inst       = *inst_owner;

        const auto invalid_surface = inst.createSurface(win::NativeSurfaceHandle{});
        ARU_EXPECT(!invalid_surface.has_value());
        if (!invalid_surface.has_value()) {
            ARU_EXPECT_EQ(invalid_surface.error().code, base::ErrorCode::InvalidArgument);
        }
        ARU_EXPECT_EQ(inst.surfaceCount(), static_cast<size_t>(0u));

        auto surface_result = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surface_result.has_value());
        if (!surface_result.has_value()) {
            return;
        }

        auto           surface_owner = std::move(surface_result.value());
        auto&          surface       = *surface_owner;
        const auto     surface_id    = surface.id();
        ARU_EXPECT(surface.isValid());
        ARU_EXPECT(surface_id > 0u);
        ARU_EXPECT_EQ(inst.surfaceCount(), static_cast<size_t>(1u));

        const auto adapter_result = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapter_result.has_value());
        if (!adapter_result.has_value()) {
            return;
        }

        const gfx::Adapter& adapter = adapter_result.value().get();
        ARU_EXPECT(adapter.supportsPresent(surface));

        const auto device_desc = gfx::DeviceDesc{
            .adapter_index                    = adapter.info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        };
        auto device_result = inst.createDevice(device_desc, &surface);
        ARU_EXPECT(device_result.has_value());
        if (!device_result.has_value()) {
            return;
        }

        auto       device_owner = std::move(device_result.value());
        auto&      device       = *device_owner;
        const auto device_id    = device.id();
        ARU_EXPECT(device_id > 0u);
        ARU_EXPECT_EQ(inst.deviceCount(), static_cast<size_t>(1u));
        ARU_EXPECT(device.activeApiVersion().isAtLeast(1u, 3u));

        const auto features = device.enabledFeatures();
        ARU_EXPECT(features.has(gfx::FeatureFlag::DynamicRendering));
        ARU_EXPECT(features.has(gfx::FeatureFlag::Synchronization2));
        ARU_EXPECT(features.has(gfx::FeatureFlag::TimelineSemaphore));
        ARU_EXPECT(features.has(gfx::FeatureFlag::BufferDeviceAddress));
        ARU_EXPECT(features.has(gfx::FeatureFlag::DescriptorIndexing));
        ARU_EXPECT(features.has(gfx::FeatureFlag::Swapchain));

        const auto gfx_queue_result = device.graphicsQueue();
        ARU_EXPECT(gfx_queue_result.has_value());
        if (gfx_queue_result.has_value()) {
            const gfx::Queue& gfx_queue   = gfx_queue_result.value().get();
            ARU_EXPECT(gfx_queue.isValid());
            const auto wait_result = gfx_queue.waitIdle();
            ARU_EXPECT(wait_result.has_value());
        }

        const auto present_queue_result = device.presentQueue();
        ARU_EXPECT(present_queue_result.has_value());
        if (present_queue_result.has_value()) {
            const gfx::Queue& present_queue = present_queue_result.value().get();
            ARU_EXPECT(present_queue.isValid());
            const auto wait_result = present_queue.waitIdle();
            ARU_EXPECT(wait_result.has_value());
        }

        const auto device_wait_result = device.waitIdle();
        ARU_EXPECT(device_wait_result.has_value());

        device_owner.reset();
        ARU_EXPECT_EQ(inst.deviceCount(), static_cast<size_t>(0u));

        surface_owner.reset();
        ARU_EXPECT_EQ(inst.surfaceCount(), static_cast<size_t>(0u));

        const auto api13_desc = gfx::DeviceDesc{
            .adapter_index                    = adapter.info().adapter_index,
            .enable_api_14_if_supported       = false,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        };
        auto api13_device_result = inst.createDevice(api13_desc, nullptr);
        ARU_EXPECT(api13_device_result.has_value());
        if (api13_device_result.has_value()) {
            auto  api13_device_owner = std::move(api13_device_result.value());
            auto& api13_device       = *api13_device_owner;
            ARU_EXPECT(!api13_device.enabledFeatures().has(gfx::FeatureFlag::Api14));
            ARU_EXPECT_EQ(api13_device.activeApiVersion().major, 1u);
            ARU_EXPECT_EQ(api13_device.activeApiVersion().minor, 3u);

            const auto no_present_queue = api13_device.presentQueue();
            ARU_EXPECT(!no_present_queue.has_value());
            if (!no_present_queue.has_value()) {
                ARU_EXPECT_EQ(no_present_queue.error().code, base::ErrorCode::NotFound);
            }

            const auto api13_wait = api13_device.waitIdle();
            ARU_EXPECT(api13_wait.has_value());
            api13_device_owner.reset();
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

        auto  ctx_owner = std::move(ctxResult.value());
        auto& ctx       = *ctx_owner;

        auto winResult = ctx.createWindow(win::WindowDesc{
            .title  = (cycle == 0) ? "ArunimestaCycleOne" : "ArunimestaCycleTwo",
            .extent = win::WindowExtent{320u, 240u},
            .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
        });
        ARU_EXPECT(winResult.has_value());
        if (!winResult.has_value()) {
            return;
        }

        auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;
        ARU_EXPECT(!window.isVisible());
        ARU_EXPECT(window.nativeSurfaceHandle().isValid());

        auto instResult = gfx::createInstance();
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            inst_owner.reset();
            return;
        }

        auto       surface_owner = std::move(surfaceResult.value());
        auto&      surface       = *surface_owner;
        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            surface_owner.reset();
            inst_owner.reset();
            return;
        }

        const auto deviceDesc = gfx::DeviceDesc{
            .adapter_index                    = adapterResult.value().get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        };
        auto deviceResult = inst.createDevice(deviceDesc, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            surface_owner.reset();
            inst_owner.reset();
            return;
        }

        auto       device_owner = std::move(deviceResult.value());
        auto&      device       = *device_owner;
        const auto waitResult   = device.waitIdle();
        ARU_EXPECT(waitResult.has_value());

        std::println(
            "  [info] lifecycle cycle={} validationErrors={} validationWarnings={}",
            cycle,
            inst.validationErrorCount(),
            inst.validationWarningCount()
        );
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});

        // Explicit reverse teardown: Device -> Surface -> Instance -> Window -> Context.
        device_owner.reset();
        surface_owner.reset();
        inst_owner.reset();
        win_owner.reset();
        ctx_owner.reset();
    }
}

ARU_TEST("graphics.Sync") {
    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsSyncTestHidden",
        .extent = win::WindowExtent{640u, 360u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }

    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;
    ARU_EXPECT(!window.isVisible());
    ARU_EXPECT(window.nativeSurfaceHandle().isValid());

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        const gfx::InstanceDesc instDesc{
            .application_name          = "ArunimestaGraphicsSyncTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        };
        auto instResult = gfx::createInstance(instDesc);
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surfaceResult.value());
        auto& surface       = *surface_owner;

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        const gfx::DeviceDesc deviceDesc{
            .adapter_index                    = adapterResult.value().get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        };
        auto deviceResult = inst.createDevice(deviceDesc, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        auto  device_owner = std::move(deviceResult.value());
        auto& device       = *device_owner;

        // TimelineSemaphore checks
        auto timelineResult = device.createTimelineSemaphore(5u);
        ARU_EXPECT(timelineResult.has_value());
        if (timelineResult.has_value()) {
            auto           timeline_owner = std::move(timelineResult.value());
            auto&          timeline       = *timeline_owner;
            const uint32_t timelineId     = timeline.id();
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

            timeline_owner.reset();
        }

        // BinarySemaphore checks
        auto binaryResult = device.createBinarySemaphore();
        ARU_EXPECT(binaryResult.has_value());
        if (binaryResult.has_value()) {
            auto           binary_owner = std::move(binaryResult.value());
            auto&          binary       = *binary_owner;
            const uint32_t binaryId     = binary.id();
            ARU_EXPECT(binary.isValid());
            ARU_EXPECT(binaryId > 0u);

            binary_owner.reset();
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

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsCommandTestHidden",
        .extent = win::WindowExtent{640u, 360u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }

    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;
    ARU_EXPECT(!window.isVisible());
    ARU_EXPECT(window.nativeSurfaceHandle().isValid());

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        const gfx::InstanceDesc instDesc{
            .application_name          = "ArunimestaGraphicsCommandTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        };
        auto instResult = gfx::createInstance(instDesc);
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surfaceResult.value());
        auto& surface       = *surface_owner;

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        const gfx::DeviceDesc deviceDesc{
            .adapter_index                    = adapterResult.value().get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        };
        auto deviceResult = inst.createDevice(deviceDesc, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        auto  device_owner = std::move(deviceResult.value());
        auto& device       = *device_owner;

        const auto gfxQueueResult = device.graphicsQueue();
        ARU_EXPECT(gfxQueueResult.has_value());

        auto poolResult = device.createCommandPool();
        ARU_EXPECT(poolResult.has_value());
        if (poolResult.has_value()) {
            auto           pool_owner = std::move(poolResult.value());
            auto&          pool       = *pool_owner;
            const uint32_t poolId     = pool.id();
            ARU_EXPECT(pool.isValid());
            ARU_EXPECT(poolId > 0u);
            ARU_EXPECT_EQ(device.commandPoolCount(), static_cast<size_t>(1u));
            if (gfxQueueResult.has_value()) {
                ARU_EXPECT_EQ(pool.queueFamilyIndex(), gfxQueueResult.value().get().familyIndex());
            }

            auto cmdResult = pool.allocateCommandBuffer();
            ARU_EXPECT(cmdResult.has_value());
            if (cmdResult.has_value()) {
                auto  cmd_owner = std::move(cmdResult.value());
                auto& cmd       = *cmd_owner;
                ARU_EXPECT(cmd.isValid());
                ARU_EXPECT_EQ(pool.commandBufferCount(), static_cast<size_t>(1u));

                ARU_EXPECT(cmd.begin().has_value());
                ARU_EXPECT(cmd.end().has_value());
                ARU_EXPECT(cmd.reset().has_value());
                cmd_owner.reset();
                ARU_EXPECT_EQ(pool.commandBufferCount(), static_cast<size_t>(0u));
            }

            ARU_EXPECT(pool.reset().has_value());

            pool_owner.reset();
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

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsSwapchainTestHidden",
        .extent = win::WindowExtent{640u, 360u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }

    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;
    ARU_EXPECT(!window.isVisible());
    ARU_EXPECT(window.nativeSurfaceHandle().isValid());

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        const gfx::InstanceDesc instDesc{
            .application_name          = "ArunimestaGraphicsSwapchainTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        };
        auto instResult = gfx::createInstance(instDesc);
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surfaceResult.value());
        auto& surface       = *surface_owner;

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        const gfx::DeviceDesc deviceDesc{
            .adapter_index                    = adapterResult.value().get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        };
        auto deviceResult = inst.createDevice(deviceDesc, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        auto  device_owner = std::move(deviceResult.value());
        auto& device       = *device_owner;

        auto gfxQueueResult     = device.graphicsQueue();
        auto presentQueueResult = device.presentQueue();
        ARU_EXPECT(gfxQueueResult.has_value());
        ARU_EXPECT(presentQueueResult.has_value());
        if (!gfxQueueResult.has_value() || !presentQueueResult.has_value()) {
            return;
        }
        const gfx::Queue& graphicsQueue = gfxQueueResult.value().get();
        const gfx::Queue& presentQueue  = presentQueueResult.value().get();

        gfx::SwapchainDesc swapchainDesc{
            .desired_extent         = gfx::Extent2D{640u, 360u},
            .preferred_present_mode = gfx::PresentMode::Fifo
        };
        auto swapchainResult = device.createSwapchain(surface, swapchainDesc);
        ARU_EXPECT(swapchainResult.has_value());
        if (!swapchainResult.has_value()) {
            return;
        }
        auto           swapchain_owner = std::move(swapchainResult.value());
        auto&          swapchain       = *swapchain_owner;
        const uint32_t swapchainId     = swapchain.id();

        ARU_EXPECT(swapchain.isValid());
        ARU_EXPECT(swapchainId > 0u);
        ARU_EXPECT_EQ(device.swapchainCount(), static_cast<size_t>(1u));
        ARU_EXPECT_EQ(swapchain.extent(), (gfx::Extent2D{640u, 360u}));
        ARU_EXPECT(swapchain.imageCount() >= 2u);
        ARU_EXPECT_EQ(swapchain.presentMode(), gfx::PresentMode::Fifo);

        const auto validRenderFinished = swapchain.renderFinishedSemaphore(0u);
        ARU_EXPECT(validRenderFinished.has_value());
        if (validRenderFinished.has_value()) {
            ARU_EXPECT(validRenderFinished.value().get().isValid());
        }

        const auto oobRenderFinished = swapchain.renderFinishedSemaphore(swapchain.imageCount());
        ARU_EXPECT(!oobRenderFinished.has_value());
        if (!oobRenderFinished.has_value()) {
            ARU_EXPECT_EQ(oobRenderFinished.error().code, base::ErrorCode::OutOfRange);
        }

        // Zero extent recreate must fail with InvalidArgument and preserve old swapchain.
        const auto zeroRecreate = swapchain.recreate(gfx::SwapchainDesc{
            .desired_extent = gfx::Extent2D{0u, 0u}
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
        auto  timeline_owner = std::move(timelineResult.value());
        auto& frameTimeline  = *timeline_owner;

        std::vector<gfx::CommandPoolHandle>     commandPools{};
        std::vector<gfx::CommandBufferHandle>   commandBuffers{};
        std::vector<gfx::BinarySemaphoreHandle> acquireSemaphores{};
        commandPools.reserve(maxFramesInFlight);
        commandBuffers.reserve(maxFramesInFlight);
        acquireSemaphores.reserve(maxFramesInFlight);

        for (uint32_t i = 0u; i < maxFramesInFlight; ++i) {
            auto poolResult = device.createCommandPool();
            ARU_EXPECT(poolResult.has_value());
            if (!poolResult.has_value()) {
                return;
            }
            commandPools.push_back(std::move(poolResult.value()));

            auto cmdResult = commandPools.back()->allocateCommandBuffer();
            ARU_EXPECT(cmdResult.has_value());
            if (!cmdResult.has_value()) {
                return;
            }
            commandBuffers.push_back(std::move(cmdResult.value()));

            auto semResult = device.createBinarySemaphore();
            ARU_EXPECT(semResult.has_value());
            if (!semResult.has_value()) {
                return;
            }
            acquireSemaphores.push_back(std::move(semResult.value()));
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

                auto acquireResult = swapchain.acquireNextImage(*acquireSemaphores[slot]);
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

                auto renderFinishedResult = swapchain.renderFinishedSemaphore(acquired.image_index);
                ARU_EXPECT(renderFinishedResult.has_value());
                if (!renderFinishedResult.has_value()) {
                    return false;
                }
                const gfx::BinarySemaphore& renderFinished = renderFinishedResult.value().get();

                const auto poolReset = commandPools[slot]->reset();
                ARU_EXPECT(poolReset.has_value());
                if (!poolReset.has_value()) {
                    return false;
                }

                const gfx::CommandBuffer& cmd = *commandBuffers[slot];
                ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
                ARU_EXPECT(cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());

                const float                    phase = static_cast<float>(nextTimelineValue) * 0.15f;
                const gfx::ColorAttachmentDesc colorAttachment{
                    .load_op     = gfx::LoadOp::Clear,
                    .store_op    = gfx::StoreOp::Store,
                    .clear_color = gfx::ClearColor{
                        .r = 0.1f + 0.05f * phase,
                        .g = 0.2f,
                        .b = 0.35f,
                        .a = 1.0f
                    }
                };
                ARU_EXPECT(cmd.beginSwapchainRendering(swapchain, acquired.image_index, colorAttachment).has_value());
                cmd.endRendering();
                ARU_EXPECT(cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc).has_value());
                ARU_EXPECT(cmd.end().has_value());

                const uint64_t                                 signalValue = nextTimelineValue;
                const std::array<const gfx::CommandBuffer*, 1> cmdSpan{&cmd};
                const std::array<gfx::BinarySemaphoreOp, 1>    waitBinary{
                    gfx::BinarySemaphoreOp{
                        .semaphore = acquireSemaphores[slot].get(),
                        .stage     = gfx::PipelineStageFlag::ColorAttachmentOutput
                    }
                };
                const std::array<gfx::BinarySemaphoreOp, 1> signalBinary{
                    gfx::BinarySemaphoreOp{
                        .semaphore = &renderFinished,
                        .stage     = gfx::PipelineStageFlag::AllCommands
                    }
                };
                const std::array<gfx::TimelineSemaphoreOp, 1> signalTimeline{
                    gfx::TimelineSemaphoreOp{
                        .semaphore = &frameTimeline,
                        .value     = signalValue,
                        .stage     = gfx::PipelineStageFlag::AllCommands
                    }
                };

                const gfx::QueueSubmitDesc submitDesc{
                    .command_buffers            = std::span{cmdSpan},
                    .wait_binary_semaphores     = std::span{waitBinary},
                    .signal_binary_semaphores   = std::span{signalBinary},
                    .signal_timeline_semaphores = std::span{signalTimeline}
                };
                const auto submitResult = graphicsQueue.submit(submitDesc);
                ARU_EXPECT(submitResult.has_value());
                if (!submitResult.has_value()) {
                    return false;
                }

                const std::array<const gfx::BinarySemaphore*, 1> presentWaits{&renderFinished};
                const gfx::QueuePresentDesc                      presentDesc{
                    .swapchain       = &swapchain,
                    .image_index     = acquired.image_index,
                    .wait_semaphores = std::span{presentWaits}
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

        swapchainDesc.desired_extent = gfx::Extent2D{800u, 450u};
        const auto validRecreate     = swapchain.recreate(swapchainDesc);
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
            .swapchain   = nullptr,
            .image_index = 0u
        });
        ARU_EXPECT(!nullSwapchainPresent.has_value());
        if (!nullSwapchainPresent.has_value()) {
            ARU_EXPECT_EQ(nullSwapchainPresent.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto oobImagePresent = presentQueue.present(gfx::QueuePresentDesc{
            .swapchain   = &swapchain,
            .image_index = swapchain.imageCount()
        });
        ARU_EXPECT(!oobImagePresent.has_value());
        if (!oobImagePresent.has_value()) {
            const base::ErrorCode errCode = oobImagePresent.error().code;
            ARU_EXPECT(errCode == base::ErrorCode::OutOfRange || errCode == base::ErrorCode::InvalidArgument);
        }

        commandBuffers.clear();
        commandPools.clear();
        acquireSemaphores.clear();
        timeline_owner.reset();
        swapchain_owner.reset();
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

ARU_TEST("graphics.Memory and Buffer lifecycle") {
    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsBufferLifecycleHidden",
        .extent = win::WindowExtent{640u, 360u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }

    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;
    ARU_EXPECT(!window.isVisible());
    ARU_EXPECT(window.nativeSurfaceHandle().isValid());

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        const gfx::InstanceDesc instDesc{
            .application_name          = "ArunimestaGraphicsBufferLifecycleTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        };
        auto instResult = gfx::createInstance(instDesc);
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surfaceResult.value());
        auto& surface       = *surface_owner;

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        const gfx::DeviceDesc deviceDesc{
            .adapter_index                    = adapterResult.value().get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        };
        auto deviceResult = inst.createDevice(deviceDesc, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        auto  device_owner = std::move(deviceResult.value());
        auto& device       = *device_owner;

        // Initial clean state
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{0u});

        // Error paths: invalid createBuffer descriptors
        const auto zeroSizeResult = device.createBuffer(gfx::BufferDesc{
            .size         = 0u,
            .usage        = gfx::BufferUsageFlag::TransferSrc,
            .memory_usage = gfx::MemoryUsage::CpuToGpu
        });
        ARU_EXPECT(!zeroSizeResult.has_value());
        if (!zeroSizeResult.has_value()) {
            ARU_EXPECT_EQ(zeroSizeResult.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto emptyUsageResult = device.createBuffer(gfx::BufferDesc{
            .size         = 64u,
            .usage        = base::Flags<gfx::BufferUsageFlag>{},
            .memory_usage = gfx::MemoryUsage::GpuOnly
        });
        ARU_EXPECT(!emptyUsageResult.has_value());
        if (!emptyUsageResult.has_value()) {
            ARU_EXPECT_EQ(emptyUsageResult.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto gpuMappedResult = device.createBuffer(gfx::BufferDesc{
            .size                = 64u,
            .usage               = gfx::BufferUsageFlag::Vertex,
            .memory_usage        = gfx::MemoryUsage::GpuOnly,
            .persistently_mapped = true
        });
        ARU_EXPECT(!gpuMappedResult.has_value());
        if (!gpuMappedResult.has_value()) {
            ARU_EXPECT_EQ(gpuMappedResult.error().code, base::ErrorCode::InvalidArgument);
        }

        // Invalid / out-of-bounds handle lookups
        const gfx::BufferHandle invalidHandle{};
        const gfx::BufferHandle oobHandle{.index = 9999u, .generation = 1u};
        ARU_EXPECT(!device.isBufferAlive(invalidHandle));
        ARU_EXPECT(!device.isBufferAlive(oobHandle));
        ARU_EXPECT(!device.destroyBuffer(invalidHandle));
        ARU_EXPECT(!device.destroyBuffer(oobHandle));

        const auto invalidInfo = device.bufferInfo(invalidHandle);
        ARU_EXPECT(!invalidInfo.has_value());
        if (!invalidInfo.has_value()) {
            ARU_EXPECT_EQ(invalidInfo.error().code, base::ErrorCode::InvalidHandle);
        }

        const auto oobInfo = device.bufferInfo(oobHandle);
        ARU_EXPECT(!oobInfo.has_value());
        if (!oobInfo.has_value()) {
            ARU_EXPECT_EQ(oobInfo.error().code, base::ErrorCode::InvalidHandle);
        }

        // CpuToGpu buffer (64 bytes, TransferSrc)
        auto cpuBufResult = device.createBuffer(gfx::BufferDesc{
            .size         = 64u,
            .usage        = gfx::BufferUsageFlag::TransferSrc,
            .memory_usage = gfx::MemoryUsage::CpuToGpu
        });
        ARU_EXPECT(cpuBufResult.has_value());
        if (!cpuBufResult.has_value()) {
            return;
        }
        const gfx::BufferHandle cpuBuf = cpuBufResult.value();
        ARU_EXPECT(cpuBuf.isValid());
        ARU_EXPECT(device.isBufferAlive(cpuBuf));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(1u));
        ARU_EXPECT(device.memoryStats().allocation_count >= uint64_t{1u});

        const auto cpuInfoResult = device.bufferInfo(cpuBuf);
        ARU_EXPECT(cpuInfoResult.has_value());
        if (cpuInfoResult.has_value()) {
            ARU_EXPECT_EQ(cpuInfoResult.value().size, uint64_t{64u});
            ARU_EXPECT(cpuInfoResult.value().usage == base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::TransferSrc});
            ARU_EXPECT_EQ(cpuInfoResult.value().memory_usage, gfx::MemoryUsage::CpuToGpu);
            ARU_EXPECT(cpuInfoResult.value().host_visible);
        }

        std::array<std::byte, 64> writeData{};
        std::array<std::byte, 64> readData{};
        for (size_t i = 0u; i < writeData.size(); ++i) {
            writeData[i] = static_cast<std::byte>((i * 5u + 0x13u) & 0xFFu);
        }

        ARU_EXPECT(device.writeBuffer(cpuBuf, 0u, std::span<const std::byte>{writeData}).has_value());
        ARU_EXPECT(device.readBuffer(cpuBuf, 0u, std::span<std::byte>{readData}).has_value());
        ARU_EXPECT_EQ(readData, writeData);

        // Empty span boundary & overflow checks on CpuToGpu
        const std::span<const std::byte> emptyReadOnly{};
        const std::span<std::byte>       emptyMutable{};
        ARU_EXPECT(device.writeBuffer(cpuBuf, 64u, emptyReadOnly).has_value());
        ARU_EXPECT(device.readBuffer(cpuBuf, 64u, emptyMutable).has_value());

        const auto writePastEnd = device.writeBuffer(cpuBuf, 65u, emptyReadOnly);
        ARU_EXPECT(!writePastEnd.has_value());
        if (!writePastEnd.has_value()) {
            ARU_EXPECT_EQ(writePastEnd.error().code, base::ErrorCode::OutOfRange);
        }

        const auto readPastEnd = device.readBuffer(cpuBuf, 65u, emptyMutable);
        ARU_EXPECT(!readPastEnd.has_value());
        if (!readPastEnd.has_value()) {
            ARU_EXPECT_EQ(readPastEnd.error().code, base::ErrorCode::OutOfRange);
        }

        const uint64_t overflowOffset = std::numeric_limits<uint64_t>::max();
        const auto     writeOverflow  = device.writeBuffer(cpuBuf, overflowOffset, std::span<const std::byte>{writeData}.first(1u));
        ARU_EXPECT(!writeOverflow.has_value());
        if (!writeOverflow.has_value()) {
            ARU_EXPECT_EQ(writeOverflow.error().code, base::ErrorCode::OutOfRange);
        }

        const auto writeOverflowEmpty = device.writeBuffer(cpuBuf, overflowOffset, emptyReadOnly);
        ARU_EXPECT(!writeOverflowEmpty.has_value());
        if (!writeOverflowEmpty.has_value()) {
            ARU_EXPECT_EQ(writeOverflowEmpty.error().code, base::ErrorCode::OutOfRange);
        }

        const auto readOverflow = device.readBuffer(cpuBuf, overflowOffset, std::span<std::byte>{readData}.first(1u));
        ARU_EXPECT(!readOverflow.has_value());
        if (!readOverflow.has_value()) {
            ARU_EXPECT_EQ(readOverflow.error().code, base::ErrorCode::OutOfRange);
        }

        const auto readOverflowEmpty = device.readBuffer(cpuBuf, overflowOffset, emptyMutable);
        ARU_EXPECT(!readOverflowEmpty.has_value());
        if (!readOverflowEmpty.has_value()) {
            ARU_EXPECT_EQ(readOverflowEmpty.error().code, base::ErrorCode::OutOfRange);
        }

        // GpuOnly buffer (256 bytes, Vertex | TransferDst | DeviceAddress)
        const base::Flags<gfx::BufferUsageFlag> gpuUsage = gfx::BufferUsageFlag::Vertex | (gfx::BufferUsageFlag::TransferDst | base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::DeviceAddress});
        auto                                    gpuBufResult = device.createBuffer(gfx::BufferDesc{
            .size         = 256u,
            .usage        = gpuUsage,
            .memory_usage = gfx::MemoryUsage::GpuOnly
        });
        ARU_EXPECT(gpuBufResult.has_value());
        if (!gpuBufResult.has_value()) {
            static_cast<void>(device.destroyBuffer(cpuBuf));
            return;
        }
        const gfx::BufferHandle gpuBuf = gpuBufResult.value();
        ARU_EXPECT(gpuBuf.isValid());
        ARU_EXPECT(device.isBufferAlive(gpuBuf));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(2u));

        const auto gpuInfoResult = device.bufferInfo(gpuBuf);
        ARU_EXPECT(gpuInfoResult.has_value());
        if (gpuInfoResult.has_value()) {
            ARU_EXPECT_EQ(gpuInfoResult.value().size, uint64_t{256u});
            ARU_EXPECT(gpuInfoResult.value().device_address != uint64_t{0u});
            ARU_EXPECT(!gpuInfoResult.value().host_visible);
        }

        // writeBuffer / readBuffer on GpuOnly must return ErrorCode::NotSupported
        const auto writeGpuResult = device.writeBuffer(gpuBuf, 0u, std::span<const std::byte>{writeData}.first(4u));
        ARU_EXPECT(!writeGpuResult.has_value());
        if (!writeGpuResult.has_value()) {
            if (writeGpuResult.error().code != base::ErrorCode::NotSupported) {
                std::println("  [mismatch] writeBuffer(GpuOnly) returned ErrorCode::{} (expected NotSupported)", base::errorCodeName(writeGpuResult.error().code));
            }
            ARU_EXPECT_EQ(writeGpuResult.error().code, base::ErrorCode::NotSupported);
        }

        const auto readGpuResult = device.readBuffer(gpuBuf, 0u, std::span<std::byte>{readData}.first(4u));
        ARU_EXPECT(!readGpuResult.has_value());
        if (!readGpuResult.has_value()) {
            if (readGpuResult.error().code != base::ErrorCode::NotSupported) {
                std::println("  [mismatch] readBuffer(GpuOnly) returned ErrorCode::{} (expected NotSupported)", base::errorCodeName(readGpuResult.error().code));
            }
            ARU_EXPECT_EQ(readGpuResult.error().code, base::ErrorCode::NotSupported);
        }

        // Destroy + double-destroy + ABA slot reuse protection
        ARU_EXPECT(device.destroyBuffer(cpuBuf));
        ARU_EXPECT(!device.destroyBuffer(cpuBuf));
        ARU_EXPECT(!device.isBufferAlive(cpuBuf));

        const auto destroyedInfo = device.bufferInfo(cpuBuf);
        ARU_EXPECT(!destroyedInfo.has_value());
        if (!destroyedInfo.has_value()) {
            ARU_EXPECT_EQ(destroyedInfo.error().code, base::ErrorCode::InvalidHandle);
        }

        auto reusedBufResult = device.createBuffer(gfx::BufferDesc{
            .size         = 32u,
            .usage        = gfx::BufferUsageFlag::TransferSrc,
            .memory_usage = gfx::MemoryUsage::CpuToGpu
        });
        ARU_EXPECT(reusedBufResult.has_value());
        if (reusedBufResult.has_value()) {
            const gfx::BufferHandle reusedBuf = reusedBufResult.value();
            ARU_EXPECT_EQ(reusedBuf.index, cpuBuf.index);
            ARU_EXPECT(reusedBuf.generation != cpuBuf.generation);
            ARU_EXPECT(!device.isBufferAlive(cpuBuf));
            ARU_EXPECT(device.isBufferAlive(reusedBuf));
            const auto staleInfo = device.bufferInfo(cpuBuf);
            ARU_EXPECT(!staleInfo.has_value());
            if (!staleInfo.has_value()) {
                ARU_EXPECT_EQ(staleInfo.error().code, base::ErrorCode::InvalidHandle);
            }
            ARU_EXPECT(device.destroyBuffer(reusedBuf));
        }

        ARU_EXPECT(device.destroyBuffer(gpuBuf));
        ARU_EXPECT(!device.destroyBuffer(gpuBuf));
        ARU_EXPECT(!device.isBufferAlive(gpuBuf));

        const auto waitIdleResult = device.waitIdle();
        ARU_EXPECT(waitIdleResult.has_value());

        const gfx::MemoryStats stats = device.memoryStats();
        ARU_EXPECT_EQ(stats.allocation_count, uint64_t{0u});
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));

        std::println(
            "  [info] buffer lifecycle allocationCount={} bufferCount={} validationErrors={} validationWarnings={}",
            stats.allocation_count,
            device.bufferCount(),
            inst.validationErrorCount(),
            inst.validationWarningCount()
        );
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("graphics.Buffer GPU staging upload and readback round-trip") {
    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsBufferRoundTripHidden",
        .extent = win::WindowExtent{640u, 360u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }

    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;
    ARU_EXPECT(!window.isVisible());
    ARU_EXPECT(window.nativeSurfaceHandle().isValid());

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        const gfx::InstanceDesc instDesc{
            .application_name          = "ArunimestaGraphicsBufferRoundTripTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        };
        auto instResult = gfx::createInstance(instDesc);
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surfaceResult.value());
        auto& surface       = *surface_owner;

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        const gfx::DeviceDesc deviceDesc{
            .adapter_index                    = adapterResult.value().get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        };
        auto deviceResult = inst.createDevice(deviceDesc, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        auto  device_owner = std::move(deviceResult.value());
        auto& device       = *device_owner;

        auto gfxQueueResult = device.graphicsQueue();
        auto poolResult     = device.createCommandPool();
        auto timelineResult = device.createTimelineSemaphore(0u);
        ARU_EXPECT(gfxQueueResult.has_value());
        ARU_EXPECT(poolResult.has_value());
        ARU_EXPECT(timelineResult.has_value());
        if (!gfxQueueResult.has_value() || !poolResult.has_value() || !timelineResult.has_value()) {
            return;
        }

        const gfx::Queue& graphicsQueue  = gfxQueueResult.value().get();
        auto              pool_owner     = std::move(poolResult.value());
        auto&             commandPool    = *pool_owner;
        auto              timeline_owner = std::move(timelineResult.value());
        auto&             timeline       = *timeline_owner;

        auto cmdResult = commandPool.allocateCommandBuffer();
        ARU_EXPECT(cmdResult.has_value());
        if (!cmdResult.has_value()) {
            return;
        }
        auto  cmd_owner = std::move(cmdResult.value());
        auto& cmd       = *cmd_owner;

        std::array<std::byte, 256> pattern{};
        for (size_t i = 0u; i < pattern.size(); ++i) {
            pattern[i] = static_cast<std::byte>(i ^ 0x5Au);
        }

        const base::Flags<gfx::BufferUsageFlag> gpuBufUsage = base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::TransferDst} | gfx::BufferUsageFlag::TransferSrc;
        auto                                    gpuBufResult = device.createBuffer(gfx::BufferDesc{
            .size         = pattern.size(),
            .usage        = gpuBufUsage,
            .memory_usage = gfx::MemoryUsage::GpuOnly
        });
        auto readbackBufResult = device.createBuffer(gfx::BufferDesc{
            .size         = pattern.size(),
            .usage        = gfx::BufferUsageFlag::TransferDst,
            .memory_usage = gfx::MemoryUsage::GpuToCpu
        });
        auto srcOnlyBufResult = device.createBuffer(gfx::BufferDesc{
            .size         = 64u,
            .usage        = gfx::BufferUsageFlag::TransferSrc,
            .memory_usage = gfx::MemoryUsage::GpuOnly
        });
        ARU_EXPECT(gpuBufResult.has_value());
        ARU_EXPECT(readbackBufResult.has_value());
        ARU_EXPECT(srcOnlyBufResult.has_value());
        if (!gpuBufResult.has_value() || !readbackBufResult.has_value() || !srcOnlyBufResult.has_value()) {
            return;
        }

        const gfx::BufferHandle gpuBuf      = gpuBufResult.value();
        const gfx::BufferHandle readbackBuf = readbackBufResult.value();
        const gfx::BufferHandle srcOnlyBuf  = srcOnlyBufResult.value();

        // uploadBufferData error paths + valid upload
        const auto uploadNoDst = device.uploadBufferData(srcOnlyBuf, 0u, std::span<const std::byte>{pattern}.first(16u));
        ARU_EXPECT(!uploadNoDst.has_value());
        if (!uploadNoDst.has_value()) {
            ARU_EXPECT_EQ(uploadNoDst.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto uploadOob = device.uploadBufferData(gpuBuf, 200u, std::span<const std::byte>{pattern}.first(100u));
        ARU_EXPECT(!uploadOob.has_value());
        if (!uploadOob.has_value()) {
            ARU_EXPECT_EQ(uploadOob.error().code, base::ErrorCode::OutOfRange);
        }

        const auto uploadInvalid = device.uploadBufferData(gfx::BufferHandle{}, 0u, std::span<const std::byte>{pattern}.first(4u));
        ARU_EXPECT(!uploadInvalid.has_value());
        if (!uploadInvalid.has_value()) {
            ARU_EXPECT_EQ(uploadInvalid.error().code, base::ErrorCode::InvalidHandle);
        }

        ARU_EXPECT(device.uploadBufferData(gpuBuf, pattern.size(), std::span<const std::byte>{}).has_value());
        ARU_EXPECT(device.uploadBufferData(gpuBuf, 0u, std::span<const std::byte>{pattern}).has_value());

        ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());

        // copyBuffer error paths (no Vulkan commands emitted on failure)
        const auto zeroCopy = cmd.copyBuffer(gpuBuf, readbackBuf, gfx::BufferCopyRegion{.src_offset = 0u, .dst_offset = 0u, .size = 0u});
        ARU_EXPECT(zeroCopy.has_value());

        const auto overlapCopy = cmd.copyBuffer(gpuBuf, gpuBuf, gfx::BufferCopyRegion{.src_offset = 0u, .dst_offset = 64u, .size = 128u});
        ARU_EXPECT(!overlapCopy.has_value());
        if (!overlapCopy.has_value()) {
            ARU_EXPECT_EQ(overlapCopy.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto missingTransferSrc = cmd.copyBuffer(readbackBuf, gpuBuf, gfx::BufferCopyRegion{.src_offset = 0u, .dst_offset = 0u, .size = 16u});
        ARU_EXPECT(!missingTransferSrc.has_value());
        if (!missingTransferSrc.has_value()) {
            ARU_EXPECT_EQ(missingTransferSrc.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto missingTransferDst = cmd.copyBuffer(gpuBuf, srcOnlyBuf, gfx::BufferCopyRegion{.src_offset = 0u, .dst_offset = 0u, .size = 16u});
        ARU_EXPECT(!missingTransferDst.has_value());
        if (!missingTransferDst.has_value()) {
            ARU_EXPECT_EQ(missingTransferDst.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto srcOobCopy = cmd.copyBuffer(gpuBuf, readbackBuf, gfx::BufferCopyRegion{.src_offset = 200u, .dst_offset = 0u, .size = 100u});
        ARU_EXPECT(!srcOobCopy.has_value());
        if (!srcOobCopy.has_value()) {
            ARU_EXPECT_EQ(srcOobCopy.error().code, base::ErrorCode::OutOfRange);
        }

        const auto dstOobCopy = cmd.copyBuffer(gpuBuf, readbackBuf, gfx::BufferCopyRegion{.src_offset = 0u, .dst_offset = 200u, .size = 100u});
        ARU_EXPECT(!dstOobCopy.has_value());
        if (!dstOobCopy.has_value()) {
            ARU_EXPECT_EQ(dstOobCopy.error().code, base::ErrorCode::OutOfRange);
        }

        const auto overflowCopy = cmd.copyBuffer(gpuBuf, readbackBuf, gfx::BufferCopyRegion{.src_offset = std::numeric_limits<uint64_t>::max(), .dst_offset = 0u, .size = 1u});
        ARU_EXPECT(!overflowCopy.has_value());
        if (!overflowCopy.has_value()) {
            ARU_EXPECT_EQ(overflowCopy.error().code, base::ErrorCode::OutOfRange);
        }

        const auto invalidHandleCopy = cmd.copyBuffer(gfx::BufferHandle{}, readbackBuf, gfx::BufferCopyRegion{.src_offset = 0u, .dst_offset = 0u, .size = 16u});
        ARU_EXPECT(!invalidHandleCopy.has_value());
        if (!invalidHandleCopy.has_value()) {
            ARU_EXPECT_EQ(invalidHandleCopy.error().code, base::ErrorCode::InvalidHandle);
        }

        const auto invalidBarrier = cmd.bufferBarrier(gfx::BufferHandle{}, gfx::PipelineStageFlag::Transfer, gfx::PipelineStageFlag::Transfer);
        ARU_EXPECT(!invalidBarrier.has_value());
        if (!invalidBarrier.has_value()) {
            ARU_EXPECT_EQ(invalidBarrier.error().code, base::ErrorCode::InvalidHandle);
        }

        // Valid barrier -> copy -> barrier round-trip
        ARU_EXPECT(cmd.bufferBarrier(gpuBuf, gfx::PipelineStageFlag::Transfer, gfx::PipelineStageFlag::Transfer).has_value());
        ARU_EXPECT(cmd.copyBuffer(gpuBuf, readbackBuf, gfx::BufferCopyRegion{.src_offset = 0u, .dst_offset = 0u, .size = pattern.size()}).has_value());
        ARU_EXPECT(cmd.bufferBarrier(readbackBuf, gfx::PipelineStageFlag::Transfer, gfx::PipelineStageFlag::Host).has_value());
        ARU_EXPECT(cmd.end().has_value());

        const std::array<const gfx::CommandBuffer*, 1> cmdSpan{&cmd};
        const std::array<gfx::TimelineSemaphoreOp, 1>  signalTimeline{
            gfx::TimelineSemaphoreOp{
                .semaphore = &timeline,
                .value     = 1u,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };
        const auto submitResult = graphicsQueue.submit(gfx::QueueSubmitDesc{
            .command_buffers            = std::span{cmdSpan},
            .signal_timeline_semaphores = std::span{signalTimeline}
        });
        ARU_EXPECT(submitResult.has_value());

        const auto waitResult = timeline.wait(1u);
        ARU_EXPECT(waitResult.has_value());
        if (waitResult.has_value()) {
            ARU_EXPECT(waitResult.value());
        }

        std::array<std::byte, 256> readback{};
        ARU_EXPECT(device.readBuffer(readbackBuf, 0u, std::span<std::byte>{readback}).has_value());

        size_t mismatchCount = 0u;
        for (size_t i = 0u; i < pattern.size(); ++i) {
            if (readback[i] != pattern[i]) {
                ++mismatchCount;
            }
        }
        ARU_EXPECT_EQ(mismatchCount, static_cast<size_t>(0u));

        ARU_EXPECT(device.destroyBuffer(srcOnlyBuf));
        ARU_EXPECT(device.destroyBuffer(readbackBuf));
        ARU_EXPECT(device.destroyBuffer(gpuBuf));

        const auto waitIdleResult = device.waitIdle();
        ARU_EXPECT(waitIdleResult.has_value());

        const gfx::MemoryStats stats = device.memoryStats();
        ARU_EXPECT_EQ(stats.allocation_count, uint64_t{0u});
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));

        std::println(
            "  [info] buffer round-trip bytes={} mismatches={} allocationCount={} validationErrors={} validationWarnings={}",
            pattern.size(),
            mismatchCount,
            stats.allocation_count,
            inst.validationErrorCount(),
            inst.validationWarningCount()
        );
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("graphics.Buffer deferred destruction via TimelineSemaphore") {
    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsBufferDeferredHidden",
        .extent = win::WindowExtent{640u, 360u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }

    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;
    ARU_EXPECT(!window.isVisible());
    ARU_EXPECT(window.nativeSurfaceHandle().isValid());

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        const gfx::InstanceDesc instDesc{
            .application_name          = "ArunimestaGraphicsBufferDeferredTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        };
        auto instResult = gfx::createInstance(instDesc);
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surfaceResult.value());
        auto& surface       = *surface_owner;

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        const gfx::DeviceDesc deviceDesc{
            .adapter_index                    = adapterResult.value().get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        };
        auto deviceResult = inst.createDevice(deviceDesc, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        auto  device_owner = std::move(deviceResult.value());
        auto& device       = *device_owner;

        auto timelineResult = device.createTimelineSemaphore(0u);
        ARU_EXPECT(timelineResult.has_value());
        if (!timelineResult.has_value()) {
            return;
        }
        auto  timeline_owner = std::move(timelineResult.value());
        auto& timeline       = *timeline_owner;

        const base::Flags<gfx::BufferUsageFlag> vertexDstUsage = base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::Vertex} | gfx::BufferUsageFlag::TransferDst;
        auto                                    bufResult = device.createBuffer(gfx::BufferDesc{
            .size         = 128u,
            .usage        = vertexDstUsage,
            .memory_usage = gfx::MemoryUsage::GpuOnly
        });
        ARU_EXPECT(bufResult.has_value());
        if (!bufResult.has_value()) {
            return;
        }
        const gfx::BufferHandle h = bufResult.value();

        // Error path: invalid handle
        const auto invalidDefer = device.deferDestroyBuffer(gfx::BufferHandle{}, timeline, 1u);
        ARU_EXPECT(!invalidDefer.has_value());
        if (!invalidDefer.has_value()) {
            ARU_EXPECT_EQ(invalidDefer.error().code, base::ErrorCode::InvalidHandle);
        }

        // Defer destruction until timeline reaches 5
        ARU_EXPECT(device.deferDestroyBuffer(h, timeline, 5u).has_value());
        ARU_EXPECT(!device.isBufferAlive(h));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(1u));
        ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{1u});
        ARU_EXPECT(!device.destroyBuffer(h));

        const auto doubleDefer = device.deferDestroyBuffer(h, timeline, 6u);
        ARU_EXPECT(!doubleDefer.has_value());
        if (!doubleDefer.has_value()) {
            ARU_EXPECT_EQ(doubleDefer.error().code, base::ErrorCode::InvalidHandle);
        }

        // Signal 3 -> still pending
        ARU_EXPECT(timeline.signal(3u).has_value());
        ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(1u));
        ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{1u});

        // Signal 5 -> retired and freed
        ARU_EXPECT(timeline.signal(5u).has_value());
        ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(1u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{0u});

        // Edge case: timeline destroyed before collectDeferredDestructions()
        auto ephemeralTimelineResult = device.createTimelineSemaphore(0u);
        auto buf2Result              = device.createBuffer(gfx::BufferDesc{
            .size         = 64u,
            .usage        = vertexDstUsage,
            .memory_usage = gfx::MemoryUsage::GpuOnly
        });
        ARU_EXPECT(ephemeralTimelineResult.has_value());
        ARU_EXPECT(buf2Result.has_value());
        if (ephemeralTimelineResult.has_value() && buf2Result.has_value()) {
            auto                    ephemeral_owner = std::move(ephemeralTimelineResult.value());
            const gfx::BufferHandle h2              = buf2Result.value();
            ARU_EXPECT(device.deferDestroyBuffer(h2, *ephemeral_owner, 99u).has_value());
            ephemeral_owner.reset();
            ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(1u));
            ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{1u});
            ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(1u));
            ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
            ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{0u});
        }

        const auto waitIdleResult = device.waitIdle();
        ARU_EXPECT(waitIdleResult.has_value());

        std::println(
            "  [info] buffer deferred pending={} allocationCount={} validationErrors={} validationWarnings={}",
            device.pendingDestructionCount(),
            device.memoryStats().allocation_count,
            inst.validationErrorCount(),
            inst.validationWarningCount()
        );
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("graphics.Shader and Pipeline lifecycle") {
    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsShaderPipelineHidden",
        .extent = win::WindowExtent{640u, 360u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }

    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;
    ARU_EXPECT(!window.isVisible());
    ARU_EXPECT(window.nativeSurfaceHandle().isValid());

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        const gfx::InstanceDesc instDesc{
            .application_name          = "ArunimestaGraphicsShaderPipelineTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        };
        auto instResult = gfx::createInstance(instDesc);
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surfaceResult.value());
        auto& surface       = *surface_owner;

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        const gfx::DeviceDesc deviceDesc{
            .adapter_index                    = adapterResult.value().get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        };
        auto deviceResult = inst.createDevice(deviceDesc, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        auto  device_owner = std::move(deviceResult.value());
        auto& device       = *device_owner;

        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));

        // Invalid SPIR-V inputs
        const auto emptyShader = device.createShader(gfx::ShaderDesc{.spirv_words = {}});
        ARU_EXPECT(!emptyShader.has_value());
        if (!emptyShader.has_value()) {
            ARU_EXPECT_EQ(emptyShader.error().code, base::ErrorCode::InvalidArgument);
        }

        constexpr std::array<uint32_t, 1> badMagicWord{0x12345678u};
        const auto                        badMagicShader = device.createShader(gfx::ShaderDesc{.spirv_words = std::span{badMagicWord}});
        ARU_EXPECT(!badMagicShader.has_value());
        if (!badMagicShader.has_value()) {
            ARU_EXPECT_EQ(badMagicShader.error().code, base::ErrorCode::InvalidArgument);
        }

        const gfx::ShaderHandle   invalidShader{};
        const gfx::ShaderHandle   oobShader{.index = 9999u, .generation = 1u};
        const gfx::PipelineHandle invalidPipeline{};
        const gfx::PipelineHandle oobPipeline{.index = 9999u, .generation = 1u};
        ARU_EXPECT(!device.isShaderAlive(invalidShader));
        ARU_EXPECT(!device.isShaderAlive(oobShader));
        ARU_EXPECT(!device.destroyShader(invalidShader));
        ARU_EXPECT(!device.destroyShader(oobShader));
        ARU_EXPECT(!device.isPipelineAlive(invalidPipeline));
        ARU_EXPECT(!device.isPipelineAlive(oobPipeline));
        ARU_EXPECT(!device.destroyPipeline(invalidPipeline));
        ARU_EXPECT(!device.destroyPipeline(oobPipeline));

        // Load real triangle.spv compiled by slangc
        const std::vector<uint32_t> spirvWords = loadTriangleSpirv();
        ARU_EXPECT(!spirvWords.empty());
        if (spirvWords.empty()) {
            return;
        }

        const auto shaderResult = device.createShader(gfx::ShaderDesc{.spirv_words = std::span{spirvWords}});
        ARU_EXPECT(shaderResult.has_value());
        if (!shaderResult.has_value()) {
            return;
        }
        const gfx::ShaderHandle shader = shaderResult.value();
        ARU_EXPECT(shader.isValid());
        ARU_EXPECT(device.isShaderAlive(shader));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(1u));

        const std::array<gfx::Format, 1>            colorFormats{gfx::Format::B8G8R8A8Srgb};
        const std::array<gfx::PushConstantRange, 1> validPushConstants{
            gfx::PushConstantRange{
                .stages = gfx::ShaderStageFlag::Vertex,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(TrianglePushConstants))
            }
        };

        // Error path: empty color_attachment_formats
        const auto noColorFormats = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage             = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = {}
        });
        ARU_EXPECT(!noColorFormats.has_value());
        if (!noColorFormats.has_value()) {
            ARU_EXPECT_EQ(noColorFormats.error().code, base::ErrorCode::InvalidArgument);
        }

        // Error path: invalid vertex / fragment shader handles
        const auto badVsHandle = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage             = gfx::ShaderStageDesc{.shader = invalidShader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = std::span{colorFormats}
        });
        ARU_EXPECT(!badVsHandle.has_value());
        if (!badVsHandle.has_value()) {
            ARU_EXPECT_EQ(badVsHandle.error().code, base::ErrorCode::InvalidHandle);
        }

        const auto badFsHandle = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage             = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = oobShader, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = std::span{colorFormats}
        });
        ARU_EXPECT(!badFsHandle.has_value());
        if (!badFsHandle.has_value()) {
            ARU_EXPECT_EQ(badFsHandle.error().code, base::ErrorCode::InvalidHandle);
        }

        // Error path: stage mismatch
        const auto stageMismatch = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage             = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = std::span{colorFormats}
        });
        ARU_EXPECT(!stageMismatch.has_value());
        if (!stageMismatch.has_value()) {
            ARU_EXPECT_EQ(stageMismatch.error().code, base::ErrorCode::InvalidArgument);
        }

        // Error paths: unaligned and oversized push constant ranges
        const std::array<gfx::PushConstantRange, 1> unalignedSizePc{
            gfx::PushConstantRange{.stages = gfx::ShaderStageFlag::Vertex, .offset = 0u, .size = 3u}
        };
        const auto unalignedSizeResult = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage             = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = std::span{colorFormats},
            .push_constant_ranges     = std::span{unalignedSizePc}
        });
        ARU_EXPECT(!unalignedSizeResult.has_value());
        if (!unalignedSizeResult.has_value()) {
            ARU_EXPECT_EQ(unalignedSizeResult.error().code, base::ErrorCode::InvalidArgument);
        }

        const std::array<gfx::PushConstantRange, 1> unalignedOffsetPc{
            gfx::PushConstantRange{.stages = gfx::ShaderStageFlag::Vertex, .offset = 2u, .size = 16u}
        };
        const auto unalignedOffsetResult = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage             = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = std::span{colorFormats},
            .push_constant_ranges     = std::span{unalignedOffsetPc}
        });
        ARU_EXPECT(!unalignedOffsetResult.has_value());
        if (!unalignedOffsetResult.has_value()) {
            ARU_EXPECT_EQ(unalignedOffsetResult.error().code, base::ErrorCode::InvalidArgument);
        }

        const std::array<gfx::PushConstantRange, 1> oversizedPc{
            gfx::PushConstantRange{.stages = gfx::ShaderStageFlag::Vertex, .offset = 0u, .size = 4096u}
        };
        const auto oversizedResult = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage             = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = std::span{colorFormats},
            .push_constant_ranges     = std::span{oversizedPc}
        });
        ARU_EXPECT(!oversizedResult.has_value());
        if (!oversizedResult.has_value()) {
            ARU_EXPECT_EQ(oversizedResult.error().code, base::ErrorCode::OutOfRange);
        }

        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));

        // Valid pipeline (AlphaBlend + Back cull + push constant range)
        const auto pipelineResult = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage             = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = std::span{colorFormats},
            .depth_attachment_format  = gfx::Format::Unknown,
            .push_constant_ranges     = std::span{validPushConstants},
            .topology                 = gfx::PrimitiveTopology::TriangleList,
            .polygon_mode             = gfx::PolygonMode::Fill,
            .cull_mode                = gfx::CullMode::Back,
            .front_face               = gfx::FrontFace::CounterClockwise,
            .blend_mode               = gfx::BlendMode::AlphaBlend
        });
        ARU_EXPECT(pipelineResult.has_value());
        if (!pipelineResult.has_value()) {
            static_cast<void>(device.destroyShader(shader));
            return;
        }
        const gfx::PipelineHandle pipeline = pipelineResult.value();
        ARU_EXPECT(pipeline.isValid());
        ARU_EXPECT(device.isPipelineAlive(pipeline));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(1u));

        // Verify depth+stencil attachment format compiles cleanly
        const auto depthPipelineResult = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage             = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = std::span{colorFormats},
            .depth_attachment_format  = gfx::Format::D24UnormS8Uint,
            .push_constant_ranges     = std::span{validPushConstants}
        });
        ARU_EXPECT(depthPipelineResult.has_value());
        if (depthPipelineResult.has_value()) {
            ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(2u));
            ARU_EXPECT(device.destroyPipeline(depthPipelineResult.value()));
            ARU_EXPECT(!device.destroyPipeline(depthPipelineResult.value()));
            ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(1u));
        }

        // Destroy shader immediately after pipeline creation (double-destroy must return false)
        ARU_EXPECT(device.destroyShader(shader));
        ARU_EXPECT(!device.isShaderAlive(shader));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT(!device.destroyShader(shader));

        // Deferred destruction of pipeline via TimelineSemaphore
        auto timelineResult = device.createTimelineSemaphore(0u);
        ARU_EXPECT(timelineResult.has_value());
        if (!timelineResult.has_value()) {
            static_cast<void>(device.destroyPipeline(pipeline));
            return;
        }
        auto  timeline_owner = std::move(timelineResult.value());
        auto& timeline       = *timeline_owner;

        const auto invalidDefer = device.deferDestroyPipeline(invalidPipeline, timeline, 1u);
        ARU_EXPECT(!invalidDefer.has_value());
        if (!invalidDefer.has_value()) {
            ARU_EXPECT_EQ(invalidDefer.error().code, base::ErrorCode::InvalidHandle);
        }

        ARU_EXPECT(device.deferDestroyPipeline(pipeline, timeline, 5u).has_value());
        ARU_EXPECT(!device.isPipelineAlive(pipeline));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(1u));
        ARU_EXPECT(!device.destroyPipeline(pipeline));

        const auto doubleDefer = device.deferDestroyPipeline(pipeline, timeline, 6u);
        ARU_EXPECT(!doubleDefer.has_value());
        if (!doubleDefer.has_value()) {
            ARU_EXPECT_EQ(doubleDefer.error().code, base::ErrorCode::InvalidHandle);
        }

        ARU_EXPECT(timeline.signal(3u).has_value());
        ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(1u));

        ARU_EXPECT(timeline.signal(5u).has_value());
        ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(1u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));

        // Combined deferDestroyBuffer + deferDestroyPipeline active simultaneously
        // Also verifies ABA slot reuse protection on ShaderHandle and PipelineHandle.
        const auto shader2Result = device.createShader(gfx::ShaderDesc{.spirv_words = std::span{spirvWords}});
        ARU_EXPECT(shader2Result.has_value());
        const base::Flags<gfx::BufferUsageFlag> combinedBufUsage = base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::Vertex} | gfx::BufferUsageFlag::TransferDst;
        const auto                              combinedBufResult = device.createBuffer(gfx::BufferDesc{
            .size         = 128u,
            .usage        = combinedBufUsage,
            .memory_usage = gfx::MemoryUsage::GpuOnly
        });
        ARU_EXPECT(combinedBufResult.has_value());
        if (shader2Result.has_value() && combinedBufResult.has_value()) {
            const gfx::ShaderHandle shader2 = shader2Result.value();
            ARU_EXPECT_EQ(shader2.index, shader.index);
            ARU_EXPECT(shader2.generation != shader.generation);
            ARU_EXPECT(!device.isShaderAlive(shader));
            ARU_EXPECT(device.isShaderAlive(shader2));

            const auto pipeline2Result = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
                .vertex_stage             = gfx::ShaderStageDesc{.shader = shader2, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
                .fragment_stage           = gfx::ShaderStageDesc{.shader = shader2, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
                .color_attachment_formats = std::span{colorFormats},
                .push_constant_ranges     = std::span{validPushConstants}
            });
            ARU_EXPECT(device.destroyShader(shader2));
            ARU_EXPECT(pipeline2Result.has_value());
            if (pipeline2Result.has_value()) {
                const gfx::PipelineHandle pipeline2 = pipeline2Result.value();
                const gfx::BufferHandle   buf2      = combinedBufResult.value();
                ARU_EXPECT(device.deferDestroyBuffer(buf2, timeline, 10u).has_value());
                ARU_EXPECT(device.deferDestroyPipeline(pipeline2, timeline, 12u).has_value());
                ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(2u));
                ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{1u});

                ARU_EXPECT(timeline.signal(10u).has_value());
                ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(1u));
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(1u));
                ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{0u});

                ARU_EXPECT(timeline.signal(12u).has_value());
                ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(1u));
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{0u});
            }
            else {
                static_cast<void>(device.destroyBuffer(combinedBufResult.value()));
            }
        }
        else {
            if (shader2Result.has_value()) {
                static_cast<void>(device.destroyShader(shader2Result.value()));
            }
            if (combinedBufResult.has_value()) {
                static_cast<void>(device.destroyBuffer(combinedBufResult.value()));
            }
        }

        ARU_EXPECT(device.waitIdle().has_value());
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{0u});

        std::println(
            "  [info] shader/pipeline lifecycle shaders={} pipelines={} pending={} allocations={} validationErrors={} validationWarnings={}",
            device.shaderCount(),
            device.pipelineCount(),
            device.pendingDestructionCount(),
            device.memoryStats().allocation_count,
            inst.validationErrorCount(),
            inst.validationWarningCount()
        );
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("graphics.First Triangle draw and indexed draw") {
    constexpr uint32_t maxFramesInFlight = 2u;

    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsFirstTriangleHidden",
        .extent = win::WindowExtent{640u, 360u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }

    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;
    ARU_EXPECT(!window.isVisible());
    ARU_EXPECT(window.nativeSurfaceHandle().isValid());

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        const gfx::InstanceDesc instDesc{
            .application_name          = "ArunimestaGraphicsFirstTriangleTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        };
        auto instResult = gfx::createInstance(instDesc);
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surfaceResult.value());
        auto& surface       = *surface_owner;

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        const gfx::DeviceDesc deviceDesc{
            .adapter_index                    = adapterResult.value().get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        };
        auto deviceResult = inst.createDevice(deviceDesc, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        auto  device_owner = std::move(deviceResult.value());
        auto& device       = *device_owner;

        auto gfxQueueResult     = device.graphicsQueue();
        auto presentQueueResult = device.presentQueue();
        ARU_EXPECT(gfxQueueResult.has_value());
        ARU_EXPECT(presentQueueResult.has_value());
        if (!gfxQueueResult.has_value() || !presentQueueResult.has_value()) {
            return;
        }
        const gfx::Queue& graphicsQueue = gfxQueueResult.value().get();
        const gfx::Queue& presentQueue  = presentQueueResult.value().get();

        gfx::SwapchainDesc swapchainDesc{
            .desired_extent         = gfx::Extent2D{640u, 360u},
            .preferred_present_mode = gfx::PresentMode::Fifo
        };
        auto swapchainResult = device.createSwapchain(surface, swapchainDesc);
        ARU_EXPECT(swapchainResult.has_value());
        if (!swapchainResult.has_value()) {
            return;
        }
        auto  swapchain_owner = std::move(swapchainResult.value());
        auto& swapchain       = *swapchain_owner;

        const std::vector<uint32_t> spirvWords = loadTriangleSpirv();
        ARU_EXPECT(!spirvWords.empty());
        if (spirvWords.empty()) {
            return;
        }

        const auto shaderResult = device.createShader(gfx::ShaderDesc{.spirv_words = std::span{spirvWords}});
        ARU_EXPECT(shaderResult.has_value());
        if (!shaderResult.has_value()) {
            return;
        }
        const gfx::ShaderHandle shader = shaderResult.value();

        const std::array<gfx::Format, 1>            colorFormats{swapchain.format()};
        const std::array<gfx::PushConstantRange, 1> pushConstants{
            gfx::PushConstantRange{
                .stages = gfx::ShaderStageFlag::Vertex,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(TrianglePushConstants))
            }
        };
        const auto pipelineResult = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage             = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = std::span{colorFormats},
            .depth_attachment_format  = gfx::Format::Unknown,
            .push_constant_ranges     = std::span{pushConstants},
            .topology                 = gfx::PrimitiveTopology::TriangleList,
            .polygon_mode             = gfx::PolygonMode::Fill,
            .cull_mode                = gfx::CullMode::None,
            .front_face               = gfx::FrontFace::CounterClockwise,
            .blend_mode               = gfx::BlendMode::Opaque
        });
        ARU_EXPECT(device.destroyShader(shader));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT(pipelineResult.has_value());
        if (!pipelineResult.has_value()) {
            return;
        }
        const gfx::PipelineHandle pipeline = pipelineResult.value();

        // Upload GpuOnly 3-vertex RGB buffer and 3-index uint32_t buffer
        constexpr std::array<TriangleVertex, 3> vertices{
            TriangleVertex{.position = {0.0f, -0.58f, 0.0f, 1.0f}, .color = {1.0f, 0.0f, 0.0f, 1.0f}},
            TriangleVertex{.position = {0.58f, 0.48f, 0.0f, 1.0f}, .color = {0.0f, 1.0f, 0.0f, 1.0f}},
            TriangleVertex{.position = {-0.58f, 0.48f, 0.0f, 1.0f}, .color = {0.0f, 0.0f, 1.0f, 1.0f}}
        };
        constexpr std::array<uint32_t, 3> indices{0u, 1u, 2u};

        const base::Flags<gfx::BufferUsageFlag> vbUsage = base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::Vertex} | gfx::BufferUsageFlag::TransferDst | gfx::BufferUsageFlag::DeviceAddress;
        const auto                              vbResult = device.createBuffer(gfx::BufferDesc{
            .size         = sizeof(vertices),
            .usage        = vbUsage,
            .memory_usage = gfx::MemoryUsage::GpuOnly
        });
        const base::Flags<gfx::BufferUsageFlag> ibUsage = base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::Index} | gfx::BufferUsageFlag::TransferDst;
        const auto                              ibResult = device.createBuffer(gfx::BufferDesc{
            .size         = sizeof(indices),
            .usage        = ibUsage,
            .memory_usage = gfx::MemoryUsage::GpuOnly
        });
        ARU_EXPECT(vbResult.has_value());
        ARU_EXPECT(ibResult.has_value());
        if (!vbResult.has_value() || !ibResult.has_value()) {
            if (vbResult.has_value()) {
                static_cast<void>(device.destroyBuffer(vbResult.value()));
            }
            if (ibResult.has_value()) {
                static_cast<void>(device.destroyBuffer(ibResult.value()));
            }
            static_cast<void>(device.destroyPipeline(pipeline));
            return;
        }

        const gfx::BufferHandle vertexBuffer = vbResult.value();
        const gfx::BufferHandle indexBuffer  = ibResult.value();
        ARU_EXPECT(device.uploadBufferData(vertexBuffer, 0u, std::as_bytes(std::span{vertices})).has_value());
        ARU_EXPECT(device.uploadBufferData(indexBuffer, 0u, std::as_bytes(std::span{indices})).has_value());

        const auto vbInfo = device.bufferInfo(vertexBuffer);
        ARU_EXPECT(vbInfo.has_value());
        const uint64_t vbAddress = vbInfo.has_value() ? vbInfo.value().device_address : 0u;
        ARU_EXPECT(vbAddress != uint64_t{0u});

        auto timelineResult = device.createTimelineSemaphore(0u);
        ARU_EXPECT(timelineResult.has_value());
        if (!timelineResult.has_value()) {
            static_cast<void>(device.destroyBuffer(indexBuffer));
            static_cast<void>(device.destroyBuffer(vertexBuffer));
            static_cast<void>(device.destroyPipeline(pipeline));
            return;
        }
        auto  timeline_owner = std::move(timelineResult.value());
        auto& frameTimeline  = *timeline_owner;

        std::vector<gfx::CommandPoolHandle>     commandPools{};
        std::vector<gfx::CommandBufferHandle>   commandBuffers{};
        std::vector<gfx::BinarySemaphoreHandle> acquireSemaphores{};
        commandPools.reserve(maxFramesInFlight);
        commandBuffers.reserve(maxFramesInFlight);
        acquireSemaphores.reserve(maxFramesInFlight);

        for (uint32_t i = 0u; i < maxFramesInFlight; ++i) {
            auto poolResult = device.createCommandPool();
            ARU_EXPECT(poolResult.has_value());
            if (!poolResult.has_value()) {
                static_cast<void>(device.destroyBuffer(indexBuffer));
                static_cast<void>(device.destroyBuffer(vertexBuffer));
                static_cast<void>(device.destroyPipeline(pipeline));
                return;
            }
            commandPools.push_back(std::move(poolResult.value()));

            auto cmdResult = commandPools.back()->allocateCommandBuffer();
            ARU_EXPECT(cmdResult.has_value());
            if (!cmdResult.has_value()) {
                static_cast<void>(device.destroyBuffer(indexBuffer));
                static_cast<void>(device.destroyBuffer(vertexBuffer));
                static_cast<void>(device.destroyPipeline(pipeline));
                return;
            }
            commandBuffers.push_back(std::move(cmdResult.value()));

            auto semResult = device.createBinarySemaphore();
            ARU_EXPECT(semResult.has_value());
            if (!semResult.has_value()) {
                static_cast<void>(device.destroyBuffer(indexBuffer));
                static_cast<void>(device.destroyBuffer(vertexBuffer));
                static_cast<void>(device.destroyPipeline(pipeline));
                return;
            }
            acquireSemaphores.push_back(std::move(semResult.value()));
        }

        std::array<uint64_t, maxFramesInFlight> slotTimelineValues{0u, 0u};
        uint64_t                                nextTimelineValue = 1u;
        uint32_t                                slot              = 0u;
        bool                                    negativeChecked   = false;

        const auto submitTriangleFrame = [&](bool indexed, float timeSeconds) -> bool {
            uint32_t retries = 0u;
            while (true) {
                ctx.pollEvents();

                if (slotTimelineValues[slot] > 0u) {
                    const auto waitResult = frameTimeline.wait(slotTimelineValues[slot]);
                    ARU_EXPECT(waitResult.has_value());
                    if (!waitResult.has_value() || !waitResult.value()) {
                        return false;
                    }
                }

                auto acquireResult = swapchain.acquireNextImage(*acquireSemaphores[slot]);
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

                auto renderFinishedResult = swapchain.renderFinishedSemaphore(acquired.image_index);
                ARU_EXPECT(renderFinishedResult.has_value());
                if (!renderFinishedResult.has_value()) {
                    return false;
                }
                const gfx::BinarySemaphore& renderFinished = renderFinishedResult.value().get();

                ARU_EXPECT(commandPools[slot]->reset().has_value());
                const gfx::CommandBuffer& cmd = *commandBuffers[slot];
                ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
                ARU_EXPECT(cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());

                const gfx::ColorAttachmentDesc colorAttachment{
                    .load_op     = gfx::LoadOp::Clear,
                    .store_op    = gfx::StoreOp::Store,
                    .clear_color = gfx::ClearColor{0.08f, 0.12f, 0.20f, 1.0f}
                };
                ARU_EXPECT(cmd.beginSwapchainRendering(swapchain, acquired.image_index, colorAttachment).has_value());

                const gfx::Extent2D extent      = swapchain.extent();
                const float         aspectRatio = (extent.height > 0u) ? (static_cast<float>(extent.width) / static_cast<float>(extent.height)) : 1.0f;
                cmd.setViewport(gfx::Viewport{
                    .x         = 0.0f,
                    .y         = 0.0f,
                    .width     = static_cast<float>(extent.width),
                    .height    = static_cast<float>(extent.height),
                    .min_depth = 0.0f,
                    .max_depth = 1.0f
                });
                cmd.setScissor(gfx::Rect2D{
                    .x      = 0,
                    .y      = 0,
                    .width  = extent.width,
                    .height = extent.height
                });

                const TrianglePushConstants pc{
                    .vertexBufferAddress = vbAddress,
                    .time                = timeSeconds,
                    .aspectRatio         = aspectRatio
                };
                const auto pcBytes = std::as_bytes(std::span{&pc, 1u});

                if (!negativeChecked) {
                    negativeChecked = true;

                    const auto badBindPipe = cmd.bindGraphicsPipeline(gfx::PipelineHandle{});
                    ARU_EXPECT(!badBindPipe.has_value());
                    if (!badBindPipe.has_value()) {
                        ARU_EXPECT_EQ(badBindPipe.error().code, base::ErrorCode::InvalidHandle);
                    }

                    const auto badIbHandle = cmd.bindIndexBuffer(gfx::BufferHandle{}, 0u, gfx::IndexType::Uint32);
                    ARU_EXPECT(!badIbHandle.has_value());
                    if (!badIbHandle.has_value()) {
                        ARU_EXPECT_EQ(badIbHandle.error().code, base::ErrorCode::InvalidHandle);
                    }

                    const auto badIbUsage = cmd.bindIndexBuffer(vertexBuffer, 0u, gfx::IndexType::Uint32);
                    ARU_EXPECT(!badIbUsage.has_value());
                    if (!badIbUsage.has_value()) {
                        ARU_EXPECT_EQ(badIbUsage.error().code, base::ErrorCode::InvalidArgument);
                    }

                    const auto badIbAlign = cmd.bindIndexBuffer(indexBuffer, 2u, gfx::IndexType::Uint32);
                    ARU_EXPECT(!badIbAlign.has_value());
                    if (!badIbAlign.has_value()) {
                        ARU_EXPECT_EQ(badIbAlign.error().code, base::ErrorCode::InvalidArgument);
                    }

                    const auto badIbOob = cmd.bindIndexBuffer(indexBuffer, sizeof(indices), gfx::IndexType::Uint32);
                    ARU_EXPECT(!badIbOob.has_value());
                    if (!badIbOob.has_value()) {
                        ARU_EXPECT_EQ(badIbOob.error().code, base::ErrorCode::OutOfRange);
                    }

                    const auto badPcHandle = cmd.pushConstants(gfx::PipelineHandle{}, gfx::ShaderStageFlag::Vertex, 0u, pcBytes);
                    ARU_EXPECT(!badPcHandle.has_value());
                    if (!badPcHandle.has_value()) {
                        ARU_EXPECT_EQ(badPcHandle.error().code, base::ErrorCode::InvalidHandle);
                    }

                    const auto badPcEmpty = cmd.pushConstants(pipeline, gfx::ShaderStageFlag::Vertex, 0u, std::span<const std::byte>{});
                    ARU_EXPECT(!badPcEmpty.has_value());
                    if (!badPcEmpty.has_value()) {
                        ARU_EXPECT_EQ(badPcEmpty.error().code, base::ErrorCode::InvalidArgument);
                    }

                    const auto badPcSizeAlign = cmd.pushConstants(pipeline, gfx::ShaderStageFlag::Vertex, 0u, pcBytes.first(3u));
                    ARU_EXPECT(!badPcSizeAlign.has_value());
                    if (!badPcSizeAlign.has_value()) {
                        ARU_EXPECT_EQ(badPcSizeAlign.error().code, base::ErrorCode::InvalidArgument);
                    }

                    const auto badPcOffsetAlign = cmd.pushConstants(pipeline, gfx::ShaderStageFlag::Vertex, 2u, pcBytes.first(4u));
                    ARU_EXPECT(!badPcOffsetAlign.has_value());
                    if (!badPcOffsetAlign.has_value()) {
                        ARU_EXPECT_EQ(badPcOffsetAlign.error().code, base::ErrorCode::InvalidArgument);
                    }

                    const auto badPcStage = cmd.pushConstants(pipeline, gfx::ShaderStageFlag::Fragment, 0u, pcBytes);
                    ARU_EXPECT(!badPcStage.has_value());
                    if (!badPcStage.has_value()) {
                        ARU_EXPECT_EQ(badPcStage.error().code, base::ErrorCode::InvalidArgument);
                    }

                    const auto badPcOob = cmd.pushConstants(pipeline, gfx::ShaderStageFlag::Vertex, 4u, pcBytes);
                    ARU_EXPECT(!badPcOob.has_value());
                    if (!badPcOob.has_value()) {
                        ARU_EXPECT_EQ(badPcOob.error().code, base::ErrorCode::OutOfRange);
                    }
                }

                ARU_EXPECT(cmd.bindGraphicsPipeline(pipeline).has_value());
                ARU_EXPECT(cmd.pushConstants(pipeline, gfx::ShaderStageFlag::Vertex, 0u, pcBytes).has_value());

                if (indexed) {
                    ARU_EXPECT(cmd.bindIndexBuffer(indexBuffer, 0u, gfx::IndexType::Uint32).has_value());
                    cmd.drawIndexed(3u);
                }
                else {
                    cmd.draw(3u);
                }

                cmd.endRendering();
                ARU_EXPECT(cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc).has_value());
                ARU_EXPECT(cmd.end().has_value());

                const uint64_t                                 signalValue = nextTimelineValue;
                const std::array<const gfx::CommandBuffer*, 1> cmdSpan{&cmd};
                const std::array<gfx::BinarySemaphoreOp, 1>    waitBinary{
                    gfx::BinarySemaphoreOp{
                        .semaphore = acquireSemaphores[slot].get(),
                        .stage     = gfx::PipelineStageFlag::ColorAttachmentOutput
                    }
                };
                const std::array<gfx::BinarySemaphoreOp, 1> signalBinary{
                    gfx::BinarySemaphoreOp{
                        .semaphore = &renderFinished,
                        .stage     = gfx::PipelineStageFlag::AllCommands
                    }
                };
                const std::array<gfx::TimelineSemaphoreOp, 1> signalTimeline{
                    gfx::TimelineSemaphoreOp{
                        .semaphore = &frameTimeline,
                        .value     = signalValue,
                        .stage     = gfx::PipelineStageFlag::AllCommands
                    }
                };

                const auto submitResult = graphicsQueue.submit(gfx::QueueSubmitDesc{
                    .command_buffers            = std::span{cmdSpan},
                    .wait_binary_semaphores     = std::span{waitBinary},
                    .signal_binary_semaphores   = std::span{signalBinary},
                    .signal_timeline_semaphores = std::span{signalTimeline}
                });
                ARU_EXPECT(submitResult.has_value());
                if (!submitResult.has_value()) {
                    return false;
                }

                const std::array<const gfx::BinarySemaphore*, 1> presentWaits{&renderFinished};
                const auto                                       presentResult = presentQueue.present(gfx::QueuePresentDesc{
                    .swapchain       = &swapchain,
                    .image_index     = acquired.image_index,
                    .wait_semaphores = std::span{presentWaits}
                });
                ARU_EXPECT(presentResult.has_value());
                if (!presentResult.has_value()) {
                    return false;
                }

                slotTimelineValues[slot] = signalValue;
                ++nextTimelineValue;
                slot = (slot + 1u) % maxFramesInFlight;

                if (acquired.status == gfx::SwapchainStatus::Suboptimal || presentResult.value() == gfx::SwapchainStatus::OutOfDate || presentResult.value() == gfx::SwapchainStatus::Suboptimal) {
                    const auto recResult = swapchain.recreate(swapchainDesc);
                    ARU_EXPECT(recResult.has_value());
                    if (!recResult.has_value()) {
                        return false;
                    }
                }
                return true;
            }
        };

        ARU_EXPECT(submitTriangleFrame(false, 0.25f));
        ARU_EXPECT(submitTriangleFrame(true, 0.75f));

        ARU_EXPECT(device.waitIdle().has_value());
        ARU_EXPECT(device.destroyPipeline(pipeline));
        ARU_EXPECT(device.destroyBuffer(indexBuffer));
        ARU_EXPECT(device.destroyBuffer(vertexBuffer));

        const gfx::MemoryStats stats = device.memoryStats();
        ARU_EXPECT_EQ(stats.allocation_count, uint64_t{0u});
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));

        std::println(
            "  [info] first triangle frames={} vbAddr=0x{:X} allocations={} pipelines={} shaders={} buffers={} pending={} validationErrors={} validationWarnings={}",
            nextTimelineValue - 1u,
            vbAddress,
            stats.allocation_count,
            device.pipelineCount(),
            device.shaderCount(),
            device.bufferCount(),
            device.pendingDestructionCount(),
            inst.validationErrorCount(),
            inst.validationWarningCount()
        );
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("graphics.Image, Sampler, and Bindless Offscreen Rendering") {
    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsBindlessTestHidden",
        .extent = win::WindowExtent{640u, 360u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }

    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;
    ARU_EXPECT(!window.isVisible());
    ARU_EXPECT(window.nativeSurfaceHandle().isValid());

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        const gfx::InstanceDesc instDesc{
            .application_name          = "ArunimestaGraphicsBindlessTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        };
        auto instResult = gfx::createInstance(instDesc);
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }

        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surfaceResult.value());
        auto& surface       = *surface_owner;

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        const gfx::DeviceDesc deviceDesc{
            .adapter_index                    = adapterResult.value().get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        };
        auto deviceResult = inst.createDevice(deviceDesc, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        auto  device_owner = std::move(deviceResult.value());
        auto& device       = *device_owner;

        // Invalid ImageDesc validation checks
        const base::Flags<gfx::ImageUsageFlag> sampledDstUsage =
            base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::Sampled} | gfx::ImageUsageFlag::TransferDst;

        const auto zeroWidthImg = device.createImage(gfx::ImageDesc{
            .extent = gfx::Extent2D{0u, 4u},
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = sampledDstUsage
        });
        ARU_EXPECT(!zeroWidthImg.has_value());
        if (!zeroWidthImg.has_value()) {
            ARU_EXPECT_EQ(zeroWidthImg.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto zeroHeightImg = device.createImage(gfx::ImageDesc{
            .extent = gfx::Extent2D{4u, 0u},
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = sampledDstUsage
        });
        ARU_EXPECT(!zeroHeightImg.has_value());
        if (!zeroHeightImg.has_value()) {
            ARU_EXPECT_EQ(zeroHeightImg.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto unknownFormatImg = device.createImage(gfx::ImageDesc{
            .extent = gfx::Extent2D{4u, 4u},
            .format = gfx::Format::Unknown,
            .usage  = sampledDstUsage
        });
        ARU_EXPECT(!unknownFormatImg.has_value());
        if (!unknownFormatImg.has_value()) {
            ARU_EXPECT_EQ(unknownFormatImg.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto emptyUsageImg = device.createImage(gfx::ImageDesc{
            .extent = gfx::Extent2D{4u, 4u},
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = {}
        });
        ARU_EXPECT(!emptyUsageImg.has_value());
        if (!emptyUsageImg.has_value()) {
            ARU_EXPECT_EQ(emptyUsageImg.error().code, base::ErrorCode::InvalidArgument);
        }

        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));

        // Invalid / OOB handle checks
        const gfx::ImageHandle   invalidImg{};
        const gfx::SamplerHandle invalidSampler{};
        ARU_EXPECT(!device.isImageAlive(invalidImg));
        ARU_EXPECT(!device.destroyImage(invalidImg));
        ARU_EXPECT(!device.isSamplerAlive(invalidSampler));
        ARU_EXPECT(!device.destroySampler(invalidSampler));

        // Valid 4x4 RGBA8 image creation + info check
        const auto testImgResult = device.createImage(gfx::ImageDesc{
            .extent = gfx::Extent2D{4u, 4u},
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = sampledDstUsage
        });
        ARU_EXPECT(testImgResult.has_value());
        if (!testImgResult.has_value()) {
            return;
        }
        const gfx::ImageHandle testImg = testImgResult.value();
        ARU_EXPECT(testImg.isValid());
        ARU_EXPECT(device.isImageAlive(testImg));
        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(1u));

        const auto infoResult = device.imageInfo(testImg);
        ARU_EXPECT(infoResult.has_value());
        if (infoResult.has_value()) {
            ARU_EXPECT_EQ(infoResult.value().extent, (gfx::Extent2D{4u, 4u}));
            ARU_EXPECT_EQ(infoResult.value().format, gfx::Format::R8G8B8A8Unorm);
            ARU_EXPECT_EQ(infoResult.value().bytes_per_pixel, 4u);
        }

        // uploadImageData validation & valid upload
        std::array<std::byte, 12> wrongSizePixels{};
        const auto badSizeUpload = device.uploadImageData(testImg, std::span{wrongSizePixels}, gfx::ImageLayout::ShaderReadOnly);
        ARU_EXPECT(!badSizeUpload.has_value());
        if (!badSizeUpload.has_value()) {
            ARU_EXPECT_EQ(badSizeUpload.error().code, base::ErrorCode::InvalidArgument);
        }

        std::array<std::byte, 64> validPixels{};
        for (size_t i = 0u; i < validPixels.size(); i += 4u) {
            validPixels[i + 0u] = std::byte{0xFF};
            validPixels[i + 1u] = std::byte{0x80};
            validPixels[i + 2u] = std::byte{0x40};
            validPixels[i + 3u] = std::byte{0xFF};
        }

        const auto badLayoutUpload = device.uploadImageData(testImg, std::span{validPixels}, gfx::ImageLayout::Undefined);
        ARU_EXPECT(!badLayoutUpload.has_value());
        if (!badLayoutUpload.has_value()) {
            ARU_EXPECT_EQ(badLayoutUpload.error().code, base::ErrorCode::InvalidArgument);
        }

        ARU_EXPECT(device.uploadImageData(testImg, std::span{validPixels}, gfx::ImageLayout::ShaderReadOnly).has_value());

        // Samplers (Nearest & Linear)
        const auto nearestResult = device.createSampler(gfx::SamplerDesc{
            .min_filter = gfx::FilterMode::Nearest,
            .mag_filter = gfx::FilterMode::Nearest,
            .address_u  = gfx::AddressMode::ClampToEdge,
            .address_v  = gfx::AddressMode::ClampToEdge
        });
        const auto linearResult = device.createSampler(gfx::SamplerDesc{
            .min_filter = gfx::FilterMode::Linear,
            .mag_filter = gfx::FilterMode::Linear,
            .address_u  = gfx::AddressMode::ClampToEdge,
            .address_v  = gfx::AddressMode::ClampToEdge
        });
        ARU_EXPECT(nearestResult.has_value());
        ARU_EXPECT(linearResult.has_value());
        if (!nearestResult.has_value() || !linearResult.has_value()) {
            if (nearestResult.has_value()) {
                static_cast<void>(device.destroySampler(nearestResult.value()));
            }
            if (linearResult.has_value()) {
                static_cast<void>(device.destroySampler(linearResult.value()));
            }
            static_cast<void>(device.destroyImage(testImg));
            return;
        }
        const gfx::SamplerHandle nearestSampler = nearestResult.value();
        const gfx::SamplerHandle linearSampler  = linearResult.value();
        ARU_EXPECT(device.isSamplerAlive(nearestSampler));
        ARU_EXPECT(device.isSamplerAlive(linearSampler));
        ARU_EXPECT_EQ(device.samplerCount(), static_cast<size_t>(2u));

        // Bindless registration validation (non-Sampled image must fail)
        const auto nonSampledResult = device.createImage(gfx::ImageDesc{
            .extent = gfx::Extent2D{4u, 4u},
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::TransferDst}
        });
        ARU_EXPECT(nonSampledResult.has_value());
        if (nonSampledResult.has_value()) {
            const auto badBindless = device.registerBindlessTexture(nonSampledResult.value(), nearestSampler);
            ARU_EXPECT(!badBindless.has_value());
            if (!badBindless.has_value()) {
                ARU_EXPECT_EQ(badBindless.error().code, base::ErrorCode::InvalidArgument);
            }
            ARU_EXPECT(device.destroyImage(nonSampledResult.value()));
        }

        // Valid bindless register, unregister(0), double unregister, and slot reuse
        const auto slot1Result = device.registerBindlessTexture(testImg, nearestSampler);
        ARU_EXPECT(slot1Result.has_value());
        if (!slot1Result.has_value()) {
            static_cast<void>(device.destroySampler(nearestSampler));
            static_cast<void>(device.destroySampler(linearSampler));
            static_cast<void>(device.destroyImage(testImg));
            return;
        }
        const uint32_t slot1 = slot1Result.value();
        ARU_EXPECT(slot1 >= 1u);
        ARU_EXPECT(slot1 != gfx::invalid_bindless_index);
        ARU_EXPECT_EQ(device.bindlessTextureCount(), static_cast<size_t>(1u));

        ARU_EXPECT(!device.unregisterBindlessTexture(0u));
        ARU_EXPECT(!device.unregisterBindlessTexture(gfx::max_bindless_textures + 10u));
        ARU_EXPECT(device.unregisterBindlessTexture(slot1));
        ARU_EXPECT_EQ(device.bindlessTextureCount(), static_cast<size_t>(0u));
        ARU_EXPECT(!device.unregisterBindlessTexture(slot1));

        const auto slot2Result = device.registerBindlessTexture(testImg, nearestSampler);
        ARU_EXPECT(slot2Result.has_value());
        if (slot2Result.has_value()) {
            ARU_EXPECT_EQ(slot2Result.value(), slot1);
            ARU_EXPECT_EQ(device.bindlessTextureCount(), static_cast<size_t>(1u));
            ARU_EXPECT(device.unregisterBindlessTexture(slot2Result.value()));
            ARU_EXPECT_EQ(device.bindlessTextureCount(), static_cast<size_t>(0u));
        }

        // deferDestroyImage via TimelineSemaphore (0 -> 2 -> 4)
        auto deferTimelineResult = device.createTimelineSemaphore(0u);
        ARU_EXPECT(deferTimelineResult.has_value());
        if (!deferTimelineResult.has_value()) {
            static_cast<void>(device.destroySampler(nearestSampler));
            static_cast<void>(device.destroySampler(linearSampler));
            static_cast<void>(device.destroyImage(testImg));
            return;
        }
        auto  defer_timeline_owner = std::move(deferTimelineResult.value());
        auto& deferTimeline        = *defer_timeline_owner;

        ARU_EXPECT(device.deferDestroyImage(testImg, deferTimeline, 4u).has_value());
        ARU_EXPECT(!device.isImageAlive(testImg));
        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(1u));
        ARU_EXPECT(!device.destroyImage(testImg));

        ARU_EXPECT(deferTimeline.signal(2u).has_value());
        ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(1u));

        ARU_EXPECT(deferTimeline.signal(4u).has_value());
        ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(1u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));

        ARU_EXPECT(device.destroySampler(nearestSampler));
        ARU_EXPECT(!device.isSamplerAlive(nearestSampler));
        ARU_EXPECT(!device.destroySampler(nearestSampler));
        ARU_EXPECT_EQ(device.samplerCount(), static_cast<size_t>(1u));

        // Offscreen triangle render pass + Bindless UI pass onto hidden window swapchain
        auto gfxQueueResult     = device.graphicsQueue();
        auto presentQueueResult = device.presentQueue();
        ARU_EXPECT(gfxQueueResult.has_value());
        ARU_EXPECT(presentQueueResult.has_value());
        if (!gfxQueueResult.has_value() || !presentQueueResult.has_value()) {
            static_cast<void>(device.destroySampler(linearSampler));
            return;
        }
        const gfx::Queue& graphicsQueue = gfxQueueResult.value().get();
        const gfx::Queue& presentQueue  = presentQueueResult.value().get();

        gfx::SwapchainDesc swapchainDesc{
            .desired_extent         = gfx::Extent2D{640u, 360u},
            .preferred_present_mode = gfx::PresentMode::Fifo
        };
        auto swapchainResult = device.createSwapchain(surface, swapchainDesc);
        ARU_EXPECT(swapchainResult.has_value());
        if (!swapchainResult.has_value()) {
            static_cast<void>(device.destroySampler(linearSampler));
            return;
        }
        auto  swapchain_owner = std::move(swapchainResult.value());
        auto& swapchain       = *swapchain_owner;

        const base::Flags<gfx::ImageUsageFlag> offscreenUsage =
            base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment} | gfx::ImageUsageFlag::Sampled;
        const auto offscreenResult = device.createImage(gfx::ImageDesc{
            .extent = gfx::Extent2D{128u, 128u},
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = offscreenUsage
        });
        ARU_EXPECT(offscreenResult.has_value());
        if (!offscreenResult.has_value()) {
            static_cast<void>(device.destroySampler(linearSampler));
            return;
        }
        const gfx::ImageHandle offscreenImg = offscreenResult.value();

        const auto offscreenSlotResult = device.registerBindlessTexture(offscreenImg, linearSampler);
        ARU_EXPECT(offscreenSlotResult.has_value());
        if (!offscreenSlotResult.has_value()) {
            static_cast<void>(device.destroyImage(offscreenImg));
            static_cast<void>(device.destroySampler(linearSampler));
            return;
        }
        const uint32_t offscreenBindlessIdx = offscreenSlotResult.value();
        ARU_EXPECT(offscreenBindlessIdx >= 1u);

        const std::vector<uint32_t> triSpirv = loadTriangleSpirv();
        const std::vector<uint32_t> uiSpirv  = loadUiSpirv();
        ARU_EXPECT(!triSpirv.empty());
        ARU_EXPECT(!uiSpirv.empty());
        if (triSpirv.empty() || uiSpirv.empty()) {
            static_cast<void>(device.unregisterBindlessTexture(offscreenBindlessIdx));
            static_cast<void>(device.destroyImage(offscreenImg));
            static_cast<void>(device.destroySampler(linearSampler));
            return;
        }

        const auto triShaderResult = device.createShader(gfx::ShaderDesc{.spirv_words = std::span{triSpirv}});
        const auto uiShaderResult  = device.createShader(gfx::ShaderDesc{.spirv_words = std::span{uiSpirv}});
        ARU_EXPECT(triShaderResult.has_value());
        ARU_EXPECT(uiShaderResult.has_value());
        if (!triShaderResult.has_value() || !uiShaderResult.has_value()) {
            if (triShaderResult.has_value()) {
                static_cast<void>(device.destroyShader(triShaderResult.value()));
            }
            if (uiShaderResult.has_value()) {
                static_cast<void>(device.destroyShader(uiShaderResult.value()));
            }
            static_cast<void>(device.unregisterBindlessTexture(offscreenBindlessIdx));
            static_cast<void>(device.destroyImage(offscreenImg));
            static_cast<void>(device.destroySampler(linearSampler));
            return;
        }

        const std::array<gfx::Format, 1>            offscreenFormats{gfx::Format::R8G8B8A8Unorm};
        const std::array<gfx::PushConstantRange, 1> triPcRanges{
            gfx::PushConstantRange{
                .stages = gfx::ShaderStageFlag::Vertex,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(TrianglePushConstants))
            }
        };
        const auto triPipeResult = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage             = gfx::ShaderStageDesc{.shader = triShaderResult.value(), .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = triShaderResult.value(), .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = std::span{offscreenFormats},
            .depth_attachment_format  = gfx::Format::Unknown,
            .push_constant_ranges     = std::span{triPcRanges},
            .topology                 = gfx::PrimitiveTopology::TriangleList,
            .polygon_mode             = gfx::PolygonMode::Fill,
            .cull_mode                = gfx::CullMode::None,
            .front_face               = gfx::FrontFace::CounterClockwise,
            .blend_mode               = gfx::BlendMode::Opaque,
            .use_bindless_textures    = false
        });

        const std::array<gfx::Format, 1>            swapchainFormats{swapchain.format()};
        const std::array<gfx::PushConstantRange, 1> uiPcRanges{
            gfx::PushConstantRange{
                .stages = gfx::ShaderStageFlag::AllGraphics,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(UiPushConstants))
            }
        };
        const auto uiPipeResult = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage             = gfx::ShaderStageDesc{.shader = uiShaderResult.value(), .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = uiShaderResult.value(), .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = std::span{swapchainFormats},
            .depth_attachment_format  = gfx::Format::Unknown,
            .push_constant_ranges     = std::span{uiPcRanges},
            .topology                 = gfx::PrimitiveTopology::TriangleList,
            .polygon_mode             = gfx::PolygonMode::Fill,
            .cull_mode                = gfx::CullMode::None,
            .front_face               = gfx::FrontFace::CounterClockwise,
            .blend_mode               = gfx::BlendMode::AlphaBlend,
            .use_bindless_textures    = true
        });

        // Destroy both shaders immediately after pipeline creation
        ARU_EXPECT(device.destroyShader(triShaderResult.value()));
        ARU_EXPECT(device.destroyShader(uiShaderResult.value()));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));

        ARU_EXPECT(triPipeResult.has_value());
        ARU_EXPECT(uiPipeResult.has_value());
        if (!triPipeResult.has_value() || !uiPipeResult.has_value()) {
            if (triPipeResult.has_value()) {
                static_cast<void>(device.destroyPipeline(triPipeResult.value()));
            }
            if (uiPipeResult.has_value()) {
                static_cast<void>(device.destroyPipeline(uiPipeResult.value()));
            }
            static_cast<void>(device.unregisterBindlessTexture(offscreenBindlessIdx));
            static_cast<void>(device.destroyImage(offscreenImg));
            static_cast<void>(device.destroySampler(linearSampler));
            return;
        }
        const gfx::PipelineHandle triPipeline = triPipeResult.value();
        const gfx::PipelineHandle uiPipeline  = uiPipeResult.value();

        // Upload 3-vertex RGB triangle buffer (GpuOnly) and 3-primitive UI buffer (CpuToGpu)
        constexpr std::array<TriangleVertex, 3> vertices{
            TriangleVertex{.position = {0.0f, -0.6f, 0.0f, 1.0f}, .color = {1.0f, 0.0f, 0.0f, 1.0f}},
            TriangleVertex{.position = {0.6f, 0.5f, 0.0f, 1.0f}, .color = {0.0f, 1.0f, 0.0f, 1.0f}},
            TriangleVertex{.position = {-0.6f, 0.5f, 0.0f, 1.0f}, .color = {0.0f, 0.0f, 1.0f, 1.0f}}
        };
        const base::Flags<gfx::BufferUsageFlag> vbUsage =
            base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::Vertex} | gfx::BufferUsageFlag::TransferDst | gfx::BufferUsageFlag::DeviceAddress;
        const auto vbResult = device.createBuffer(gfx::BufferDesc{
            .size         = sizeof(vertices),
            .usage        = vbUsage,
            .memory_usage = gfx::MemoryUsage::GpuOnly
        });

        constexpr std::array<GpuUiPrimitive, 3> uiPrimitivesTemplate{
            GpuUiPrimitive{
                .bounds       = {32.0f, 32.0f, 256.0f, 256.0f},
                .clipRect     = {0.0f, 0.0f, 640.0f, 360.0f},
                .color        = {1.0f, 1.0f, 1.0f, 1.0f},
                .p0p1         = {0.0f, 0.0f, 1.0f, 1.0f},
                .p2p3         = {0.0f, 0.0f, 0.0f, 0.0f},
                .kind         = 5u, // ViewportTexture
                .textureIndex = 0u,
                .cornerRadius = 0.0f,
                .thickness    = 1.0f
            },
            GpuUiPrimitive{
                .bounds       = {320.0f, 64.0f, 220.0f, 100.0f},
                .clipRect     = {0.0f, 0.0f, 640.0f, 360.0f},
                .color        = {0.25f, 0.45f, 0.85f, 0.85f},
                .p0p1         = {0.0f, 0.0f, 0.0f, 0.0f},
                .p2p3         = {0.0f, 0.0f, 0.0f, 0.0f},
                .kind         = 1u, // RoundedRect
                .textureIndex = 0u,
                .cornerRadius = 8.0f,
                .thickness    = 1.0f
            },
            GpuUiPrimitive{
                .bounds       = {0.0f, 0.0f, 0.0f, 0.0f},
                .clipRect     = {0.0f, 0.0f, 640.0f, 360.0f},
                .color        = {0.9f, 0.9f, 0.2f, 1.0f},
                .p0p1         = {320.0f, 220.0f, 400.0f, 200.0f},
                .p2p3         = {460.0f, 300.0f, 540.0f, 260.0f},
                .kind         = 3u, // BezierEdge
                .textureIndex = 0u,
                .cornerRadius = 0.0f,
                .thickness    = 2.0f
            }
        };
        std::array<GpuUiPrimitive, 3> uiPrimitives = uiPrimitivesTemplate;
        uiPrimitives[0].textureIndex               = offscreenBindlessIdx;

        const base::Flags<gfx::BufferUsageFlag> uiBufUsage =
            base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::Storage} | gfx::BufferUsageFlag::DeviceAddress;
        const auto uiBufResult = device.createBuffer(gfx::BufferDesc{
            .size                = sizeof(uiPrimitives),
            .usage               = uiBufUsage,
            .memory_usage        = gfx::MemoryUsage::CpuToGpu,
            .persistently_mapped = true
        });

        ARU_EXPECT(vbResult.has_value());
        ARU_EXPECT(uiBufResult.has_value());
        if (!vbResult.has_value() || !uiBufResult.has_value()) {
            if (vbResult.has_value()) {
                static_cast<void>(device.destroyBuffer(vbResult.value()));
            }
            if (uiBufResult.has_value()) {
                static_cast<void>(device.destroyBuffer(uiBufResult.value()));
            }
            static_cast<void>(device.destroyPipeline(uiPipeline));
            static_cast<void>(device.destroyPipeline(triPipeline));
            static_cast<void>(device.unregisterBindlessTexture(offscreenBindlessIdx));
            static_cast<void>(device.destroyImage(offscreenImg));
            static_cast<void>(device.destroySampler(linearSampler));
            return;
        }

        const gfx::BufferHandle vertexBuffer = vbResult.value();
        const gfx::BufferHandle uiPrimBuffer = uiBufResult.value();

        ARU_EXPECT(device.uploadBufferData(vertexBuffer, 0u, std::as_bytes(std::span{vertices})).has_value());
        ARU_EXPECT(device.writeBuffer(uiPrimBuffer, 0u, std::as_bytes(std::span{uiPrimitives})).has_value());

        const auto vbInfo = device.bufferInfo(vertexBuffer);
        const auto uiInfo = device.bufferInfo(uiPrimBuffer);
        ARU_EXPECT(vbInfo.has_value());
        ARU_EXPECT(uiInfo.has_value());
        const uint64_t vbAddress = vbInfo.has_value() ? vbInfo.value().device_address : 0u;
        const uint64_t uiAddress = uiInfo.has_value() ? uiInfo.value().device_address : 0u;
        ARU_EXPECT(vbAddress != uint64_t{0u});
        ARU_EXPECT(uiAddress != uint64_t{0u});

        auto frameTimelineResult = device.createTimelineSemaphore(0u);
        auto poolResult          = device.createCommandPool();
        auto acquireSemResult    = device.createBinarySemaphore();
        ARU_EXPECT(frameTimelineResult.has_value());
        ARU_EXPECT(poolResult.has_value());
        ARU_EXPECT(acquireSemResult.has_value());

        if (frameTimelineResult.has_value() && poolResult.has_value() && acquireSemResult.has_value()) {
            auto  frame_timeline_owner = std::move(frameTimelineResult.value());
            auto& frameTimeline        = *frame_timeline_owner;
            auto  pool_owner           = std::move(poolResult.value());
            auto& pool                 = *pool_owner;
            auto  acquire_sem_owner    = std::move(acquireSemResult.value());
            auto& acquireSemaphore     = *acquire_sem_owner;
            auto  cmdResult            = pool.allocateCommandBuffer();
            ARU_EXPECT(cmdResult.has_value());

            if (cmdResult.has_value()) {
                auto                      cmd_owner = std::move(cmdResult.value());
                const gfx::CommandBuffer& cmd       = *cmd_owner;
                bool                      presented = false;
                for (uint32_t attempt = 0u; attempt < 4u && !presented; ++attempt) {
                    ctx.pollEvents();
                    auto acquireResult = swapchain.acquireNextImage(acquireSemaphore);
                    ARU_EXPECT(acquireResult.has_value());
                    if (!acquireResult.has_value()) {
                        break;
                    }
                    const gfx::AcquiredImage acquired = acquireResult.value();
                    if (acquired.status == gfx::SwapchainStatus::OutOfDate) {
                        ARU_EXPECT(swapchain.recreate(swapchainDesc).has_value());
                        continue;
                    }

                    auto renderFinishedResult = swapchain.renderFinishedSemaphore(acquired.image_index);
                    ARU_EXPECT(renderFinishedResult.has_value());
                    if (!renderFinishedResult.has_value()) {
                        break;
                    }
                    const gfx::BinarySemaphore& renderFinished = renderFinishedResult.value().get();

                    ARU_EXPECT(pool.reset().has_value());
                    ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());

                    // Pass 1: Render triangle into offscreen 128x128 image
                    ARU_EXPECT(cmd.transitionImage(offscreenImg, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());
                    ARU_EXPECT(cmd.beginRendering(offscreenImg, gfx::ColorAttachmentDesc{
                        .load_op     = gfx::LoadOp::Clear,
                        .store_op    = gfx::StoreOp::Store,
                        .clear_color = gfx::ClearColor{0.05f, 0.08f, 0.14f, 1.0f}
                    }).has_value());
                    cmd.setViewport(gfx::Viewport{0.0f, 0.0f, 128.0f, 128.0f, 0.0f, 1.0f});
                    cmd.setScissor(gfx::Rect2D{0, 0, 128u, 128u});
                    ARU_EXPECT(cmd.bindGraphicsPipeline(triPipeline).has_value());
                    const TrianglePushConstants triPc{
                        .vertexBufferAddress = vbAddress,
                        .time                = 0.5f,
                        .aspectRatio         = 1.0f
                    };
                    ARU_EXPECT(cmd.pushConstants(triPipeline, gfx::ShaderStageFlag::Vertex, 0u, std::as_bytes(std::span{&triPc, 1u})).has_value());
                    cmd.draw(3u);
                    cmd.endRendering();
                    ARU_EXPECT(cmd.transitionImage(offscreenImg, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ShaderReadOnly).has_value());

                    // Pass 2: Render bindless UI primitives onto swapchain
                    const gfx::Extent2D extent = swapchain.extent();
                    ARU_EXPECT(cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());
                    ARU_EXPECT(cmd.beginSwapchainRendering(swapchain, acquired.image_index, gfx::ColorAttachmentDesc{
                        .load_op     = gfx::LoadOp::Clear,
                        .store_op    = gfx::StoreOp::Store,
                        .clear_color = gfx::ClearColor{0.1f, 0.1f, 0.12f, 1.0f}
                    }).has_value());
                    cmd.setViewport(gfx::Viewport{0.0f, 0.0f, static_cast<float>(extent.width), static_cast<float>(extent.height), 0.0f, 1.0f});
                    cmd.setScissor(gfx::Rect2D{0, 0, extent.width, extent.height});
                    ARU_EXPECT(cmd.bindGraphicsPipeline(uiPipeline).has_value());
                    const UiPushConstants uiPc{
                        .primitivesAddress = uiAddress,
                        .viewportWidth     = static_cast<float>(extent.width),
                        .viewportHeight    = static_cast<float>(extent.height)
                    };
                    ARU_EXPECT(cmd.pushConstants(uiPipeline, gfx::ShaderStageFlag::AllGraphics, 0u, std::as_bytes(std::span{&uiPc, 1u})).has_value());
                    cmd.draw(static_cast<uint32_t>(uiPrimitives.size()) * 6u);
                    cmd.endRendering();
                    ARU_EXPECT(cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc).has_value());
                    ARU_EXPECT(cmd.end().has_value());

                    const std::array<const gfx::CommandBuffer*, 1> cmdSpan{&cmd};
                    const std::array<gfx::BinarySemaphoreOp, 1>    waitBinary{
                        gfx::BinarySemaphoreOp{
                            .semaphore = &acquireSemaphore,
                            .stage     = gfx::PipelineStageFlag::ColorAttachmentOutput
                        }
                    };
                    const std::array<gfx::BinarySemaphoreOp, 1> signalBinary{
                        gfx::BinarySemaphoreOp{
                            .semaphore = &renderFinished,
                            .stage     = gfx::PipelineStageFlag::AllCommands
                        }
                    };
                    const std::array<gfx::TimelineSemaphoreOp, 1> signalTimeline{
                        gfx::TimelineSemaphoreOp{
                            .semaphore = &frameTimeline,
                            .value     = 1u,
                            .stage     = gfx::PipelineStageFlag::AllCommands
                        }
                    };

                    const auto submitResult = graphicsQueue.submit(gfx::QueueSubmitDesc{
                        .command_buffers            = std::span{cmdSpan},
                        .wait_binary_semaphores     = std::span{waitBinary},
                        .signal_binary_semaphores   = std::span{signalBinary},
                        .signal_timeline_semaphores = std::span{signalTimeline}
                    });
                    ARU_EXPECT(submitResult.has_value());
                    if (!submitResult.has_value()) {
                        break;
                    }

                    const std::array<const gfx::BinarySemaphore*, 1> presentWaits{&renderFinished};
                    const auto presentResult = presentQueue.present(gfx::QueuePresentDesc{
                        .swapchain       = &swapchain,
                        .image_index     = acquired.image_index,
                        .wait_semaphores = std::span{presentWaits}
                    });
                    ARU_EXPECT(presentResult.has_value());
                    presented = presentResult.has_value();
                }
                ARU_EXPECT(presented);
                ARU_EXPECT(device.waitIdle().has_value());
            }
        }

        ARU_EXPECT(device.waitIdle().has_value());
        ARU_EXPECT(device.unregisterBindlessTexture(offscreenBindlessIdx));
        ARU_EXPECT(device.destroyImage(offscreenImg));
        ARU_EXPECT(device.destroySampler(linearSampler));
        ARU_EXPECT(device.destroyPipeline(uiPipeline));
        ARU_EXPECT(device.destroyPipeline(triPipeline));
        ARU_EXPECT(device.destroyBuffer(uiPrimBuffer));
        ARU_EXPECT(device.destroyBuffer(vertexBuffer));

        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.samplerCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bindlessTextureCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{0u});

        std::println(
            "  [info] bindless offscreen images={} samplers={} bindless={} pipelines={} shaders={} buffers={} pending={} allocations={} validationErrors={} validationWarnings={}",
            device.imageCount(),
            device.samplerCount(),
            device.bindlessTextureCount(),
            device.pipelineCount(),
            device.shaderCount(),
            device.bufferCount(),
            device.pendingDestructionCount(),
            device.memoryStats().allocation_count,
            inst.validationErrorCount(),
            inst.validationWarningCount()
        );
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("graphics.Depth attachment, image transitions, and pipeline state") {
    const std::vector<uint32_t> triSpirv = loadTriangleSpirv();
    ARU_EXPECT(!triSpirv.empty());
    if (triSpirv.empty()) {
        return;
    }

    static_assert(gfx::isDepthFormat(gfx::Format::D32Sfloat));
    static_assert(!gfx::isStencilFormat(gfx::Format::D32Sfloat));
    static_assert(gfx::isDepthFormat(gfx::Format::D24UnormS8Uint));
    static_assert(gfx::isStencilFormat(gfx::Format::D24UnormS8Uint));
    static_assert(!gfx::isDepthFormat(gfx::Format::R8G8B8A8Unorm));
    static_assert(!gfx::isStencilFormat(gfx::Format::R8G8B8A8Unorm));

    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaGraphicsDepthTestHidden",
        .extent = win::WindowExtent{256u, 256u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }
    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        auto instResult = gfx::createInstance(gfx::InstanceDesc{
            .application_name          = "ArunimestaGraphicsDepthTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        });
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }
        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surfaceResult.value());
        auto& surface       = *surface_owner;

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        auto deviceResult = inst.createDevice(gfx::DeviceDesc{
            .adapter_index                    = adapterResult->get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        }, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        auto  device_owner = std::move(deviceResult.value());
        auto& device       = *device_owner;

        const auto gfxQueueResult = device.graphicsQueue();
        ARU_EXPECT(gfxQueueResult.has_value());
        if (!gfxQueueResult.has_value()) {
            return;
        }
        const gfx::Queue& graphicsQueue = gfxQueueResult.value().get();

        // Validation error paths on createImage()
        const auto colorWithDepthUsage = device.createImage(gfx::ImageDesc{
            .extent = gfx::Extent2D{128u, 128u},
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
        });
        ARU_EXPECT(!colorWithDepthUsage.has_value());
        if (!colorWithDepthUsage.has_value()) {
            ARU_EXPECT_EQ(colorWithDepthUsage.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto depthWithColorUsage = device.createImage(gfx::ImageDesc{
            .extent = gfx::Extent2D{128u, 128u},
            .format = gfx::Format::D32Sfloat,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment}
        });
        ARU_EXPECT(!depthWithColorUsage.has_value());
        if (!depthWithColorUsage.has_value()) {
            ARU_EXPECT_EQ(depthWithColorUsage.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto depthWithoutDsUsage = device.createImage(gfx::ImageDesc{
            .extent = gfx::Extent2D{128u, 128u},
            .format = gfx::Format::D32Sfloat,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::Sampled}
        });
        ARU_EXPECT(!depthWithoutDsUsage.has_value());
        if (!depthWithoutDsUsage.has_value()) {
            ARU_EXPECT_EQ(depthWithoutDsUsage.error().code, base::ErrorCode::InvalidArgument);
        }

        // Create D32Sfloat depth attachment image
        constexpr gfx::Extent2D extent{128u, 128u};
        const auto              depth32Result = device.createImage(gfx::ImageDesc{
            .extent = extent,
            .format = gfx::Format::D32Sfloat,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
        });
        ARU_EXPECT(depth32Result.has_value());
        if (!depth32Result.has_value()) {
            return;
        }
        const gfx::ImageHandle depth32 = depth32Result.value();
        ARU_EXPECT(device.isImageAlive(depth32));
        const auto depth32Info = device.imageInfo(depth32);
        ARU_EXPECT(depth32Info.has_value());
        if (depth32Info.has_value()) {
            ARU_EXPECT(gfx::isDepthFormat(depth32Info->format));
            ARU_EXPECT(!gfx::isStencilFormat(depth32Info->format));
            ARU_EXPECT_EQ(depth32Info->bytes_per_pixel, uint32_t{4u});
        }

        // uploadImageData() on depth image must fail with InvalidArgument
        const std::array<std::byte, 4> dummyPixel{};
        const auto                     uploadDepthResult = device.uploadImageData(depth32, std::span{dummyPixel});
        ARU_EXPECT(!uploadDepthResult.has_value());
        if (!uploadDepthResult.has_value()) {
            ARU_EXPECT_EQ(uploadDepthResult.error().code, base::ErrorCode::InvalidArgument);
        }

        // Create D24UnormS8Uint depth-stencil image (and sampled+depth view creation test)
        const auto depth24s8Result = device.createImage(gfx::ImageDesc{
            .extent = extent,
            .format = gfx::Format::D24UnormS8Uint,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
        });
        gfx::ImageHandle depth24s8{};
        if (depth24s8Result.has_value()) {
            depth24s8 = depth24s8Result.value();
            ARU_EXPECT(device.isImageAlive(depth24s8));
            const auto info24 = device.imageInfo(depth24s8);
            ARU_EXPECT(info24.has_value());
            if (info24.has_value()) {
                ARU_EXPECT(gfx::isDepthFormat(info24->format));
                ARU_EXPECT(gfx::isStencilFormat(info24->format));
                ARU_EXPECT_EQ(info24->bytes_per_pixel, uint32_t{4u});
            }
        }
        else {
            std::println("  [info] D24UnormS8Uint attachment creation skipped: {}", depth24s8Result.error().message);
        }

        const auto depth24s8SampledResult = device.createImage(gfx::ImageDesc{
            .extent = extent,
            .format = gfx::Format::D24UnormS8Uint,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::Sampled} | gfx::ImageUsageFlag::DepthStencilAttachment
        });
        if (depth24s8SampledResult.has_value()) {
            ARU_EXPECT(device.isImageAlive(depth24s8SampledResult.value()));
            ARU_EXPECT(device.destroyImage(depth24s8SampledResult.value()));
        }
        else {
            std::println("  [info] D24UnormS8Uint Sampled|DepthStencil view creation skipped: {}", depth24s8SampledResult.error().message);
        }

        // Matching color target, mismatched depth target, and transfer-only color target
        const auto colorResult = device.createImage(gfx::ImageDesc{
            .extent = extent,
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment} | gfx::ImageUsageFlag::Sampled
        });
        const auto mismatchDepthResult = device.createImage(gfx::ImageDesc{
            .extent = gfx::Extent2D{64u, 64u},
            .format = gfx::Format::D32Sfloat,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
        });
        const auto transferOnlyColorResult = device.createImage(gfx::ImageDesc{
            .extent = extent,
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::TransferDst}
        });

        ARU_EXPECT(colorResult.has_value());
        ARU_EXPECT(mismatchDepthResult.has_value());
        ARU_EXPECT(transferOnlyColorResult.has_value());

        if (colorResult.has_value() && mismatchDepthResult.has_value() && transferOnlyColorResult.has_value()) {
            const gfx::ImageHandle colorImg        = colorResult.value();
            const gfx::ImageHandle mismatchDepth   = mismatchDepthResult.value();
            const gfx::ImageHandle transferOnlyImg = transferOnlyColorResult.value();

            auto poolRes = device.createCommandPool();
            auto semRes  = device.createTimelineSemaphore(0u);
            ARU_EXPECT(poolRes.has_value() && semRes.has_value());
            if (poolRes.has_value() && semRes.has_value()) {
                auto  pool_owner     = std::move(poolRes.value());
                auto& pool           = *pool_owner;
                auto  timeline_owner = std::move(semRes.value());
                auto& timeline       = *timeline_owner;
                auto  cmdRes         = pool.allocateCommandBuffer();
                ARU_EXPECT(cmdRes.has_value());
                if (cmdRes.has_value()) {
                    auto                      cmd_owner = std::move(cmdRes.value());
                    const gfx::CommandBuffer& cmd       = *cmd_owner;
                    ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());

                    const gfx::ColorAttachmentDesc colorDesc{
                        .load_op     = gfx::LoadOp::Clear,
                        .store_op    = gfx::StoreOp::Store,
                        .clear_color = {0.1f, 0.2f, 0.3f, 1.0f}
                    };
                    const gfx::DepthAttachmentDesc depthDesc{
                        .load_op     = gfx::LoadOp::Clear,
                        .store_op    = gfx::StoreOp::DontCare,
                        .clear_value = {.depth = 1.0f, .stencil = 0u}
                    };

                    // beginRendering validation checks before any valid render pass begins
                    const auto transferOnlyErr = cmd.beginRendering(transferOnlyImg, colorDesc);
                    ARU_EXPECT(!transferOnlyErr.has_value());
                    if (!transferOnlyErr.has_value()) {
                        ARU_EXPECT_EQ(transferOnlyErr.error().code, base::ErrorCode::InvalidArgument);
                    }

                    const auto nonDepthErr = cmd.beginRendering(colorImg, colorDesc, colorImg, depthDesc);
                    ARU_EXPECT(!nonDepthErr.has_value());
                    if (!nonDepthErr.has_value()) {
                        ARU_EXPECT_EQ(nonDepthErr.error().code, base::ErrorCode::InvalidArgument);
                    }

                    const auto invalidDepthErr = cmd.beginRendering(colorImg, colorDesc, gfx::ImageHandle{}, depthDesc);
                    ARU_EXPECT(!invalidDepthErr.has_value());
                    if (!invalidDepthErr.has_value()) {
                        ARU_EXPECT_EQ(invalidDepthErr.error().code, base::ErrorCode::InvalidHandle);
                    }

                    const auto mismatchExtentErr = cmd.beginRendering(colorImg, colorDesc, mismatchDepth, depthDesc);
                    ARU_EXPECT(!mismatchExtentErr.has_value());
                    if (!mismatchExtentErr.has_value()) {
                        ARU_EXPECT_EQ(mismatchExtentErr.error().code, base::ErrorCode::InvalidArgument);
                    }

                    // Valid transitions and dynamic rendering with D32Sfloat depth attachment
                    ARU_EXPECT(cmd.transitionImage(colorImg, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());
                    ARU_EXPECT(cmd.transitionImage(depth32, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment).has_value());
                    ARU_EXPECT(cmd.beginRendering(colorImg, colorDesc, depth32, depthDesc).has_value());
                    cmd.endRendering();

                    // Optional D24UnormS8Uint depth-stencil dynamic rendering pass
                    if (depth24s8.isValid()) {
                        ARU_EXPECT(cmd.transitionImage(depth24s8, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment).has_value());
                        ARU_EXPECT(cmd.beginRendering(colorImg, gfx::ColorAttachmentDesc{
                            .load_op     = gfx::LoadOp::Load,
                            .store_op    = gfx::StoreOp::Store,
                            .clear_color = {0.0f, 0.0f, 0.0f, 1.0f}
                        }, depth24s8, depthDesc).has_value());
                        cmd.endRendering();
                    }

                    ARU_EXPECT(cmd.end().has_value());

                    const std::array<const gfx::CommandBuffer*, 1> cmdSpan{&cmd};
                    const std::array<gfx::TimelineSemaphoreOp, 1>  signalTimeline{
                        gfx::TimelineSemaphoreOp{
                            .semaphore = &timeline,
                            .value     = 1u,
                            .stage     = gfx::PipelineStageFlag::AllCommands
                        }
                    };
                    ARU_EXPECT(graphicsQueue.submit(gfx::QueueSubmitDesc{
                        .command_buffers            = std::span{cmdSpan},
                        .signal_timeline_semaphores = std::span{signalTimeline}
                    }).has_value());
                    ARU_EXPECT(timeline.wait(1u).has_value());
                    cmd_owner.reset();
                }

                ARU_EXPECT(device.waitIdle().has_value());
                pool_owner.reset();
                timeline_owner.reset();
            }
        }

        // Graphics pipeline with depth_attachment_format = D32Sfloat, depth_test_enable = true, depth_write_enable = false, CompareOp::Less
        const auto triShaderResult = device.createShader(gfx::ShaderDesc{.spirv_words = std::span{triSpirv}});
        ARU_EXPECT(triShaderResult.has_value());
        if (triShaderResult.has_value()) {
            const std::array<gfx::Format, 1>            colorFormats{gfx::Format::R8G8B8A8Unorm};
            const std::array<gfx::PushConstantRange, 1> triPcRanges{
                gfx::PushConstantRange{
                    .stages = gfx::ShaderStageFlag::Vertex,
                    .offset = 0u,
                    .size   = static_cast<uint32_t>(sizeof(TrianglePushConstants))
                }
            };
            const auto depthPipeResult = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
                .vertex_stage             = gfx::ShaderStageDesc{.shader = triShaderResult.value(), .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
                .fragment_stage           = gfx::ShaderStageDesc{.shader = triShaderResult.value(), .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
                .color_attachment_formats = std::span{colorFormats},
                .depth_attachment_format  = gfx::Format::D32Sfloat,
                .push_constant_ranges     = std::span{triPcRanges},
                .topology                 = gfx::PrimitiveTopology::TriangleList,
                .polygon_mode             = gfx::PolygonMode::Fill,
                .cull_mode                = gfx::CullMode::Back,
                .front_face               = gfx::FrontFace::CounterClockwise,
                .blend_mode               = gfx::BlendMode::Opaque,
                .use_bindless_textures    = false,
                .depth_test_enable        = true,
                .depth_write_enable       = false,
                .depth_compare_op         = gfx::CompareOp::Less
            });
            ARU_EXPECT(device.destroyShader(triShaderResult.value()));
            ARU_EXPECT(depthPipeResult.has_value());
            if (depthPipeResult.has_value()) {
                ARU_EXPECT(device.destroyPipeline(depthPipeResult.value()));
            }
        }

        if (transferOnlyColorResult.has_value()) {
            ARU_EXPECT(device.destroyImage(transferOnlyColorResult.value()));
        }
        if (mismatchDepthResult.has_value()) {
            ARU_EXPECT(device.destroyImage(mismatchDepthResult.value()));
        }
        if (colorResult.has_value()) {
            ARU_EXPECT(device.destroyImage(colorResult.value()));
        }
        if (depth24s8.isValid()) {
            ARU_EXPECT(device.destroyImage(depth24s8));
        }
        ARU_EXPECT(device.destroyImage(depth32));

        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("graphics.Defensive out-of-order parent teardown") {
    // Case 1: Device destroyed while Swapchain, CommandPool, CommandBuffer, BinarySemaphore, and TimelineSemaphore are still held.
    {
        auto ctx_result = win::createContext();
        ARU_EXPECT(ctx_result.has_value());
        if (!ctx_result.has_value()) {
            return;
        }
        auto ctx_owner = std::move(ctx_result.value());

        auto win_result = ctx_owner->createWindow(win::WindowDesc{
            .title  = "ArunimestaOutOfOrderDeviceTest",
            .extent = win::WindowExtent{320u, 240u},
            .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
        });
        ARU_EXPECT(win_result.has_value());
        if (!win_result.has_value()) {
            return;
        }
        auto win_owner = std::move(win_result.value());

        auto inst_result = gfx::createInstance(gfx::InstanceDesc{
            .application_name          = "ArunimestaOutOfOrderTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        });
        ARU_EXPECT(inst_result.has_value());
        if (!inst_result.has_value()) {
            return;
        }
        auto inst_owner = std::move(inst_result.value());

        auto surface_result = inst_owner->createSurface(win_owner->nativeSurfaceHandle());
        ARU_EXPECT(surface_result.has_value());
        if (!surface_result.has_value()) {
            return;
        }
        auto surface_owner = std::move(surface_result.value());

        auto adapter_result = inst_owner->selectBestAdapter(gfx::AdapterPreference::HighPerformance, surface_owner.get());
        ARU_EXPECT(adapter_result.has_value());
        if (!adapter_result.has_value()) {
            return;
        }

        auto device_result = inst_owner->createDevice(gfx::DeviceDesc{
            .adapter_index = adapter_result.value().get().info().adapter_index
        }, surface_owner.get());
        ARU_EXPECT(device_result.has_value());
        if (!device_result.has_value()) {
            return;
        }
        auto device_owner = std::move(device_result.value());

        auto swapchain_result = device_owner->createSwapchain(*surface_owner, gfx::SwapchainDesc{.desired_extent = gfx::Extent2D{320u, 240u}});
        auto pool_result      = device_owner->createCommandPool();
        auto binary_result    = device_owner->createBinarySemaphore();
        auto timeline_result  = device_owner->createTimelineSemaphore(0u);
        ARU_EXPECT(swapchain_result.has_value() && pool_result.has_value() && binary_result.has_value() && timeline_result.has_value());
        if (!swapchain_result.has_value() || !pool_result.has_value() || !binary_result.has_value() || !timeline_result.has_value()) {
            return;
        }
        auto swapchain_owner = std::move(swapchain_result.value());
        auto pool_owner      = std::move(pool_result.value());
        auto binary_owner    = std::move(binary_result.value());
        auto timeline_owner  = std::move(timeline_result.value());
        auto cmd_result      = pool_owner->allocateCommandBuffer();
        ARU_EXPECT(cmd_result.has_value());
        if (!cmd_result.has_value()) {
            return;
        }
        auto cmd_owner = std::move(cmd_result.value());

        // Deliberately reset parent Device BEFORE children.
        device_owner.reset();
        ARU_EXPECT(!swapchain_owner->isValid());
        ARU_EXPECT(!pool_owner->isValid());
        ARU_EXPECT(!binary_owner->isValid());
        ARU_EXPECT(!timeline_owner->isValid());

        cmd_owner.reset();
        pool_owner.reset();
        timeline_owner.reset();
        binary_owner.reset();
        swapchain_owner.reset();
        surface_owner.reset();

        ARU_EXPECT_EQ(inst_owner->validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst_owner->validationWarningCount(), uint64_t{0u});
        inst_owner.reset();
        win_owner.reset();
        ctx_owner.reset();
    }

    // Case 2: Instance destroyed while Device and Surface (and their children) are still held.
    {
        auto ctx_result = win::createContext();
        ARU_EXPECT(ctx_result.has_value());
        if (!ctx_result.has_value()) {
            return;
        }
        auto ctx_owner = std::move(ctx_result.value());

        auto win_result = ctx_owner->createWindow(win::WindowDesc{
            .title  = "ArunimestaOutOfOrderInstanceTest",
            .extent = win::WindowExtent{320u, 240u},
            .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
        });
        ARU_EXPECT(win_result.has_value());
        if (!win_result.has_value()) {
            return;
        }
        auto win_owner = std::move(win_result.value());

        auto inst_result = gfx::createInstance(gfx::InstanceDesc{
            .application_name          = "ArunimestaOutOfOrderInstanceTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        });
        ARU_EXPECT(inst_result.has_value());
        if (!inst_result.has_value()) {
            return;
        }
        auto inst_owner = std::move(inst_result.value());

        auto surface_result = inst_owner->createSurface(win_owner->nativeSurfaceHandle());
        ARU_EXPECT(surface_result.has_value());
        if (!surface_result.has_value()) {
            return;
        }
        auto surface_owner = std::move(surface_result.value());

        auto adapter_result = inst_owner->selectBestAdapter(gfx::AdapterPreference::HighPerformance, surface_owner.get());
        ARU_EXPECT(adapter_result.has_value());
        if (!adapter_result.has_value()) {
            return;
        }

        auto device_result = inst_owner->createDevice(gfx::DeviceDesc{
            .adapter_index = adapter_result.value().get().info().adapter_index
        }, surface_owner.get());
        ARU_EXPECT(device_result.has_value());
        if (!device_result.has_value()) {
            return;
        }
        auto device_owner = std::move(device_result.value());

        // Deliberately reset Instance BEFORE Device and Surface.
        inst_owner.reset();
        ARU_EXPECT(!surface_owner->isValid());

        device_owner.reset();
        surface_owner.reset();
        win_owner.reset();
        ctx_owner.reset();
    }
}

ARU_TEST("graphics.Depth-only pipeline, depth bias, and beginDepthRendering") {
    auto ctx_res = win::createContext();
    ARU_EXPECT(ctx_res.has_value());
    if (!ctx_res.has_value()) {
        return;
    }
    auto ctx_owner = std::move(ctx_res.value());

    auto win_res = ctx_owner->createWindow(win::WindowDesc{
        .title  = "ArunimestaDepthOnlyPipelineTest",
        .extent = win::WindowExtent{320u, 240u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(win_res.has_value());
    if (!win_res.has_value()) {
        return;
    }
    auto win_owner = std::move(win_res.value());

    {
        auto inst_res = gfx::createInstance(gfx::InstanceDesc{
            .application_name          = "ArunimestaDepthOnlyPipelineTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        });
        ARU_EXPECT(inst_res.has_value());
        if (!inst_res.has_value()) {
            return;
        }
        auto  inst_owner = std::move(inst_res.value());
        auto& inst       = *inst_owner;

        auto surface_res = inst.createSurface(win_owner->nativeSurfaceHandle());
        ARU_EXPECT(surface_res.has_value());
        if (!surface_res.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surface_res.value());
        auto& surface       = *surface_owner;

        auto adapter_res = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapter_res.has_value());
        if (!adapter_res.has_value()) {
            return;
        }
        auto device_res = inst.createDevice(gfx::DeviceDesc{
            .adapter_index = adapter_res.value().get().info().adapter_index
        }, &surface);
        ARU_EXPECT(device_res.has_value());
        if (!device_res.has_value()) {
            return;
        }
        auto  device_owner = std::move(device_res.value());
        auto& device       = *device_owner;

        auto gfx_q_res = device.graphicsQueue();
        ARU_EXPECT(gfx_q_res.has_value());
        if (!gfx_q_res.has_value()) {
            return;
        }
        const auto& gfx_queue = gfx_q_res.value().get();

        const auto shadow_spirv = loadShadow3dSpirv();
        ARU_EXPECT(!shadow_spirv.empty());
        if (shadow_spirv.empty()) {
            return;
        }

        auto shader_res = device.createShader(gfx::ShaderDesc{.spirv_words = std::span{shadow_spirv}});
        ARU_EXPECT(shader_res.has_value());
        if (!shader_res.has_value()) {
            return;
        }
        const auto shader = *shader_res;

        // Invalid: neither color nor depth format.
        auto empty_attach_res = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage = {.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"}
        });
        ARU_EXPECT(!empty_attach_res.has_value());

        // Invalid: non-finite depth bias factor.
        auto bad_bias_res = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage               = {.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage             = {.shader = {}, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats   = {},
            .depth_attachment_format    = gfx::Format::D32Sfloat,
            .depth_bias_enable          = true,
            .depth_bias_constant_factor = std::numeric_limits<float>::quiet_NaN()
        });
        ARU_EXPECT(!bad_bias_res.has_value());

        // Valid depth-only vertex-stage pipeline with depth bias.
        const auto push_ranges = std::array<gfx::PushConstantRange, 1>{
            gfx::PushConstantRange{
                .stages = gfx::ShaderStageFlag::Vertex,
                .offset = 0u,
                .size   = 32u
            }
        };
        auto pipe_res = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
            .vertex_stage               = {.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage             = {.shader = {}, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats   = {},
            .depth_attachment_format    = gfx::Format::D32Sfloat,
            .push_constant_ranges       = push_ranges,
            .topology                   = gfx::PrimitiveTopology::TriangleList,
            .polygon_mode               = gfx::PolygonMode::Fill,
            .cull_mode                  = gfx::CullMode::None,
            .front_face                 = gfx::FrontFace::CounterClockwise,
            .blend_mode                 = gfx::BlendMode::Opaque,
            .use_bindless_textures      = false,
            .depth_test_enable          = true,
            .depth_write_enable         = true,
            .depth_compare_op           = gfx::CompareOp::LessOrEqual,
            .depth_bias_enable          = true,
            .depth_bias_constant_factor = 1.75f,
            .depth_bias_slope_factor    = 2.5f
        });
        static_cast<void>(device.destroyShader(shader));
        ARU_EXPECT(pipe_res.has_value());
        if (!pipe_res.has_value()) {
            return;
        }
        const auto pipe = *pipe_res;

        constexpr auto depth_extent = gfx::Extent2D{.width = 256u, .height = 256u};
        auto depth_res = device.createImage(gfx::ImageDesc{
            .extent = depth_extent,
            .format = gfx::Format::D32Sfloat,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment} | gfx::ImageUsageFlag::Sampled
        });
        auto pool_res = device.createCommandPool();
        auto sem_res  = device.createTimelineSemaphore(0u);
        ARU_EXPECT(depth_res.has_value() && pool_res.has_value() && sem_res.has_value());
        if (!depth_res.has_value() || !pool_res.has_value() || !sem_res.has_value()) {
            static_cast<void>(device.destroyPipeline(pipe));
            return;
        }
        const auto depth_img  = *depth_res;
        auto       pool_owner = std::move(*pool_res);
        auto       sem_owner  = std::move(*sem_res);
        auto       cmd_res    = pool_owner->allocateCommandBuffer();
        ARU_EXPECT(cmd_res.has_value());
        if (cmd_res.has_value()) {
            auto  cmd_owner = std::move(*cmd_res);
            auto& cmd       = *cmd_owner;
            ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
            ARU_EXPECT(cmd.transitionImage(depth_img, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment).has_value());
            ARU_EXPECT(cmd.beginDepthRendering(depth_img, gfx::DepthAttachmentDesc{
                .load_op     = gfx::LoadOp::Clear,
                .store_op    = gfx::StoreOp::Store,
                .clear_value = {.depth = 1.0f, .stencil = 0u}
            }).has_value());
            cmd.setViewport(gfx::Viewport{.x = 0.0f, .y = 0.0f, .width = 256.0f, .height = 256.0f, .min_depth = 0.0f, .max_depth = 1.0f});
            cmd.setScissor(gfx::Rect2D{.x = 0, .y = 0, .width = 256u, .height = 256u});
            ARU_EXPECT(cmd.bindGraphicsPipeline(pipe).has_value());
            cmd.endRendering();
            ARU_EXPECT(cmd.transitionImage(depth_img, gfx::ImageLayout::DepthStencilAttachment, gfx::ImageLayout::ShaderReadOnly).has_value());
            ARU_EXPECT(cmd.transitionImage(depth_img, gfx::ImageLayout::ShaderReadOnly, gfx::ImageLayout::DepthStencilAttachment).has_value());
            ARU_EXPECT(cmd.end().has_value());

            const auto cmds = std::array<const gfx::CommandBuffer*, 1>{&cmd};
            const auto sig  = std::array<gfx::TimelineSemaphoreOp, 1>{
                gfx::TimelineSemaphoreOp{.semaphore = sem_owner.get(), .value = 1u, .stage = gfx::PipelineStageFlag::AllCommands}
            };
            ARU_EXPECT(gfx_queue.submit(gfx::QueueSubmitDesc{
                .command_buffers            = cmds,
                .signal_timeline_semaphores = sig
            }).has_value());
            ARU_EXPECT(sem_owner->wait(1u).has_value());
            cmd_owner.reset();
        }

        ARU_EXPECT(device.waitIdle().has_value());
        sem_owner.reset();
        pool_owner.reset();
        static_cast<void>(device.destroyImage(depth_img));
        static_cast<void>(device.destroyPipeline(pipe));

        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("graphics.PipelineCache save, load, and pipeline creation round-trip") {
    const auto spirv = loadTriangleSpirv();
    ARU_EXPECT(!spirv.empty());
    if (spirv.empty()) {
        return;
    }

    auto inst_res = gfx::createInstance(gfx::InstanceDesc{
        .application_name          = "ArunimestaPipelineCacheTest",
        .validation                = gfx::ValidationMode::Enabled,
        .require_validation        = false,
        .enable_surface_extensions = true
    });
    ARU_EXPECT(inst_res.has_value());
    if (!inst_res.has_value()) {
        return;
    }
    auto  inst_owner = std::move(*inst_res);
    auto& inst       = *inst_owner;
    auto  adp_res    = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, nullptr);
    ARU_EXPECT(adp_res.has_value());
    if (!adp_res.has_value()) {
        return;
    }
    auto dev_res = inst.createDevice(gfx::DeviceDesc{.adapter_index = adp_res.value().get().info().adapter_index}, nullptr);
    ARU_EXPECT(dev_res.has_value());
    if (!dev_res.has_value()) {
        return;
    }
    auto  dev_owner = std::move(*dev_res);
    auto& device    = *dev_owner;

    ARU_EXPECT(device.hasPipelineCache());

    auto shader_res = device.createShader(gfx::ShaderDesc{.spirv_words = std::span{spirv}});
    ARU_EXPECT(shader_res.has_value());
    if (!shader_res.has_value()) {
        return;
    }
    const auto color_formats = std::array<gfx::Format, 1>{gfx::Format::R8G8B8A8Unorm};
    const auto push_ranges   = std::array<gfx::PushConstantRange, 1>{
        gfx::PushConstantRange{
            .stages = gfx::ShaderStageFlag::Vertex,
            .offset = 0u,
            .size   = static_cast<uint32_t>(sizeof(TrianglePushConstants))
        }
    };
    auto       pipe_res      = device.createGraphicsPipeline(gfx::GraphicsPipelineDesc{
        .vertex_stage             = {.shader = *shader_res, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
        .fragment_stage           = {.shader = *shader_res, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
        .color_attachment_formats = color_formats,
        .push_constant_ranges     = push_ranges
    });
    ARU_EXPECT(pipe_res.has_value());
    if (pipe_res.has_value()) {
        static_cast<void>(device.destroyPipeline(*pipe_res));
    }

    const auto saved = device.savePipelineCacheData();
    ARU_EXPECT(saved.has_value() && !saved->empty());
    if (saved.has_value() && !saved->empty()) {
        ARU_EXPECT(device.loadPipelineCacheData(*saved).has_value());
        const auto cache_path = (std::filesystem::temp_directory_path() / "aru_test_pipeline_cache.bin").string();
        ARU_EXPECT(device.savePipelineCacheFile(cache_path).has_value());
        ARU_EXPECT(device.loadPipelineCacheFile(cache_path).has_value());
        std::filesystem::remove(cache_path);
        // Cold-start missing file is a clean no-op.
        ARU_EXPECT(device.loadPipelineCacheFile(cache_path + ".missing").has_value());
    }

    static_cast<void>(device.destroyShader(*shader_res));
    ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
    ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
}

ARU_TEST("graphics.TimestampQueryPool writeTimestamp and readTimestampQueryResults") {
    auto inst_res = gfx::createInstance(gfx::InstanceDesc{
        .application_name          = "ArunimestaTimestampQueryTest",
        .validation                = gfx::ValidationMode::Enabled,
        .require_validation        = false,
        .enable_surface_extensions = true
    });
    ARU_EXPECT(inst_res.has_value());
    if (!inst_res.has_value()) {
        return;
    }
    auto  inst_owner = std::move(*inst_res);
    auto& inst       = *inst_owner;
    auto  adp_res    = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, nullptr);
    ARU_EXPECT(adp_res.has_value());
    if (!adp_res.has_value()) {
        return;
    }
    auto dev_res = inst.createDevice(gfx::DeviceDesc{.adapter_index = adp_res.value().get().info().adapter_index}, nullptr);
    ARU_EXPECT(dev_res.has_value());
    if (!dev_res.has_value()) {
        return;
    }
    auto  dev_owner = std::move(*dev_res);
    auto& device    = *dev_owner;

    if (!device.isTimestampQuerySupported()) {
        return;
    }
    ARU_EXPECT(device.timestampPeriodNs() > 0.0f);

    auto q_res = device.createTimestampQueryPool(gfx::TimestampQueryPoolDesc{.query_count = 4u});
    ARU_EXPECT(q_res.has_value() && device.isQueryPoolAlive(*q_res));
    if (!q_res.has_value()) {
        return;
    }
    const auto qpool = *q_res;
    ARU_EXPECT_EQ(device.queryPoolCount(), static_cast<size_t>(1u));
    const auto info = device.queryPoolInfo(qpool);
    ARU_EXPECT(info.has_value() && info->query_count == 4u && info->supported);

    auto gfx_q_res = device.graphicsQueue();
    auto pool_res  = device.createCommandPool();
    auto sem_res   = device.createTimelineSemaphore(0u);
    ARU_EXPECT(gfx_q_res.has_value() && pool_res.has_value() && sem_res.has_value());
    if (gfx_q_res.has_value() && pool_res.has_value() && sem_res.has_value()) {
        auto  pool_owner = std::move(*pool_res);
        auto  sem_owner  = std::move(*sem_res);
        auto  cmd_res    = pool_owner->allocateCommandBuffer();
        ARU_EXPECT(cmd_res.has_value());
        if (cmd_res.has_value()) {
            auto  cmd_owner = std::move(*cmd_res);
            auto& cmd       = *cmd_owner;
            ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
            ARU_EXPECT(cmd.resetQueryPool(qpool, 0u, 4u).has_value());
            ARU_EXPECT(cmd.writeTimestamp(qpool, 0u, gfx::PipelineStageFlag::TopOfPipe).has_value());
            ARU_EXPECT(cmd.writeTimestamp(qpool, 1u, gfx::PipelineStageFlag::BottomOfPipe).has_value());
            // Out-of-bounds must fail cleanly.
            ARU_EXPECT(!cmd.writeTimestamp(qpool, 99u, gfx::PipelineStageFlag::BottomOfPipe).has_value());
            ARU_EXPECT(cmd.end().has_value());

            const auto cmds = std::array<const gfx::CommandBuffer*, 1>{&cmd};
            const auto sig  = std::array<gfx::TimelineSemaphoreOp, 1>{
                gfx::TimelineSemaphoreOp{.semaphore = sem_owner.get(), .value = 1u, .stage = gfx::PipelineStageFlag::AllCommands}
            };
            ARU_EXPECT(gfx_q_res.value().get().submit(gfx::QueueSubmitDesc{.command_buffers = cmds, .signal_timeline_semaphores = sig}).has_value());
            ARU_EXPECT(sem_owner->wait(1u).has_value());
            cmd_owner.reset();
        }
        auto       ts       = std::array<uint64_t, 2>{0u, 0u};
        const auto read_res = device.readTimestampQueryResults(qpool, 0u, ts, true);
        ARU_EXPECT(read_res.has_value() && read_res.value());
        ARU_EXPECT(ts[1] >= ts[0]);
    }

    ARU_EXPECT(device.waitIdle().has_value());
    ARU_EXPECT(device.destroyQueryPool(qpool));
    ARU_EXPECT(!device.isQueryPoolAlive(qpool));
    ARU_EXPECT_EQ(device.queryPoolCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
    ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
}

int main() {
    return aru::test::runAllTests();
}
