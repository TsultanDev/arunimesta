module;
#include <array>
#include <cstddef>
#include <cstdint>

export module aru.core:windowing.Input;

import :windowing.Event;

export namespace aru::windowing {
    class InputState {
        static constexpr size_t keyCount         = static_cast<size_t>(KeyCode::Count);
        static constexpr size_t mouseButtonCount = static_cast<size_t>(MouseButton::Count);

        std::array<bool, keyCount>         keysDown{};
        std::array<bool, keyCount>         keysPressed{};
        std::array<bool, keyCount>         keysReleased{};
        std::array<bool, mouseButtonCount> mouseDown{};
        std::array<bool, mouseButtonCount> mousePressed{};
        std::array<bool, mouseButtonCount> mouseReleased{};
        int32_t                            cursorX{0};
        int32_t                            cursorY{0};
        int32_t                            deltaX{0};
        int32_t                            deltaY{0};
        bool                               hasCursorPosition{false};
        float                              wheelX{0.0f};
        float                              wheelY{0.0f};

        public:
        InputState() noexcept = default;

        void beginFrame() noexcept;
        void applyEvent(const Event& event) noexcept;
        void clearAll() noexcept;

        [[nodiscard]] bool isKeyDown(KeyCode key) const noexcept;
        [[nodiscard]] bool isKeyPressed(KeyCode key) const noexcept;
        [[nodiscard]] bool isKeyReleased(KeyCode key) const noexcept;

        [[nodiscard]] bool isMouseButtonDown(MouseButton button) const noexcept;
        [[nodiscard]] bool isMouseButtonPressed(MouseButton button) const noexcept;
        [[nodiscard]] bool isMouseButtonReleased(MouseButton button) const noexcept;

        [[nodiscard]] int32_t mouseX() const noexcept;
        [[nodiscard]] int32_t mouseY() const noexcept;
        [[nodiscard]] int32_t mouseDeltaX() const noexcept;
        [[nodiscard]] int32_t mouseDeltaY() const noexcept;

        [[nodiscard]] float scrollDeltaX() const noexcept;
        [[nodiscard]] float scrollDeltaY() const noexcept;
    };
}
