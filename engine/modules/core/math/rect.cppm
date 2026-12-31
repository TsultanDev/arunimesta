export module aru.core:math.Rect;

import :math.Vec;

export namespace aru::math {
    struct EdgeInsets {
        float left{0.0f};
        float top{0.0f};
        float right{0.0f};
        float bottom{0.0f};

        [[nodiscard]] static constexpr EdgeInsets uniform(float value) noexcept {
            return {value, value, value, value};
        }

        [[nodiscard]] static constexpr EdgeInsets symmetric(float horizontal, float vertical) noexcept {
            return {horizontal, vertical, horizontal, vertical};
        }

        [[nodiscard]] constexpr float horizontalTotal() const noexcept { return left + right; }
        [[nodiscard]] constexpr float verticalTotal() const noexcept { return top + bottom; }

        [[nodiscard]] constexpr bool operator==(const EdgeInsets&) const noexcept = default;
    };

    struct Rect {
        float x{0.0f};
        float y{0.0f};
        float width{0.0f};
        float height{0.0f};

        [[nodiscard]] constexpr float right() const noexcept { return x + width; }
        [[nodiscard]] constexpr float bottom() const noexcept { return y + height; }
        [[nodiscard]] constexpr Vec2  position() const noexcept { return {x, y}; }
        [[nodiscard]] constexpr Vec2  size() const noexcept { return {width, height}; }
        [[nodiscard]] constexpr Vec2  center() const noexcept { return {x + width * 0.5f, y + height * 0.5f}; }
        [[nodiscard]] constexpr bool  empty() const noexcept { return width <= 0.0f || height <= 0.0f; }

        [[nodiscard]] constexpr bool contains(const Vec2& point) const noexcept {
            if (empty()) {
                return false;
            }
            return point.x >= x && point.x < right() && point.y >= y && point.y < bottom();
        }

        [[nodiscard]] constexpr Rect intersect(const Rect& other) const noexcept {
            if (empty() || other.empty()) {
                return {};
            }
            const float x0 = (x > other.x) ? x : other.x;
            const float y0 = (y > other.y) ? y : other.y;
            const float r0 = right();
            const float r1 = other.right();
            const float b0 = bottom();
            const float b1 = other.bottom();
            const float x1 = (r0 < r1) ? r0 : r1;
            const float y1 = (b0 < b1) ? b0 : b1;
            if (x1 <= x0 || y1 <= y0) {
                return {};
            }
            return {x0, y0, x1 - x0, y1 - y0};
        }

        [[nodiscard]] constexpr Rect inset(const EdgeInsets& padding) const noexcept {
            const float newWidth  = width - padding.horizontalTotal();
            const float newHeight = height - padding.verticalTotal();
            return {
                x + padding.left,
                y + padding.top,
                (newWidth > 0.0f) ? newWidth : 0.0f,
                (newHeight > 0.0f) ? newHeight : 0.0f
            };
        }

        [[nodiscard]] constexpr bool operator==(const Rect&) const noexcept = default;
    };
}
