#include "test_harness.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

import aru;

namespace {
    using namespace aru::base;
    using namespace aru::windowing;

    using GetCurrentProcessIdFn = uint32_t (*)();
}

static_assert(PinnedDataClass<DynLib>);
static_assert(PinnedDataClass<Window>);
static_assert(PinnedDataClass<Context>);
static_assert(std::is_trivially_copyable_v<Event>);
static_assert(!std::is_polymorphic_v<DynLib>);
static_assert(!std::is_polymorphic_v<Window>);
static_assert(!std::is_polymorphic_v<Context>);
static_assert(!std::is_polymorphic_v<handle::DynLib>);
static_assert(!std::is_polymorphic_v<handle::Window>);
static_assert(!std::is_polymorphic_v<handle::Context>);
static_assert(!std::is_polymorphic_v<InputState>);

ARU_TEST("windowing.InputState key transitions and repeat filtering") {
    InputState input{};

    input.beginFrame();
    ARU_EXPECT(!input.isKeyDown(KeyCode::W));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::W));
    ARU_EXPECT(!input.isKeyReleased(KeyCode::W));

    input.applyEvent(Event{.type = EventType::KeyDown, .key = KeyCode::W, .repeated = false});
    ARU_EXPECT(input.isKeyDown(KeyCode::W));
    ARU_EXPECT(input.isKeyPressed(KeyCode::W));
    ARU_EXPECT(!input.isKeyReleased(KeyCode::W));
    ARU_EXPECT(!input.isKeyDown(KeyCode::A));

    // Next frame clears pressed/released edges while keeping key down.
    input.beginFrame();
    ARU_EXPECT(input.isKeyDown(KeyCode::W));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::W));
    ARU_EXPECT(!input.isKeyReleased(KeyCode::W));

    // Repeated KeyDown must not re-trigger isKeyPressed.
    input.applyEvent(Event{.type = EventType::KeyDown, .key = KeyCode::W, .repeated = true});
    ARU_EXPECT(input.isKeyDown(KeyCode::W));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::W));
    ARU_EXPECT(!input.isKeyReleased(KeyCode::W));

    input.applyEvent(Event{.type = EventType::KeyUp, .key = KeyCode::W});
    ARU_EXPECT(!input.isKeyDown(KeyCode::W));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::W));
    ARU_EXPECT(input.isKeyReleased(KeyCode::W));

    input.beginFrame();
    ARU_EXPECT(!input.isKeyDown(KeyCode::W));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::W));
    ARU_EXPECT(!input.isKeyReleased(KeyCode::W));
}

