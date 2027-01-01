module;
#include <algorithm>
#include <cmath>
#include <type_traits>

export module aru.renderer:render2d.Camera2D;

import aru.core;

export namespace aru::render2d {
    struct Camera2D {
        aru::math::Vec2 position{0.0f, 0.0f};
        float           rotation_radians{0.0f};
        float           zoom{1.0f};
        aru::math::Vec2 viewport_size{1280.0f, 720.0f};

        [[nodiscard]] constexpr float safeZoom() const noexcept {
            return (zoom > 0.05f) ? zoom : 0.05f;
        }

        [[nodiscard]] aru::math::Mat4 viewMatrix() const noexcept {
            const auto z = safeZoom();
            const auto t = aru::math::Mat4::translate({-position.x, -position.y, 0.0f});
            const auto r = aru::math::Mat4::rotateZ(-rotation_radians);
            const auto s = aru::math::Mat4::scale({z, z, 1.0f});
            return s * r * t;
        }

        [[nodiscard]] aru::math::Mat4 projectionMatrix() const noexcept {
            const auto half_w = std::max(viewport_size.x, 1.0f) * 0.5f;
            const auto half_h = std::max(viewport_size.y, 1.0f) * 0.5f;
            return aru::math::Mat4::ortho(-half_w, half_w, -half_h, half_h, -100.0f, 100.0f);
        }

        [[nodiscard]] aru::math::Mat4 viewProjectionMatrix() const noexcept {
            return projectionMatrix() * viewMatrix();
        }

        [[nodiscard]] aru::math::Vec2 screenToWorld(aru::math::Vec2 screen_pos) const noexcept {
            const auto half_w   = std::max(viewport_size.x, 1.0f) * 0.5f;
            const auto half_h   = std::max(viewport_size.y, 1.0f) * 0.5f;
            const auto view     = aru::math::Vec2{screen_pos.x - half_w, half_h - screen_pos.y};
            const auto unscaled = view / safeZoom();
            const auto c        = std::cos(rotation_radians);
            const auto s        = std::sin(rotation_radians);
            const auto rotated  = aru::math::Vec2{
                unscaled.x * c - unscaled.y * s,
                unscaled.x * s + unscaled.y * c
            };
            return position + rotated;
        }

        [[nodiscard]] aru::math::Vec2 worldToScreen(aru::math::Vec2 world_pos) const noexcept {
            const auto half_w  = std::max(viewport_size.x, 1.0f) * 0.5f;
            const auto half_h  = std::max(viewport_size.y, 1.0f) * 0.5f;
            const auto rel     = world_pos - position;
            const auto c       = std::cos(rotation_radians);
            const auto s       = std::sin(rotation_radians);
            const auto rotated = aru::math::Vec2{
                rel.x * c + rel.y * s,
                -rel.x * s + rel.y * c
            };
            const auto view = rotated * safeZoom();
            return {half_w + view.x, half_h - view.y};
        }

        constexpr void pan(aru::math::Vec2 world_delta) noexcept {
            position += world_delta;
        }

        void panByScreenDelta(aru::math::Vec2 screen_delta_pixels) noexcept {
            const auto unscaled = aru::math::Vec2{-screen_delta_pixels.x, screen_delta_pixels.y} / safeZoom();
            const auto c        = std::cos(rotation_radians);
            const auto s        = std::sin(rotation_radians);
            position += aru::math::Vec2{
                unscaled.x * c - unscaled.y * s,
                unscaled.x * s + unscaled.y * c
            };
        }

        void zoomAt(float factor, aru::math::Vec2 screen_anchor) noexcept {
            if (!(factor > 0.0f) || !std::isfinite(factor)) {
                return;
            }
            const auto world_before = screenToWorld(screen_anchor);
            const auto next_zoom    = zoom * factor;
            zoom                    = (next_zoom > 0.05f) ? next_zoom : 0.05f;
            const auto world_after  = screenToWorld(screen_anchor);
            position += (world_before - world_after);
        }
    };

    static_assert(std::is_trivially_copyable_v<Camera2D>);
}
