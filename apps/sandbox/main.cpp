#include <chrono>
#include <cstdint>
#include <string_view>
#include <thread>

import aru;

namespace {
    using GetCurrentProcessIdFn = uint32_t (*)();

    [[nodiscard]] int runSmokeMode() {
        using namespace aru::base;
        using namespace aru::windowing;

        auto contextResult = createContext();
        if (!contextResult.has_value()) {
            logError("Sandbox", "Failed to create context: {}", contextResult.error().format());
            return 1;
        }

        handle::Context context{*contextResult.value()};

        const WindowDesc desc{
            .title  = "Arunimesta Smoke",
            .extent = WindowExtent{.width = 640u, .height = 360u},
            .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
        };

        auto windowResult = context.createWindow(desc);
        if (!windowResult.has_value()) {
            logError("Sandbox", "Failed to create hidden smoke window: {}", windowResult.error().format());
            return 1;
        }

        handle::Window window = windowResult.value();
        if (window.isVisible()) {
            logError("Sandbox", "Smoke window should start hidden");
            return 1;
        }

        for (uint32_t i = 0u; i < 3u; ++i) {
            context.pollEvents();
        }

        const auto titleResult = window.setTitle("Arunimesta Smoke Updated");
        if (!titleResult.has_value()) {
            logError("Sandbox", "Failed to set window title: {}", titleResult.error().format());
            return 1;
        }
        if (window.title() != "Arunimesta Smoke Updated") {
            logError("Sandbox", "Unexpected window title after setTitle: '{}'", window.title());
            return 1;
        }

        const NativeSurfaceHandle surfaceHandle = window.nativeSurfaceHandle();
        if (!surfaceHandle.isValid()) {
            logError("Sandbox", "Native surface handle is invalid");
            return 1;
        }

        auto dynLibResult = loadDynLib("kernel32.dll");
        if (!dynLibResult.has_value()) {
            logError("Sandbox", "Failed to load kernel32.dll: {}", dynLibResult.error().format());
            return 1;
        }

        handle::DynLib kernel32{*dynLibResult.value()};
        const auto     getPidResult = kernel32.symbol<GetCurrentProcessIdFn>("GetCurrentProcessId");
        if (!getPidResult.has_value()) {
            logError("Sandbox", "Failed to resolve GetCurrentProcessId: {}", getPidResult.error().format());
            return 1;
        }

        const uint32_t processId = getPidResult.value()();
        if (processId == 0u) {
            logError("Sandbox", "GetCurrentProcessId returned 0");
            return 1;
        }

        window.requestClose();
        if (!window.shouldClose()) {
            logError("Sandbox", "Window should report shouldClose() == true after requestClose()");
            return 1;
        }

        const WindowExtent windowExtent = window.extent();
        const bool         destroyed    = context.destroyWindow(window.id());
        if (!destroyed || context.windowCount() != 0u) {
            logError("Sandbox", "Failed to destroy smoke window cleanly");
            return 1;
        }

        logInfo("Sandbox", "Smoke passed (platform={}, extent={}x{}, pid={}, dynlib={})", platformName(surfaceHandle.platform), windowExtent.width, windowExtent.height, processId, kernel32.path());
        return 0;
    }

    [[nodiscard]] int runInteractiveMode() {
        using namespace aru::base;
        using namespace aru::windowing;

        auto contextResult = createContext();
        if (!contextResult.has_value()) {
            logError("Sandbox", "Failed to create context: {}", contextResult.error().format());
            return 1;
        }

        handle::Context context{*contextResult.value()};

        const Flags<WindowFlag> windowFlags = WindowFlag::Resizable | (WindowFlag::Visible | (WindowFlag::Centered | Flags<WindowFlag>{WindowFlag::HighDpi}));
        const WindowDesc        desc{
            .title  = "Arunimesta Sandbox — Phase 2",
            .extent = WindowExtent{.width = 1280u, .height = 720u},
            .flags  = windowFlags
        };

        auto windowResult = context.createWindow(desc);
        if (!windowResult.has_value()) {
            logError("Sandbox", "Failed to create window: {}", windowResult.error().format());
            return 1;
        }

        handle::Window window = windowResult.value();
        logInfo("Sandbox", "Window opened (id={}, extent={}x{})", window.id(), window.extent().width, window.extent().height);

        while (!window.shouldClose()) {
            context.pollEvents();

            for (const Event& event : context.events()) {
                switch (event.type) {
                    case EventType::WindowResized:
                        logInfo("Sandbox", "Event WindowResized: {}x{}", event.width, event.height);
                        break;
                    case EventType::WindowMinimized:
                        logInfo("Sandbox", "Event WindowMinimized");
                        break;
                    case EventType::WindowRestored:
                        logInfo("Sandbox", "Event WindowRestored: {}x{}", event.width, event.height);
                        break;
                    case EventType::WindowFocused:
                        logInfo("Sandbox", "Event WindowFocused");
                        break;
                    case EventType::WindowUnfocused:
                        logInfo("Sandbox", "Event WindowUnfocused");
                        break;
                    case EventType::WindowCloseRequested:
                        logInfo("Sandbox", "Event WindowCloseRequested");
                        break;
                    case EventType::KeyDown:
                        if (!event.repeated) {
                            logInfo("Sandbox", "Event KeyDown: key={}, modifiers=0x{:X}", static_cast<uint32_t>(event.key), event.modifiers);
                        }
                        break;
                    case EventType::KeyUp:
                        logInfo("Sandbox", "Event KeyUp: key={}, modifiers=0x{:X}", static_cast<uint32_t>(event.key), event.modifiers);
                        break;
                    case EventType::MouseButtonDown:
                        logInfo("Sandbox", "Event MouseButtonDown: button={}, pos=({}, {})", static_cast<uint32_t>(event.mouseButton), event.mouseX, event.mouseY);
                        break;
                    case EventType::MouseButtonUp:
                        logInfo("Sandbox", "Event MouseButtonUp: button={}, pos=({}, {})", static_cast<uint32_t>(event.mouseButton), event.mouseX, event.mouseY);
                        break;
                    case EventType::MouseScrolled:
                        logInfo("Sandbox", "Event MouseScrolled: delta=({}, {})", event.scrollDeltaX, event.scrollDeltaY);
                        break;
                    case EventType::None:
                    case EventType::MouseMoved:
                    default:
                        break;
                }
            }

            if (window.input().isKeyPressed(KeyCode::Escape)) {
                logInfo("Sandbox", "Escape pressed, closing window");
                window.requestClose();
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }

        const bool destroyed = context.destroyWindow(window.id());
        logInfo("Sandbox", "Sandbox exiting cleanly (destroyed={}, remainingWindows={})", destroyed, context.windowCount());
        return 0;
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