ARU_TEST("windowing.InputState mouse button transitions across frames") {
    InputState input{};

    input.beginFrame();
    ARU_EXPECT(!input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonPressed(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonReleased(MouseButton::Left));

    input.applyEvent(Event{.type = EventType::MouseButtonDown, .mouseButton = MouseButton::Left});
    ARU_EXPECT(input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT(input.isMouseButtonPressed(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonReleased(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonDown(MouseButton::Right));

    input.beginFrame();
    ARU_EXPECT(input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonPressed(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonReleased(MouseButton::Left));

    input.applyEvent(Event{.type = EventType::MouseButtonUp, .mouseButton = MouseButton::Left});
    ARU_EXPECT(!input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonPressed(MouseButton::Left));
    ARU_EXPECT(input.isMouseButtonReleased(MouseButton::Left));

    input.beginFrame();
    ARU_EXPECT(!input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonPressed(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonReleased(MouseButton::Left));
}

ARU_TEST("windowing.InputState cursor deltas and scroll accumulation") {
    InputState input{};

    input.beginFrame();
    // First MouseMoved initializes cursor position without producing a delta spike.
    input.applyEvent(Event{.type = EventType::MouseMoved, .mouseX = 100, .mouseY = 200});
    ARU_EXPECT_EQ(input.mouseX(), 100);
    ARU_EXPECT_EQ(input.mouseY(), 200);
    ARU_EXPECT_EQ(input.mouseDeltaX(), 0);
    ARU_EXPECT_EQ(input.mouseDeltaY(), 0);

    input.applyEvent(Event{.type = EventType::MouseMoved, .mouseX = 130, .mouseY = 185});
    ARU_EXPECT_EQ(input.mouseX(), 130);
    ARU_EXPECT_EQ(input.mouseY(), 185);
    ARU_EXPECT_EQ(input.mouseDeltaX(), 30);
    ARU_EXPECT_EQ(input.mouseDeltaY(), -15);

    input.applyEvent(Event{.type = EventType::MouseMoved, .mouseX = 140, .mouseY = 195});
    ARU_EXPECT_EQ(input.mouseX(), 140);
    ARU_EXPECT_EQ(input.mouseY(), 195);
    ARU_EXPECT_EQ(input.mouseDeltaX(), 40);
    ARU_EXPECT_EQ(input.mouseDeltaY(), -5);

    input.applyEvent(Event{.type = EventType::MouseScrolled, .scrollDeltaX = 1.5f, .scrollDeltaY = -2.0f});
    input.applyEvent(Event{.type = EventType::MouseScrolled, .scrollDeltaX = -0.5f, .scrollDeltaY = 3.5f});
    ARU_EXPECT_EQ(input.scrollDeltaX(), 1.0f);
    ARU_EXPECT_EQ(input.scrollDeltaY(), 1.5f);

    input.beginFrame();
    ARU_EXPECT_EQ(input.mouseX(), 140);
    ARU_EXPECT_EQ(input.mouseY(), 195);
    ARU_EXPECT_EQ(input.mouseDeltaX(), 0);
    ARU_EXPECT_EQ(input.mouseDeltaY(), 0);
    ARU_EXPECT_EQ(input.scrollDeltaX(), 0.0f);
    ARU_EXPECT_EQ(input.scrollDeltaY(), 0.0f);
}

ARU_TEST("windowing.InputState WindowUnfocused clears state and prevents delta spike") {
    InputState input{};

    input.beginFrame();
    input.applyEvent(Event{.type = EventType::KeyDown, .key = KeyCode::Space});
    input.applyEvent(Event{.type = EventType::KeyDown, .key = KeyCode::Escape});
    input.applyEvent(Event{.type = EventType::KeyUp, .key = KeyCode::Escape});
    input.applyEvent(Event{.type = EventType::MouseButtonDown, .mouseButton = MouseButton::Left});
    input.applyEvent(Event{.type = EventType::MouseButtonDown, .mouseButton = MouseButton::Right});
    input.applyEvent(Event{.type = EventType::MouseButtonUp, .mouseButton = MouseButton::Right});
    input.applyEvent(Event{.type = EventType::MouseMoved, .mouseX = 10, .mouseY = 20});
    input.applyEvent(Event{.type = EventType::MouseMoved, .mouseX = 50, .mouseY = 70});
    input.applyEvent(Event{.type = EventType::MouseScrolled, .scrollDeltaX = 2.0f, .scrollDeltaY = -1.0f});

    ARU_EXPECT(input.isKeyDown(KeyCode::Space));
    ARU_EXPECT(input.isKeyPressed(KeyCode::Space));
    ARU_EXPECT(input.isKeyReleased(KeyCode::Escape));
    ARU_EXPECT(input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT(input.isMouseButtonPressed(MouseButton::Left));
    ARU_EXPECT(input.isMouseButtonReleased(MouseButton::Right));
    ARU_EXPECT_EQ(input.mouseDeltaX(), 40);
    ARU_EXPECT_EQ(input.mouseDeltaY(), 50);
    ARU_EXPECT_EQ(input.scrollDeltaX(), 2.0f);
    ARU_EXPECT_EQ(input.scrollDeltaY(), -1.0f);

    input.applyEvent(Event{.type = EventType::WindowUnfocused});

    ARU_EXPECT(!input.isKeyDown(KeyCode::Space));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::Space));
    ARU_EXPECT(!input.isKeyReleased(KeyCode::Space));
    ARU_EXPECT(!input.isKeyDown(KeyCode::Escape));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::Escape));
    ARU_EXPECT(!input.isKeyReleased(KeyCode::Escape));
    ARU_EXPECT(!input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonPressed(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonReleased(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonDown(MouseButton::Right));
    ARU_EXPECT(!input.isMouseButtonPressed(MouseButton::Right));
    ARU_EXPECT(!input.isMouseButtonReleased(MouseButton::Right));
    ARU_EXPECT_EQ(input.mouseDeltaX(), 0);
    ARU_EXPECT_EQ(input.mouseDeltaY(), 0);
    ARU_EXPECT_EQ(input.scrollDeltaX(), 0.0f);
    ARU_EXPECT_EQ(input.scrollDeltaY(), 0.0f);

    // Subsequent MouseMoved after WindowUnfocused must re-initialize without a delta jump.
    input.applyEvent(Event{.type = EventType::MouseMoved, .mouseX = 500, .mouseY = 600});
    ARU_EXPECT_EQ(input.mouseX(), 500);
    ARU_EXPECT_EQ(input.mouseY(), 600);
    ARU_EXPECT_EQ(input.mouseDeltaX(), 0);
    ARU_EXPECT_EQ(input.mouseDeltaY(), 0);
}

ARU_TEST("windowing.DynLib load, symbol resolution, and error handling") {
    const auto emptyLib = loadDynLib("");
    ARU_EXPECT(!emptyLib.has_value());
    if (!emptyLib.has_value()) {
        ARU_EXPECT_EQ(emptyLib.error().code, ErrorCode::InvalidArgument);
    }

#if defined(_WIN32)
    const auto missingLib = loadDynLib("arunimesta_nonexistent_library_xyz.dll");
    ARU_EXPECT(!missingLib.has_value());
    if (!missingLib.has_value()) {
        ARU_EXPECT_EQ(missingLib.error().code, ErrorCode::LibraryLoadFailed);
        ARU_EXPECT(missingLib.error().native_code.has_value());
    }

    auto libResult = loadDynLib("kernel32.dll");
    ARU_EXPECT(libResult.has_value());
    if (!libResult.has_value()) {
        return;
    }

    DynLibOwner libOwner = std::move(libResult.value());
    handle::DynLib lib{*libOwner};
    ARU_EXPECT(lib.isLoaded());
    ARU_EXPECT(!lib.path().empty());

    const auto pidSym = lib.symbol<GetCurrentProcessIdFn>("GetCurrentProcessId");
    ARU_EXPECT(pidSym.has_value());
    if (pidSym.has_value()) {
        ARU_EXPECT(pidSym.value() != nullptr);
        if (pidSym.value() != nullptr) {
            const uint32_t pid = pidSym.value()();
            ARU_EXPECT(pid > 0u);
        }
    }

    const auto emptySym = lib.symbolRaw("");
    ARU_EXPECT(!emptySym.has_value());
    if (!emptySym.has_value()) {
        ARU_EXPECT_EQ(emptySym.error().code, ErrorCode::InvalidArgument);
    }

    const auto missingSym = lib.symbolRaw("arunimesta_nonexistent_symbol_xyz");
    ARU_EXPECT(!missingSym.has_value());
    if (!missingSym.has_value()) {
        ARU_EXPECT_EQ(missingSym.error().code, ErrorCode::NotFound);
        ARU_EXPECT(missingSym.error().native_code.has_value());
    }
#endif
}

ARU_TEST("windowing.Context validation and hidden window lifecycle") {
    auto ctxResult = createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    ContextOwner ctxOwner = std::move(ctxResult.value());
    handle::Context ctx{*ctxOwner};
    ARU_EXPECT_EQ(ctx.windowCount(), static_cast<size_t>(0u));

    const auto zeroWidth = ctx.createWindow(WindowDesc{
        .title  = "InvalidWidth",
        .extent = WindowExtent{0u, 720u},
        .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
    });
    ARU_EXPECT(!zeroWidth.has_value());
    if (!zeroWidth.has_value()) {
        ARU_EXPECT_EQ(zeroWidth.error().code, ErrorCode::InvalidArgument);
    }
    ARU_EXPECT_EQ(ctx.windowCount(), static_cast<size_t>(0u));

    const auto zeroHeight = ctx.createWindow(WindowDesc{
        .title  = "InvalidHeight",
        .extent = WindowExtent{1280u, 0u},
        .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
    });
    ARU_EXPECT(!zeroHeight.has_value());
    if (!zeroHeight.has_value()) {
        ARU_EXPECT_EQ(zeroHeight.error().code, ErrorCode::InvalidArgument);
    }
    ARU_EXPECT_EQ(ctx.windowCount(), static_cast<size_t>(0u));

    const auto invalidTitle = ctx.createWindow(WindowDesc{
        .title  = std::string{"\xFF\xFE"},
        .extent = WindowExtent{640u, 360u},
        .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
    });
    ARU_EXPECT(!invalidTitle.has_value());
    if (!invalidTitle.has_value()) {
        ARU_EXPECT_EQ(invalidTitle.error().code, ErrorCode::InvalidArgument);
    }
    ARU_EXPECT_EQ(ctx.windowCount(), static_cast<size_t>(0u));

    auto winResult = ctx.createWindow(WindowDesc{
        .title  = "HiddenTest",
        .extent = WindowExtent{640u, 360u},
        .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }

    handle::Window win = winResult.value();
    const uint32_t winId = win.id();
    ARU_EXPECT_EQ(ctx.windowCount(), static_cast<size_t>(1u));
    ARU_EXPECT(winId > 0u);
    ARU_EXPECT_EQ(win.extent(), (WindowExtent{640u, 360u}));
    ARU_EXPECT_EQ(win.title(), std::string_view{"HiddenTest"});
    ARU_EXPECT(!win.isVisible());
    ARU_EXPECT(!win.shouldClose());
    ARU_EXPECT(win.nativeSurfaceHandle().isValid());

    const auto setUtf8 = win.setTitle("Arunimesta — Uji UTF-8");
    ARU_EXPECT(setUtf8.has_value());
    ARU_EXPECT_EQ(win.title(), std::string_view{"Arunimesta — Uji UTF-8"});

    const auto setBadUtf8 = win.setTitle(std::string_view{"\xFF"});
    ARU_EXPECT(!setBadUtf8.has_value());
    if (!setBadUtf8.has_value()) {
        ARU_EXPECT_EQ(setBadUtf8.error().code, ErrorCode::InvalidArgument);
    }
    ARU_EXPECT_EQ(win.title(), std::string_view{"Arunimesta — Uji UTF-8"});

    ctx.pollEvents();
    const auto polledEvents = ctx.events();
    ARU_EXPECT(polledEvents.size() < static_cast<size_t>(100000u));

    win.requestClose();
    ARU_EXPECT(win.shouldClose());

    ARU_EXPECT(ctx.destroyWindow(winId));
    ARU_EXPECT_EQ(ctx.windowCount(), static_cast<size_t>(0u));
    ARU_EXPECT(!ctx.destroyWindow(winId));
    ARU_EXPECT_EQ(ctx.windowCount(), static_cast<size_t>(0u));
    ARU_EXPECT(!ctx.destroyWindow(0u));
}

ARU_TEST("windowing.Context repeated create and destroy cycles") {
    for (int cycle = 0; cycle < 2; ++cycle) {
        auto ctxResult = createContext();
        ARU_EXPECT(ctxResult.has_value());
        if (!ctxResult.has_value()) {
            return;
        }

        ContextOwner ctxOwner = std::move(ctxResult.value());
        handle::Context ctx{*ctxOwner};
        ARU_EXPECT_EQ(ctx.windowCount(), static_cast<size_t>(0u));

        auto winResult = ctx.createWindow(WindowDesc{
            .title  = (cycle == 0) ? "CycleOne" : "CycleTwo",
            .extent = WindowExtent{320u, 240u},
            .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
        });
        ARU_EXPECT(winResult.has_value());
        if (!winResult.has_value()) {
            return;
        }

        handle::Window win = winResult.value();
        ARU_EXPECT(!win.isVisible());
        ARU_EXPECT(win.nativeSurfaceHandle().isValid());
        ARU_EXPECT_EQ(ctx.windowCount(), static_cast<size_t>(1u));

        ctx.pollEvents();
        ARU_EXPECT(ctx.events().size() < static_cast<size_t>(100000u));
    }
}

ARU_TEST("windowing.waitEvents and TextInput event") {
    static_assert(std::is_trivially_copyable_v<Event>);
    static_assert(infiniteWaitMs == 0xFFFFFFFFu);

    ARU_EXPECT_EQ(infiniteWaitMs, 0xFFFFFFFFu);

    const Event textEvent{.type = EventType::TextInput, .codepoint = 0x1F600u};
    ARU_EXPECT_EQ(textEvent.type, EventType::TextInput);
    ARU_EXPECT_EQ(textEvent.codepoint, 0x1F600u);

    InputState input{};
    input.beginFrame();
    input.applyEvent(textEvent);
    ARU_EXPECT(!input.isKeyDown(KeyCode::A));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::A));
    ARU_EXPECT(!input.isKeyDown(KeyCode::Space));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::Space));
    ARU_EXPECT(!input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT_EQ(input.mouseDeltaX(), 0);
    ARU_EXPECT_EQ(input.mouseDeltaY(), 0);

    auto ctxResult = createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    ContextOwner    ctxOwner = std::move(ctxResult.value());
    handle::Context ctx{*ctxOwner};

    auto winResult = ctx.createWindow(WindowDesc{
        .title  = "WaitEventsHiddenTest",
        .extent = WindowExtent{320u, 240u},
        .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }
    ARU_EXPECT(!winResult.value().isVisible());

    const auto startZero = std::chrono::steady_clock::now();
    ctx.waitEvents(0u);
    const auto elapsedZero = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - startZero
    );
    ARU_EXPECT(elapsedZero.count() < 1000);

    const auto startShort = std::chrono::steady_clock::now();
    ctx.waitEvents(5u);
    const auto elapsedShort = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - startShort
    );
    ARU_EXPECT(elapsedShort.count() < 1000);
}

ARU_TEST("windowing.KeyCode Delete enum value and InputState round-trip") {
    static_assert(static_cast<uint32_t>(KeyCode::Delete) == 64u);
    static_assert(static_cast<uint32_t>(KeyCode::Count) == 65u);
    ARU_EXPECT_EQ(static_cast<uint32_t>(KeyCode::Delete), 64u);

    InputState input{};
    input.beginFrame();
    ARU_EXPECT(!input.isKeyDown(KeyCode::Delete));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::Delete));
    ARU_EXPECT(!input.isKeyReleased(KeyCode::Delete));

    input.applyEvent(Event{.type = EventType::KeyDown, .key = KeyCode::Delete, .repeated = false});
    ARU_EXPECT(input.isKeyDown(KeyCode::Delete));
    ARU_EXPECT(input.isKeyPressed(KeyCode::Delete));
    ARU_EXPECT(!input.isKeyReleased(KeyCode::Delete));

    input.beginFrame();
    ARU_EXPECT(input.isKeyDown(KeyCode::Delete));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::Delete));
    ARU_EXPECT(!input.isKeyReleased(KeyCode::Delete));

    input.applyEvent(Event{.type = EventType::KeyDown, .key = KeyCode::Delete, .repeated = true});
    ARU_EXPECT(input.isKeyDown(KeyCode::Delete));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::Delete));

    input.applyEvent(Event{.type = EventType::KeyUp, .key = KeyCode::Delete});
    ARU_EXPECT(!input.isKeyDown(KeyCode::Delete));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::Delete));
    ARU_EXPECT(input.isKeyReleased(KeyCode::Delete));

    input.beginFrame();
    ARU_EXPECT(!input.isKeyDown(KeyCode::Delete));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::Delete));
    ARU_EXPECT(!input.isKeyReleased(KeyCode::Delete));
}

