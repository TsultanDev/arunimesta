#include <chrono>
#include <cstdint>
#include <string_view>
#include <thread>

import aru;

namespace {
    using GetCurrentProcessIdFn = uint32_t (*)();

    [[nodiscard]] int runSmokeMode() {
        namespace base = aru::base;
        namespace win  = aru::windowing;
        namespace gfx  = aru::graphics;

        auto contextResult = win::createContext();
        if (!contextResult.has_value()) {
            base::logError("Sandbox", "Failed to create context: {}", contextResult.error().format());
            return 1;
        }

        win::handle::Context context{*contextResult.value()};

        const win::WindowDesc desc{
            .title  = "Arunimesta Smoke",
            .extent = win::WindowExtent{.width = 640u, .height = 360u},
            .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
        };

        auto windowResult = context.createWindow(desc);
        if (!windowResult.has_value()) {
            base::logError("Sandbox", "Failed to create hidden smoke window: {}", windowResult.error().format());
            return 1;
        }

        win::handle::Window window = windowResult.value();
        if (window.isVisible()) {
            base::logError("Sandbox", "Smoke window should start hidden");
            return 1;
        }

        for (uint32_t i = 0u; i < 3u; ++i) {
            context.pollEvents();
        }

        const auto titleResult = window.setTitle("Arunimesta Smoke Updated");
        if (!titleResult.has_value()) {
            base::logError("Sandbox", "Failed to set window title: {}", titleResult.error().format());
            return 1;
        }
        if (window.title() != "Arunimesta Smoke Updated") {
            base::logError("Sandbox", "Unexpected window title after setTitle: '{}'", window.title());
            return 1;
        }

        const win::NativeSurfaceHandle surfaceHandle = window.nativeSurfaceHandle();
        if (!surfaceHandle.isValid()) {
            base::logError("Sandbox", "Native surface handle is invalid");
            return 1;
        }

        auto dynLibResult = win::loadDynLib("kernel32.dll");
        if (!dynLibResult.has_value()) {
            base::logError("Sandbox", "Failed to load kernel32.dll: {}", dynLibResult.error().format());
            return 1;
        }

        win::handle::DynLib kernel32{*dynLibResult.value()};
        const auto          getPidResult = kernel32.symbol<GetCurrentProcessIdFn>("GetCurrentProcessId");
        if (!getPidResult.has_value()) {
            base::logError("Sandbox", "Failed to resolve GetCurrentProcessId: {}", getPidResult.error().format());
            return 1;
        }

        const uint32_t processId = getPidResult.value()();
        if (processId == 0u) {
            base::logError("Sandbox", "GetCurrentProcessId returned 0");
            return 1;
        }

        // Inner scope guarantees graphics objects are destroyed before Window and Context.
        {
            const gfx::InstanceDesc instanceDesc{
                .applicationName = "Arunimesta Sandbox Smoke"
            };
            auto instanceResult = gfx::createInstance(instanceDesc);
            if (!instanceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics instance: {}", instanceResult.error().format());
                return 1;
            }

            gfx::handle::Instance instance{*instanceResult.value()};

            auto surfaceResult = instance.createSurface(surfaceHandle);
            if (!surfaceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics surface: {}", surfaceResult.error().format());
                return 1;
            }
            gfx::handle::Surface surface = surfaceResult.value();

            auto adapterResult = instance.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
            if (!adapterResult.has_value()) {
                base::logError("Sandbox", "Failed to select graphics adapter: {}", adapterResult.error().format());
                return 1;
            }
            gfx::handle::Adapter    adapter = adapterResult.value();
            const gfx::AdapterInfo& info    = adapter.info();
            const uint64_t          vramMb  = info.dedicatedVideoMemoryBytes / (1024ull * 1024ull);

            base::logInfo(
                "Sandbox",
                "GPU selected: '{}' (type={}, api={}, vram={} MB, validation={})",
                info.name,
                gfx::adapterTypeName(info.type),
                info.apiVersion.format(),
                vramMb,
                instance.isValidationActive()
            );

            auto deviceResult = instance.createDevice(gfx::DeviceDesc{.adapterIndex = info.adapterIndex}, &surface);
            if (!deviceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics device: {}", deviceResult.error().format());
                return 1;
            }
            gfx::handle::Device device = deviceResult.value();

            auto graphicsQueueResult = device.graphicsQueue();
            if (!graphicsQueueResult.has_value()) {
                base::logError("Sandbox", "Failed to acquire graphics queue: {}", graphicsQueueResult.error().format());
                return 1;
            }
            auto presentQueueResult = device.presentQueue();
            if (!presentQueueResult.has_value()) {
                base::logError("Sandbox", "Failed to acquire present queue: {}", presentQueueResult.error().format());
                return 1;
            }

            if (const auto waitResult = graphicsQueueResult.value().waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "Graphics queue waitIdle failed: {}", waitResult.error().format());
                return 1;
            }
            if (const auto waitResult = presentQueueResult.value().waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "Present queue waitIdle failed: {}", waitResult.error().format());
                return 1;
            }
            if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "Device waitIdle failed: {}", waitResult.error().format());
                return 1;
            }

            if (instance.validationErrorCount() > 0u) {
                base::logError("Sandbox", "Smoke failed with {} Vulkan validation error(s)", instance.validationErrorCount());
                return 1;
            }

            base::logInfo(
                "Sandbox",
                "Graphics bootstrap ok (instanceApi={}, deviceApi={}, gfxFamily={}, presentFamily={}, validationWarnings={})",
                instance.apiVersion().format(),
                device.activeApiVersion().format(),
                graphicsQueueResult.value().familyIndex(),
                presentQueueResult.value().familyIndex(),
                instance.validationWarningCount()
            );
        }

        window.requestClose();
        if (!window.shouldClose()) {
            base::logError("Sandbox", "Window should report shouldClose() == true after requestClose()");
            return 1;
        }

        const win::WindowExtent windowExtent = window.extent();
        const bool              destroyed    = context.destroyWindow(window.id());
        if (!destroyed || context.windowCount() != 0u) {
            base::logError("Sandbox", "Failed to destroy smoke window cleanly");
            return 1;
        }

        base::logInfo("Sandbox", "Smoke passed (platform={}, extent={}x{}, pid={}, dynlib={})", base::platformName(surfaceHandle.platform), windowExtent.width, windowExtent.height, processId, kernel32.path());
        return 0;
    }

    [[nodiscard]] int runInteractiveMode() {
        namespace base = aru::base;
        namespace win  = aru::windowing;
        namespace gfx  = aru::graphics;

        auto contextResult = win::createContext();
        if (!contextResult.has_value()) {
            base::logError("Sandbox", "Failed to create context: {}", contextResult.error().format());
            return 1;
        }

        win::handle::Context context{*contextResult.value()};

        const base::Flags<win::WindowFlag> windowFlags = win::WindowFlag::Resizable | (win::WindowFlag::Visible | (win::WindowFlag::Centered | base::Flags<win::WindowFlag>{win::WindowFlag::HighDpi}));
        const win::WindowDesc              desc{
            .title  = "Arunimesta Sandbox — Phase 3A",
            .extent = win::WindowExtent{.width = 1280u, .height = 720u},
            .flags  = windowFlags
        };

        auto windowResult = context.createWindow(desc);
        if (!windowResult.has_value()) {
            base::logError("Sandbox", "Failed to create window: {}", windowResult.error().format());
            return 1;
        }

        win::handle::Window window = windowResult.value();
        base::logInfo("Sandbox", "Window opened (id={}, extent={}x{})", window.id(), window.extent().width, window.extent().height);

        int exitCode = 0;

        // Inner scope guarantees graphics objects are destroyed before Window and Context.
        {
            const gfx::InstanceDesc instanceDesc{
                .applicationName = "Arunimesta Sandbox"
            };
            auto instanceResult = gfx::createInstance(instanceDesc);
            if (!instanceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics instance: {}", instanceResult.error().format());
                return 1;
            }

            gfx::handle::Instance instance{*instanceResult.value()};

            auto surfaceResult = instance.createSurface(window.nativeSurfaceHandle());
            if (!surfaceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics surface: {}", surfaceResult.error().format());
                return 1;
            }
            gfx::handle::Surface surface = surfaceResult.value();

            auto adapterResult = instance.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
            if (!adapterResult.has_value()) {
                base::logError("Sandbox", "Failed to select graphics adapter: {}", adapterResult.error().format());
                return 1;
            }
            gfx::handle::Adapter    adapter = adapterResult.value();
            const gfx::AdapterInfo& info    = adapter.info();
            const uint64_t          vramMb  = info.dedicatedVideoMemoryBytes / (1024ull * 1024ull);

            base::logInfo(
                "Sandbox",
                "GPU selected: '{}' (type={}, api={}, vram={} MB, validation={})",
                info.name,
                gfx::adapterTypeName(info.type),
                info.apiVersion.format(),
                vramMb,
                instance.isValidationActive()
            );

            auto deviceResult = instance.createDevice(gfx::DeviceDesc{.adapterIndex = info.adapterIndex}, &surface);
            if (!deviceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics device: {}", deviceResult.error().format());
                return 1;
            }
            gfx::handle::Device device = deviceResult.value();

            auto graphicsQueueResult = device.graphicsQueue();
            if (!graphicsQueueResult.has_value()) {
                base::logError("Sandbox", "Failed to acquire graphics queue: {}", graphicsQueueResult.error().format());
                return 1;
            }
            auto presentQueueResult = device.presentQueue();
            if (!presentQueueResult.has_value()) {
                base::logError("Sandbox", "Failed to acquire present queue: {}", presentQueueResult.error().format());
                return 1;
            }

            if (const auto waitResult = graphicsQueueResult.value().waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "Graphics queue waitIdle failed: {}", waitResult.error().format());
                return 1;
            }
            if (const auto waitResult = presentQueueResult.value().waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "Present queue waitIdle failed: {}", waitResult.error().format());
                return 1;
            }
            if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "Device waitIdle failed: {}", waitResult.error().format());
                return 1;
            }

            while (!window.shouldClose()) {
                context.pollEvents();

                for (const win::Event& event : context.events()) {
                    switch (event.type) {
                        case win::EventType::WindowResized:
                            base::logInfo("Sandbox", "Event WindowResized: {}x{}", event.width, event.height);
                            break;
                        case win::EventType::WindowMinimized:
                            base::logInfo("Sandbox", "Event WindowMinimized");
                            break;
                        case win::EventType::WindowRestored:
                            base::logInfo("Sandbox", "Event WindowRestored: {}x{}", event.width, event.height);
                            break;
                        case win::EventType::WindowFocused:
                            base::logInfo("Sandbox", "Event WindowFocused");
                            break;
                        case win::EventType::WindowUnfocused:
                            base::logInfo("Sandbox", "Event WindowUnfocused");
                            break;
                        case win::EventType::WindowCloseRequested:
                            base::logInfo("Sandbox", "Event WindowCloseRequested");
                            break;
                        case win::EventType::KeyDown:
                            if (!event.repeated) {
                                base::logInfo("Sandbox", "Event KeyDown: key={}, modifiers=0x{:X}", static_cast<uint32_t>(event.key), event.modifiers);
                            }
                            break;
                        case win::EventType::KeyUp:
                            base::logInfo("Sandbox", "Event KeyUp: key={}, modifiers=0x{:X}", static_cast<uint32_t>(event.key), event.modifiers);
                            break;
                        case win::EventType::MouseButtonDown:
                            base::logInfo("Sandbox", "Event MouseButtonDown: button={}, pos=({}, {})", static_cast<uint32_t>(event.mouseButton), event.mouseX, event.mouseY);
                            break;
                        case win::EventType::MouseButtonUp:
                            base::logInfo("Sandbox", "Event MouseButtonUp: button={}, pos=({}, {})", static_cast<uint32_t>(event.mouseButton), event.mouseX, event.mouseY);
                            break;
                        case win::EventType::MouseScrolled:
                            base::logInfo("Sandbox", "Event MouseScrolled: delta=({}, {})", event.scrollDeltaX, event.scrollDeltaY);
                            break;
                        case win::EventType::None:
                        case win::EventType::MouseMoved:
                        default:
                            break;
                    }
                }

                if (window.input().isKeyPressed(win::KeyCode::Escape)) {
                    base::logInfo("Sandbox", "Escape pressed, closing window");
                    window.requestClose();
                }

                std::this_thread::sleep_for(std::chrono::milliseconds(16));
            }

            if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "Device waitIdle failed on exit: {}", waitResult.error().format());
                exitCode = 1;
            }

            if (instance.validationErrorCount() > 0u) {
                base::logError("Sandbox", "Exiting with {} Vulkan validation error(s)", instance.validationErrorCount());
                exitCode = 1;
            }
        }

        const bool destroyed = context.destroyWindow(window.id());
        base::logInfo("Sandbox", "Sandbox exiting cleanly (destroyed={}, remainingWindows={})", destroyed, context.windowCount());
        return exitCode;
    }
}

int main(int argc, char* argv[]) {
    bool smokeMode = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string_view{argv[i]} == "--smoke") {
            smokeMode = true;
            break;
        }
    }

    if (smokeMode) {
        return runSmokeMode();
    }
    return runInteractiveMode();
}
