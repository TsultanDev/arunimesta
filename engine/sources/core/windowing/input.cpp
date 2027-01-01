module;
#include <cstddef>
#include <cstdint>

module aru.core;

import :windowing.Event;
import :windowing.Input;

namespace aru::windowing {
    namespace {
        [[nodiscard]] constexpr bool isValidKey(KeyCode key) noexcept {
            return static_cast<size_t>(key) < static_cast<size_t>(KeyCode::Count);
        }

        [[nodiscard]] constexpr bool isValidMouseButton(MouseButton button) noexcept {
            return static_cast<size_t>(button) < static_cast<size_t>(MouseButton::Count);
        }
    }

    void InputState::beginFrame() noexcept {
        keys_pressed.fill(false);
        keys_released.fill(false);
        mouse_pressed.fill(false);
        mouse_released.fill(false);
        delta_x = 0;
        delta_y = 0;
        wheel_x = 0.0f;
        wheel_y = 0.0f;
    }

    void InputState::applyEvent(const Event& event) noexcept {
        switch (event.type) {
            case EventType::KeyDown: {
                if (isValidKey(event.key)) {
                    const auto idx = static_cast<size_t>(event.key);
                    if (!event.repeated && !keys_down[idx]) {
                        keys_pressed[idx] = true;
                    }
                    keys_down[idx] = true;
                }
                break;
            }
            case EventType::KeyUp: {
                if (isValidKey(event.key)) {
                    const auto idx     = static_cast<size_t>(event.key);
                    keys_down[idx]     = false;
                    keys_released[idx] = true;
                }
                break;
            }
            case EventType::MouseButtonDown: {
                if (isValidMouseButton(event.mouse_button)) {
                    const auto idx = static_cast<size_t>(event.mouse_button);
                    if (!mouse_down[idx]) {
                        mouse_pressed[idx] = true;
                    }
                    mouse_down[idx] = true;
                }
                break;
            }
            case EventType::MouseButtonUp: {
                if (isValidMouseButton(event.mouse_button)) {
                    const auto idx      = static_cast<size_t>(event.mouse_button);
                    mouse_down[idx]     = false;
                    mouse_released[idx] = true;
                }
                break;
            }
            case EventType::MouseMoved: {
                if (has_cursor_position) {
                    delta_x += (event.mouse_x - cursor_x);
                    delta_y += (event.mouse_y - cursor_y);
                }
                cursor_x            = event.mouse_x;
                cursor_y            = event.mouse_y;
                has_cursor_position = true;
                break;
            }
            case EventType::MouseScrolled: {
                wheel_x += event.scroll_delta_x;
                wheel_y += event.scroll_delta_y;
                break;
            }
            case EventType::WindowUnfocused: {
                clearAll();
                break;
            }
            case EventType::None:
            case EventType::WindowCloseRequested:
            case EventType::WindowResized:
            case EventType::WindowMinimized:
            case EventType::WindowRestored:
            case EventType::WindowFocused:
            default:
                break;
        }
    }

    void InputState::clearAll() noexcept {
        keys_down.fill(false);
        keys_pressed.fill(false);
        keys_released.fill(false);
        mouse_down.fill(false);
        mouse_pressed.fill(false);
        mouse_released.fill(false);
        delta_x             = 0;
        delta_y             = 0;
        wheel_x             = 0.0f;
        wheel_y             = 0.0f;
        has_cursor_position = false;
    }

    bool InputState::isKeyDown(KeyCode key) const noexcept {
        return isValidKey(key) && keys_down[static_cast<size_t>(key)];
    }

    bool InputState::isKeyPressed(KeyCode key) const noexcept {
        return isValidKey(key) && keys_pressed[static_cast<size_t>(key)];
    }

    bool InputState::isKeyReleased(KeyCode key) const noexcept {
        return isValidKey(key) && keys_released[static_cast<size_t>(key)];
    }

    bool InputState::isMouseButtonDown(MouseButton button) const noexcept {
        return isValidMouseButton(button) && mouse_down[static_cast<size_t>(button)];
    }

    bool InputState::isMouseButtonPressed(MouseButton button) const noexcept {
        return isValidMouseButton(button) && mouse_pressed[static_cast<size_t>(button)];
    }

    bool InputState::isMouseButtonReleased(MouseButton button) const noexcept {
        return isValidMouseButton(button) && mouse_released[static_cast<size_t>(button)];
    }

    int32_t InputState::mouseX() const noexcept { return cursor_x; }
    int32_t InputState::mouseY() const noexcept { return cursor_y; }
    int32_t InputState::mouseDeltaX() const noexcept { return delta_x; }
    int32_t InputState::mouseDeltaY() const noexcept { return delta_y; }
    float   InputState::scrollDeltaX() const noexcept { return wheel_x; }
    float   InputState::scrollDeltaY() const noexcept { return wheel_y; }
}