ARU_TEST("windowing.Window setIconRgba8 validation and downsampling") {
    auto ctxResult = createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    ContextOwner    ctxOwner = std::move(ctxResult.value());
    handle::Context ctx{*ctxOwner};

    auto winResult = ctx.createWindow(WindowDesc{
        .title  = "IconHiddenTest",
        .extent = WindowExtent{320u, 240u},
        .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }
    handle::Window win = winResult.value();

    const std::vector<std::byte> emptyBytes{};
    const auto zeroW = win.setIconRgba8(0u, 16u, emptyBytes);
    ARU_EXPECT(!zeroW.has_value());
    if (!zeroW.has_value()) {
        ARU_EXPECT_EQ(zeroW.error().code, ErrorCode::InvalidArgument);
    }

    const auto zeroH = win.setIconRgba8(16u, 0u, emptyBytes);
    ARU_EXPECT(!zeroH.has_value());
    if (!zeroH.has_value()) {
        ARU_EXPECT_EQ(zeroH.error().code, ErrorCode::InvalidArgument);
    }

    const std::vector<std::byte> shortBytes(16u * 16u * 4u - 1u, std::byte{0xFF});
    const auto badSizeShort = win.setIconRgba8(16u, 16u, shortBytes);
    ARU_EXPECT(!badSizeShort.has_value());
    if (!badSizeShort.has_value()) {
        ARU_EXPECT_EQ(badSizeShort.error().code, ErrorCode::InvalidArgument);
    }

    const std::vector<std::byte> longBytes(16u * 16u * 4u + 4u, std::byte{0xFF});
    const auto badSizeLong = win.setIconRgba8(16u, 16u, longBytes);
    ARU_EXPECT(!badSizeLong.has_value());
    if (!badSizeLong.has_value()) {
        ARU_EXPECT_EQ(badSizeLong.error().code, ErrorCode::InvalidArgument);
    }

    auto makePattern = [](uint32_t w, uint32_t h, uint8_t seed) -> std::vector<std::byte> {
        std::vector<std::byte> buf(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
        for (uint32_t y = 0u; y < h; ++y) {
            for (uint32_t x = 0u; x < w; ++x) {
                const size_t idx = (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4u;
                buf[idx + 0u]    = static_cast<std::byte>((x * 7u + seed) & 0xFFu);
                buf[idx + 1u]    = static_cast<std::byte>((y * 11u + seed) & 0xFFu);
                buf[idx + 2u]    = static_cast<std::byte>(((x + y) * 5u + seed) & 0xFFu);
                buf[idx + 3u]    = std::byte{0xFF};
            }
        }
        return buf;
    };

    const std::vector<std::byte> icon16   = makePattern(16u, 16u, 1u);
    const std::vector<std::byte> icon96x48 = makePattern(96u, 48u, 42u);
    const std::vector<std::byte> icon16b  = makePattern(16u, 16u, 99u);

    ARU_EXPECT(win.setIconRgba8(16u, 16u, icon16).has_value());
    // Exercises proportional downsampling (>64 on width -> max 64x64).
    ARU_EXPECT(win.setIconRgba8(96u, 48u, icon96x48).has_value());
    // Re-applying icon replaces previous native icon cleanly without leak.
    ARU_EXPECT(win.setIconRgba8(16u, 16u, icon16b).has_value());
}

int main() {
    return aru::test::runAllTests();
}
