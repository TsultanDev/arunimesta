module;
#include <algorithm>
#include <cmath>
#include <type_traits>

export module aru.renderer:render2d.Camera2D;

import aru.core;

export namespace aru::render2d {
    struct Camera2D {
        aru::math::Vec2 position{0.0f, 0.0f};
        float           rotationRadians{0.0f};
        float           zoom{1.0f};
        aru::math::Vec2 viewportSize{1280.0f, 720.0f};

        [[nodiscard]] constexpr float safeZoom() const noexcept {
            return (zoom > 0.05f) ? zoom : 0.05f;
        }

        [[nodiscard]] aru::math::Mat4 viewMatrix() const noexcept {
            const float           z = safeZoom();
            const aru::math::Mat4 t = aru::math::Mat4::translate({-position.x, -position.y, 0.0f});
            const aru::math::Mat4 r = aru::math::Mat4::rotateZ(-rotationRadians);
            const aru::math::Mat4 s = aru::math::Mat4::scale({z, z, 1.0f});
            return s * r * t;
        }

        [[nodiscard]] aru::math::Mat4 projectionMatrix() const noexcept {
            const float halfW = std::max(viewportSize.x, 1.0f) * 0.5f;
            const float halfH = std::max(viewportSize.y, 1.0f) * 0.5f;
            return aru::math::Mat4::ortho(-halfW, halfW, -halfH, halfH, -100.0f, 100.0f);
        }

        [[nodiscard]] aru::math::Mat4 viewProjectionMatrix() const noexcept {
            return projectionMatrix() * viewMatrix();
        }

        [[nodiscard]] aru::math::Vec2 screenToWorld(aru::math::Vec2 screenPos) const noexcept {
            const float           halfW    = std::max(viewportSize.x, 1.0f) * 0.5f;
            const float           halfH    = std::max(viewportSize.y, 1.0f) * 0.5f;
            const aru::math::Vec2 view     = {screenPos.x - halfW, halfH - screenPos.y};
            const aru::math::Vec2 unscaled = view / safeZoom();
            const float           c        = std::cos(rotationRadians);
            const float           s        = std::sin(rotationRadians);
            const aru::math::Vec2 rotated  = {
                unscaled.x * c - unscaled.y * s,
                unscaled.x * s + unscaled.y * c
            };
            return position + rotated;
        }

        [[nodiscard]] aru::math::Vec2 worldToScreen(aru::math::Vec2 worldPos) const noexcept {
            const float           halfW   = std::max(viewportSize.x, 1.0f) * 0.5f;
            const float           halfH   = std::max(viewportSize.y, 1.0f) * 0.5f;
            const aru::math::Vec2 rel     = worldPos - position;
            const float           c       = std::cos(rotationRadians);
            const float           s       = std::sin(rotationRadians);
            const aru::math::Vec2 rotated = {
                rel.x * c + rel.y * s,
                -rel.x * s + rel.y * c
            };
            const aru::math::Vec2 view = rotated * safeZoom();
            return {halfW + view.x, halfH - view.y};
        }

        constexpr void pan(aru::math::Vec2 worldDelta) noexcept {
            position += worldDelta;
        }

        void panByScreenDelta(aru::math::Vec2 screenDeltaPixels) noexcept {
            const aru::math::Vec2 unscaled = aru::math::Vec2{-screenDeltaPixels.x, screenDeltaPixels.y} / safeZoom();
            const float           c        = std::cos(rotationRadians);
            const float           s        = std::sin(rotationRadians);
            position += aru::math::Vec2{
                unscaled.x * c - unscaled.y * s,
                unscaled.x * s + unscaled.y * c
            };
        }

        void zoomAt(float factor, aru::math::Vec2 screenAnchor) noexcept {
            if (!(factor > 0.0f) || !std::isfinite(factor)) {
                return;
            }
            const aru::math::Vec2 worldBefore = screenToWorld(screenAnchor);
            const float           nextZoom    = zoom * factor;
            zoom                              = (nextZoom > 0.05f) ? nextZoom : 0.05f;
            const aru::math::Vec2 worldAfter  = screenToWorld(screenAnchor);
            position += (worldBefore - worldAfter);
        }
    };

    static_assert(std::is_trivially_copyable_v<Camera2D>);
}
