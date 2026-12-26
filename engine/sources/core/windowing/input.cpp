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
        keysPressed.fill(false);
        keysReleased.fill(false);
        mousePressed.fill(false);
        mouseReleased.fill(false);
        deltaX = 0;
        deltaY = 0;
        wheelX = 0.0f;
        wheelY = 0.0f;
    }

    void InputState::applyEvent(const Event& event) noexcept {
        switch (event.type) {
            case EventType::KeyDown: {
                if (isValidKey(event.key)) {
                    const size_t idx = static_cast<size_t>(event.key);
                    if (!event.repeated && !keysDown[idx]) {
                        keysPressed[idx] = true;
                    }
                    keysDown[idx] = true;
                }
                break;
            }
            case EventType::KeyUp: {
                if (isValidKey(event.key)) {
                    const size_t idx  = static_cast<size_t>(event.key);
                    keysDown[idx]     = false;
                    keysReleased[idx] = true;
                }
                break;
            }
            case EventType::MouseButtonDown: {
                if (isValidMouseButton(event.mouseButton)) {
                    const size_t idx = static_cast<size_t>(event.mouseButton);
                    if (!mouseDown[idx]) {
                        mousePressed[idx] = true;
                    }
                    mouseDown[idx] = true;
                }
                break;
            }
            case EventType::MouseButtonUp: {
                if (isValidMouseButton(event.mouseButton)) {
                    const size_t idx   = static_cast<size_t>(event.mouseButton);
                    mouseDown[idx]     = false;
                    mouseReleased[idx] = true;
                }
                break;
            }
            case EventType::MouseMoved: {
                if (hasCursorPosition) {
                    deltaX += (event.mouseX - cursorX);
                    deltaY += (event.mouseY - cursorY);
                }
                cursorX           = event.mouseX;
                cursorY           = event.mouseY;
                hasCursorPosition = true;
                break;
            }
            case EventType::MouseScrolled: {
                wheelX += event.scrollDeltaX;
                wheelY += event.scrollDeltaY;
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
        keysDown.fill(false);
        keysPressed.fill(false);
        keysReleased.fill(false);
        mouseDown.fill(false);
        mousePressed.fill(false);
        mouseReleased.fill(false);
        deltaX            = 0;
        deltaY            = 0;
        wheelX            = 0.0f;
        wheelY            = 0.0f;
        hasCursorPosition = false;
    }

    bool InputState::isKeyDown(KeyCode key) const noexcept {
        return isValidKey(key) && keysDown[static_cast<size_t>(key)];
    }

    bool InputState::isKeyPressed(KeyCode key) const noexcept {
        return isValidKey(key) && keysPressed[static_cast<size_t>(key)];
    }

    bool InputState::isKeyReleased(KeyCode key) const noexcept {
        return isValidKey(key) && keysReleased[static_cast<size_t>(key)];
    }

    bool InputState::isMouseButtonDown(MouseButton button) const noexcept {
        return isValidMouseButton(button) && mouseDown[static_cast<size_t>(button)];
    }

    bool InputState::isMouseButtonPressed(MouseButton button) const noexcept {
        return isValidMouseButton(button) && mousePressed[static_cast<size_t>(button)];
    }

    bool InputState::isMouseButtonReleased(MouseButton button) const noexcept {
        return isValidMouseButton(button) && mouseReleased[static_cast<size_t>(button)];
    }

    int32_t InputState::mouseX() const noexcept { return cursorX; }
    int32_t InputState::mouseY() const noexcept { return cursorY; }
    int32_t InputState::mouseDeltaX() const noexcept { return deltaX; }
    int32_t InputState::mouseDeltaY() const noexcept { return deltaY; }
    float   InputState::scrollDeltaX() const noexcept { return wheelX; }
    float   InputState::scrollDeltaY() const noexcept { return wheelY; }
}
