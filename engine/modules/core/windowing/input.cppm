module;
#include <array>
#include <cstddef>
#include <cstdint>

export module aru.core:windowing.Input;

import :windowing.Event;

export namespace aru::windowing {
    class InputState {
        static constexpr auto key_count          = static_cast<size_t>(KeyCode::Count);
        static constexpr auto mouse_button_count = static_cast<size_t>(MouseButton::Count);

        std::array<bool, key_count>          keys_down{};
        std::array<bool, key_count>          keys_pressed{};
        std::array<bool, key_count>          keys_released{};
        std::array<bool, mouse_button_count> mouse_down{};
        std::array<bool, mouse_button_count> mouse_pressed{};
        std::array<bool, mouse_button_count> mouse_released{};
        int32_t                              cursor_x{0};
        int32_t                              cursor_y{0};
        int32_t                              delta_x{0};
        int32_t                              delta_y{0};
        bool                                 has_cursor_position{false};
        float                                wheel_x{0.0f};
        float                                wheel_y{0.0f};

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
