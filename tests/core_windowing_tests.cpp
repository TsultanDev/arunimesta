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

static_assert(PinnedObject<DynLib>);
static_assert(PinnedObject<Window>);
static_assert(PinnedObject<Context>);
static_assert(std::is_trivially_copyable_v<Event>);
static_assert(!std::is_polymorphic_v<DynLib>);
static_assert(!std::is_polymorphic_v<Window>);
static_assert(!std::is_polymorphic_v<Context>);
static_assert(!std::is_polymorphic_v<InputState>);

ARU_TEST("windowing.InputState key transitions and repeat filtering") {
    auto input = InputState{};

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
    auto input = InputState{};

    input.beginFrame();
    ARU_EXPECT(!input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonPressed(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonReleased(MouseButton::Left));

    input.applyEvent(Event{.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left});
    ARU_EXPECT(input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT(input.isMouseButtonPressed(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonReleased(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonDown(MouseButton::Right));

    input.beginFrame();
    ARU_EXPECT(input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonPressed(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonReleased(MouseButton::Left));

    input.applyEvent(Event{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left});
    ARU_EXPECT(!input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonPressed(MouseButton::Left));
    ARU_EXPECT(input.isMouseButtonReleased(MouseButton::Left));

    input.beginFrame();
    ARU_EXPECT(!input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonPressed(MouseButton::Left));
    ARU_EXPECT(!input.isMouseButtonReleased(MouseButton::Left));
}

ARU_TEST("windowing.InputState cursor deltas and scroll accumulation") {
    auto input = InputState{};

    input.beginFrame();
    // First MouseMoved initializes cursor position without producing a delta spike.
    input.applyEvent(Event{.type = EventType::MouseMoved, .mouse_x = 100, .mouse_y = 200});
    ARU_EXPECT_EQ(input.mouseX(), 100);
    ARU_EXPECT_EQ(input.mouseY(), 200);
    ARU_EXPECT_EQ(input.mouseDeltaX(), 0);
    ARU_EXPECT_EQ(input.mouseDeltaY(), 0);

    input.applyEvent(Event{.type = EventType::MouseMoved, .mouse_x = 130, .mouse_y = 185});
    ARU_EXPECT_EQ(input.mouseX(), 130);
    ARU_EXPECT_EQ(input.mouseY(), 185);
    ARU_EXPECT_EQ(input.mouseDeltaX(), 30);
    ARU_EXPECT_EQ(input.mouseDeltaY(), -15);

    input.applyEvent(Event{.type = EventType::MouseMoved, .mouse_x = 140, .mouse_y = 195});
    ARU_EXPECT_EQ(input.mouseX(), 140);
    ARU_EXPECT_EQ(input.mouseY(), 195);
    ARU_EXPECT_EQ(input.mouseDeltaX(), 40);
    ARU_EXPECT_EQ(input.mouseDeltaY(), -5);

    input.applyEvent(Event{.type = EventType::MouseScrolled, .scroll_delta_x = 1.5f, .scroll_delta_y = -2.0f});
    input.applyEvent(Event{.type = EventType::MouseScrolled, .scroll_delta_x = -0.5f, .scroll_delta_y = 3.5f});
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
    auto input = InputState{};

    input.beginFrame();
    input.applyEvent(Event{.type = EventType::KeyDown, .key = KeyCode::Space});
    input.applyEvent(Event{.type = EventType::KeyDown, .key = KeyCode::Escape});
    input.applyEvent(Event{.type = EventType::KeyUp, .key = KeyCode::Escape});
    input.applyEvent(Event{.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left});
    input.applyEvent(Event{.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Right});
    input.applyEvent(Event{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Right});
    input.applyEvent(Event{.type = EventType::MouseMoved, .mouse_x = 10, .mouse_y = 20});
    input.applyEvent(Event{.type = EventType::MouseMoved, .mouse_x = 50, .mouse_y = 70});
    input.applyEvent(Event{.type = EventType::MouseScrolled, .scroll_delta_x = 2.0f, .scroll_delta_y = -1.0f});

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
    input.applyEvent(Event{.type = EventType::MouseMoved, .mouse_x = 500, .mouse_y = 600});
    ARU_EXPECT_EQ(input.mouseX(), 500);
    ARU_EXPECT_EQ(input.mouseY(), 600);
    ARU_EXPECT_EQ(input.mouseDeltaX(), 0);
    ARU_EXPECT_EQ(input.mouseDeltaY(), 0);
}

ARU_TEST("windowing.DynLib load, symbol resolution, and error handling") {
    const auto empty_lib = loadDynLib("");
    ARU_EXPECT(!empty_lib.has_value());
    if (!empty_lib.has_value()) {
        ARU_EXPECT_EQ(empty_lib.error().code, ErrorCode::InvalidArgument);
    }

#if defined(_WIN32)
    const auto missing_lib = loadDynLib("arunimesta_nonexistent_library_xyz.dll");
    ARU_EXPECT(!missing_lib.has_value());
    if (!missing_lib.has_value()) {
        ARU_EXPECT_EQ(missing_lib.error().code, ErrorCode::LibraryLoadFailed);
        ARU_EXPECT(missing_lib.error().native_code.has_value());
    }

    auto lib_result = loadDynLib("kernel32.dll");
    ARU_EXPECT(lib_result.has_value());
    if (!lib_result.has_value()) {
        return;
    }

    auto lib = std::move(lib_result.value());
    ARU_EXPECT(lib->isLoaded());
    ARU_EXPECT(!lib->path().empty());

    const auto pid_sym = lib->symbol<GetCurrentProcessIdFn>("GetCurrentProcessId");
    ARU_EXPECT(pid_sym.has_value());
    if (pid_sym.has_value()) {
        ARU_EXPECT(pid_sym.value() != nullptr);
        if (pid_sym.value() != nullptr) {
            const auto pid = pid_sym.value()();
            ARU_EXPECT(pid > 0u);
        }
    }

    const auto empty_sym = lib->symbolRaw("");
    ARU_EXPECT(!empty_sym.has_value());
    if (!empty_sym.has_value()) {
        ARU_EXPECT_EQ(empty_sym.error().code, ErrorCode::InvalidArgument);
    }

    const auto missing_sym = lib->symbolRaw("arunimesta_nonexistent_symbol_xyz");
    ARU_EXPECT(!missing_sym.has_value());
    if (!missing_sym.has_value()) {
        ARU_EXPECT_EQ(missing_sym.error().code, ErrorCode::NotFound);
        ARU_EXPECT(missing_sym.error().native_code.has_value());
    }
#endif
}

ARU_TEST("windowing.Context validation and hidden window lifecycle") {
    auto ctx_result = createContext();
    ARU_EXPECT(ctx_result.has_value());
    if (!ctx_result.has_value()) {
        return;
    }

    auto ctx = std::move(ctx_result.value());
    ARU_EXPECT_EQ(ctx->windowCount(), static_cast<size_t>(0u));

    const auto zero_width = ctx->createWindow(WindowDesc{
        .title  = "InvalidWidth",
        .extent = WindowExtent{0u, 720u},
        .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
    });
    ARU_EXPECT(!zero_width.has_value());
    if (!zero_width.has_value()) {
        ARU_EXPECT_EQ(zero_width.error().code, ErrorCode::InvalidArgument);
    }
    ARU_EXPECT_EQ(ctx->windowCount(), static_cast<size_t>(0u));

    const auto zero_height = ctx->createWindow(WindowDesc{
        .title  = "InvalidHeight",
        .extent = WindowExtent{1280u, 0u},
        .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
    });
    ARU_EXPECT(!zero_height.has_value());
    if (!zero_height.has_value()) {
        ARU_EXPECT_EQ(zero_height.error().code, ErrorCode::InvalidArgument);
    }
    ARU_EXPECT_EQ(ctx->windowCount(), static_cast<size_t>(0u));

    const auto invalid_title = ctx->createWindow(WindowDesc{
        .title  = std::string{"\xFF\xFE"},
        .extent = WindowExtent{640u, 360u},
        .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
    });
    ARU_EXPECT(!invalid_title.has_value());
    if (!invalid_title.has_value()) {
        ARU_EXPECT_EQ(invalid_title.error().code, ErrorCode::InvalidArgument);
    }
    ARU_EXPECT_EQ(ctx->windowCount(), static_cast<size_t>(0u));

    auto win_result = ctx->createWindow(WindowDesc{
        .title  = "HiddenTest",
        .extent = WindowExtent{640u, 360u},
        .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
    });
    ARU_EXPECT(win_result.has_value());
    if (!win_result.has_value()) {
        return;
    }

    auto       win    = std::move(win_result.value());
    const auto win_id = win->id();
    ARU_EXPECT_EQ(ctx->windowCount(), static_cast<size_t>(1u));
    ARU_EXPECT(win_id > 0u);
    ARU_EXPECT_EQ(win->extent(), (WindowExtent{640u, 360u}));
    ARU_EXPECT_EQ(win->title(), std::string_view{"HiddenTest"});
    ARU_EXPECT(!win->isVisible());
    ARU_EXPECT(!win->shouldClose());
    ARU_EXPECT(win->nativeSurfaceHandle().isValid());

    const auto set_utf8 = win->setTitle("Arunimesta — Uji UTF-8");
    ARU_EXPECT(set_utf8.has_value());
    ARU_EXPECT_EQ(win->title(), std::string_view{"Arunimesta — Uji UTF-8"});

    const auto set_bad_utf8 = win->setTitle(std::string_view{"\xFF"});
    ARU_EXPECT(!set_bad_utf8.has_value());
    if (!set_bad_utf8.has_value()) {
        ARU_EXPECT_EQ(set_bad_utf8.error().code, ErrorCode::InvalidArgument);
    }
    ARU_EXPECT_EQ(win->title(), std::string_view{"Arunimesta — Uji UTF-8"});

    ctx->pollEvents();
    const auto polled_events = ctx->events();
    ARU_EXPECT(polled_events.size() < static_cast<size_t>(100000u));

    win->requestClose();
    ARU_EXPECT(win->shouldClose());

    win.reset();
    ARU_EXPECT_EQ(ctx->windowCount(), static_cast<size_t>(0u));
}

ARU_TEST("windowing.Context out-of-order destruction detaches window safely") {
    auto ctx_result = createContext();
    ARU_EXPECT(ctx_result.has_value());
    if (!ctx_result.has_value()) {
        return;
    }

    auto ctx        = std::move(ctx_result.value());
    auto win_result = ctx->createWindow(WindowDesc{
        .title  = "OutOfOrderHiddenTest",
        .extent = WindowExtent{320u, 240u},
        .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
    });
    ARU_EXPECT(win_result.has_value());
    if (!win_result.has_value()) {
        return;
    }

    auto win = std::move(win_result.value());
    ARU_EXPECT_EQ(ctx->windowCount(), static_cast<size_t>(1u));
    ARU_EXPECT(win->nativeSurfaceHandle().isValid());

    // Destroy Context before WindowHandle; Window::~Window must not touch freed Context.
    ctx.reset();
    ARU_EXPECT(!win->nativeSurfaceHandle().isValid());
    win.reset();
}

ARU_TEST("windowing.Context repeated create and destroy cycles") {
    for (auto cycle = int{0}; cycle < 2; ++cycle) {
        auto ctx_result = createContext();
        ARU_EXPECT(ctx_result.has_value());
        if (!ctx_result.has_value()) {
            return;
        }

        auto ctx = std::move(ctx_result.value());
        ARU_EXPECT_EQ(ctx->windowCount(), static_cast<size_t>(0u));

        auto win_result = ctx->createWindow(WindowDesc{
            .title  = (cycle == 0) ? "CycleOne" : "CycleTwo",
            .extent = WindowExtent{320u, 240u},
            .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
        });
        ARU_EXPECT(win_result.has_value());
        if (!win_result.has_value()) {
            return;
        }

        auto win = std::move(win_result.value());
        ARU_EXPECT(!win->isVisible());
        ARU_EXPECT(win->nativeSurfaceHandle().isValid());
        ARU_EXPECT_EQ(ctx->windowCount(), static_cast<size_t>(1u));

        ctx->pollEvents();
        ARU_EXPECT(ctx->events().size() < static_cast<size_t>(100000u));
    }
}

ARU_TEST("windowing.waitEvents and TextInput event") {
    static_assert(std::is_trivially_copyable_v<Event>);
    static_assert(infinite_wait_ms == 0xFFFFFFFFu);

    ARU_EXPECT_EQ(infinite_wait_ms, 0xFFFFFFFFu);

    const auto text_event = Event{.type = EventType::TextInput, .codepoint = 0x1F600u};
    ARU_EXPECT_EQ(text_event.type, EventType::TextInput);
    ARU_EXPECT_EQ(text_event.codepoint, 0x1F600u);

    auto input = InputState{};
    input.beginFrame();
    input.applyEvent(text_event);
    ARU_EXPECT(!input.isKeyDown(KeyCode::A));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::A));
    ARU_EXPECT(!input.isKeyDown(KeyCode::Space));
    ARU_EXPECT(!input.isKeyPressed(KeyCode::Space));
    ARU_EXPECT(!input.isMouseButtonDown(MouseButton::Left));
    ARU_EXPECT_EQ(input.mouseDeltaX(), 0);
    ARU_EXPECT_EQ(input.mouseDeltaY(), 0);

    auto ctx_result = createContext();
    ARU_EXPECT(ctx_result.has_value());
    if (!ctx_result.has_value()) {
        return;
    }

    auto ctx        = std::move(ctx_result.value());
    auto win_result = ctx->createWindow(WindowDesc{
        .title  = "WaitEventsHiddenTest",
        .extent = WindowExtent{320u, 240u},
        .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
    });
    ARU_EXPECT(win_result.has_value());
    if (!win_result.has_value()) {
        return;
    }
    auto win = std::move(win_result.value());
    ARU_EXPECT(!win->isVisible());

    const auto start_zero = std::chrono::steady_clock::now();
    ctx->waitEvents(0u);
    const auto elapsed_zero = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start_zero
    );
    ARU_EXPECT(elapsed_zero.count() < 1000);

    const auto start_short = std::chrono::steady_clock::now();
    ctx->waitEvents(5u);
    const auto elapsed_short = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start_short
    );
    ARU_EXPECT(elapsed_short.count() < 1000);
}

ARU_TEST("windowing.KeyCode Delete enum value and InputState round-trip") {
    static_assert(static_cast<uint32_t>(KeyCode::Delete) == 64u);
    static_assert(static_cast<uint32_t>(KeyCode::Count) == 65u);
    ARU_EXPECT_EQ(static_cast<uint32_t>(KeyCode::Delete), 64u);

    auto input = InputState{};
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
    auto ctx_result = createContext();
    ARU_EXPECT(ctx_result.has_value());
    if (!ctx_result.has_value()) {
        return;
    }

    auto ctx        = std::move(ctx_result.value());
    auto win_result = ctx->createWindow(WindowDesc{
        .title  = "IconHiddenTest",
        .extent = WindowExtent{320u, 240u},
        .flags  = Flags<WindowFlag>{WindowFlag::Resizable}
    });
    ARU_EXPECT(win_result.has_value());
    if (!win_result.has_value()) {
        return;
    }
    auto win = std::move(win_result.value());

    const auto empty_bytes = std::vector<std::byte>{};
    const auto zero_w      = win->setIconRgba8(0u, 16u, empty_bytes);
    ARU_EXPECT(!zero_w.has_value());
    if (!zero_w.has_value()) {
        ARU_EXPECT_EQ(zero_w.error().code, ErrorCode::InvalidArgument);
    }

    const auto zero_h = win->setIconRgba8(16u, 0u, empty_bytes);
    ARU_EXPECT(!zero_h.has_value());
    if (!zero_h.has_value()) {
        ARU_EXPECT_EQ(zero_h.error().code, ErrorCode::InvalidArgument);
    }

    const auto short_bytes    = std::vector<std::byte>(16u * 16u * 4u - 1u, std::byte{0xFF});
    const auto bad_size_short = win->setIconRgba8(16u, 16u, short_bytes);
    ARU_EXPECT(!bad_size_short.has_value());
    if (!bad_size_short.has_value()) {
        ARU_EXPECT_EQ(bad_size_short.error().code, ErrorCode::InvalidArgument);
    }

    const auto long_bytes    = std::vector<std::byte>(16u * 16u * 4u + 4u, std::byte{0xFF});
    const auto bad_size_long = win->setIconRgba8(16u, 16u, long_bytes);
    ARU_EXPECT(!bad_size_long.has_value());
    if (!bad_size_long.has_value()) {
        ARU_EXPECT_EQ(bad_size_long.error().code, ErrorCode::InvalidArgument);
    }

    auto make_pattern = [](uint32_t w, uint32_t h, uint8_t seed) -> std::vector<std::byte> {
        auto buf = std::vector<std::byte>(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
        for (auto y = uint32_t{0u}; y < h; ++y) {
            for (auto x = uint32_t{0u}; x < w; ++x) {
                const auto idx = (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4u;
                buf[idx + 0u]  = static_cast<std::byte>((x * 7u + seed) & 0xFFu);
                buf[idx + 1u]  = static_cast<std::byte>((y * 11u + seed) & 0xFFu);
                buf[idx + 2u]  = static_cast<std::byte>(((x + y) * 5u + seed) & 0xFFu);
                buf[idx + 3u]  = std::byte{0xFF};
            }
        }
        return buf;
    };

    const auto icon_16     = make_pattern(16u, 16u, 1u);
    const auto icon_96x48  = make_pattern(96u, 48u, 42u);
    const auto icon_16b    = make_pattern(16u, 16u, 99u);

    ARU_EXPECT(win->setIconRgba8(16u, 16u, icon_16).has_value());
    // Exercises proportional downsampling (>64 on width -> max 64x64).
    ARU_EXPECT(win->setIconRgba8(96u, 48u, icon_96x48).has_value());
    // Re-applying icon replaces previous native icon cleanly without leak.
    ARU_EXPECT(win->setIconRgba8(16u, 16u, icon_16b).has_value());
}

int main() {
    return aru::test::runAllTests();
}
