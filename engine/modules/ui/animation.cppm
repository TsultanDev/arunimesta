module;
#include <cstdint>
#include <vector>

export module aru.ui:Animation;

import aru.core;
import :Types;

export namespace aru::ui {
    enum class EasingKind : uint32_t {
        Linear         = 0,
        EaseOutCubic   = 1,
        EaseInOutCubic = 2,
        EaseOutExpo    = 3,
        EaseOutQuint   = 4,
        EaseOutBack    = 5
    };

    struct CubicBezier {
        float x1{0.25f};
        float y1{0.1f};
        float x2{0.25f};
        float y2{1.0f};
    };

    [[nodiscard]] float evaluateEasing(EasingKind kind, float t) noexcept;
    [[nodiscard]] float evaluateCubicBezier(const CubicBezier& curve, float t) noexcept;

    [[nodiscard]] constexpr float lerpFloat(float a, float b, float t) noexcept {
        return a + (b - a) * t;
    }

    [[nodiscard]] constexpr aru::math::Vec2 lerpVec2(
        const aru::math::Vec2& a,
        const aru::math::Vec2& b,
        float                  t
    ) noexcept {
        return {
            lerpFloat(a.x, b.x, t),
            lerpFloat(a.y, b.y, t)
        };
    }

    [[nodiscard]] constexpr aru::math::Rect lerpRect(
        const aru::math::Rect& a,
        const aru::math::Rect& b,
        float                  t
    ) noexcept {
        return {
            lerpFloat(a.x, b.x, t),
            lerpFloat(a.y, b.y, t),
            lerpFloat(a.width, b.width, t),
            lerpFloat(a.height, b.height, t)
        };
    }

    [[nodiscard]] constexpr Color lerpColor(
        const Color& a,
        const Color& b,
        float        t
    ) noexcept {
        return {
            lerpFloat(a.r, b.r, t),
            lerpFloat(a.g, b.g, t),
            lerpFloat(a.b, b.b, t),
            lerpFloat(a.a, b.a, t)
        };
    }

    struct SpringConfig {
        float stiffness{320.0f};
        float damping{28.0f};
        float mass{1.0f};
        float epsilon{0.001f};
    };

    [[nodiscard]] constexpr SpringConfig springSnappy() noexcept {
        return {480.0f, 36.0f, 1.0f, 0.001f};
    }

    [[nodiscard]] constexpr SpringConfig springSmooth() noexcept {
        return {280.0f, 28.0f, 1.0f, 0.001f};
    }

    [[nodiscard]] constexpr SpringConfig springGentle() noexcept {
        return {180.0f, 24.0f, 1.0f, 0.001f};
    }

    struct SpringState {
        float value{0.0f};
        float velocity{0.0f};
        float target{0.0f};
        bool  settled{true};
    };

    bool stepSpring(SpringState& state, float dt, const SpringConfig& config = springSmooth()) noexcept;

    struct SpringVec2 {
        SpringState x{};
        SpringState y{};

        void snap(aru::math::Vec2 v) noexcept;
        void setTarget(aru::math::Vec2 target) noexcept;
        bool step(float dt, const SpringConfig& config = springSmooth()) noexcept;
        [[nodiscard]] aru::math::Vec2 value() const noexcept { return {x.value, y.value}; }
        [[nodiscard]] bool            isSettled() const noexcept { return x.settled && y.settled; }
    };

    struct SpringRect {
        SpringState x{};
        SpringState y{};
        SpringState width{};
        SpringState height{};

        void snap(const aru::math::Rect& r) noexcept;
        void setTarget(const aru::math::Rect& target) noexcept;
        bool step(float dt, const SpringConfig& config = springSmooth()) noexcept;
        [[nodiscard]] aru::math::Rect value() const noexcept { return {x.value, y.value, width.value, height.value}; }
        [[nodiscard]] bool            isSettled() const noexcept {
            return x.settled && y.settled && width.settled && height.settled;
        }
    };

    struct SpringColor {
        SpringState r{};
        SpringState g{};
        SpringState b{};
        SpringState a{};

        void snap(const Color& c) noexcept;
        void setTarget(const Color& target) noexcept;
        bool step(float dt, const SpringConfig& config = springSmooth()) noexcept;
        [[nodiscard]] Color value() const noexcept { return {r.value, g.value, b.value, a.value}; }
        [[nodiscard]] bool  isSettled() const noexcept {
            return r.settled && g.settled && b.settled && a.settled;
        }
    };

    struct TweenState {
        float      from{0.0f};
        float      to{0.0f};
        float      current{0.0f};
        float      elapsed{0.0f};
        float      duration{0.2f};
        EasingKind easing{EasingKind::EaseOutCubic};
        bool       active{false};
    };

    bool stepTween(TweenState& state, float dt) noexcept;

    struct SharedElementSnapshot {
        aru::math::Rect rect{};
        float           cornerRadius{0.0f};
        Color           color{};
        bool            valid{false};
    };

    class AnimationStore {
        struct FloatTrack {
            WidgetId    id{};
            SpringState state{};
            uint64_t    last_touched_frame{0u};
        };

        struct Vec2Track {
            WidgetId   id{};
            SpringVec2 state{};
            uint64_t   last_touched_frame{0u};
        };

        struct RectTrack {
            WidgetId   id{};
            SpringRect state{};
            uint64_t   last_touched_frame{0u};
        };

        struct ColorTrack {
            WidgetId    id{};
            SpringColor state{};
            uint64_t    last_touched_frame{0u};
        };

        struct TweenTrack {
            WidgetId   id{};
            TweenState state{};
            uint64_t   last_touched_frame{0u};
        };

        struct SharedElementTrack {
            WidgetId    id{};
            SpringRect  rect{};
            SpringState radius{};
            SpringColor color{};
            uint64_t    last_touched_frame{0u};
        };

        std::vector<FloatTrack>         float_tracks{};
        std::vector<Vec2Track>          vec2_tracks{};
        std::vector<RectTrack>          rect_tracks{};
        std::vector<ColorTrack>         color_tracks{};
        std::vector<TweenTrack>         tween_tracks{};
        std::vector<SharedElementTrack> shared_tracks{};
        uint64_t                current_frame{0u};
        float                   delta_seconds{0.0f};
        uint32_t                active_count{0u};
        bool                    reduced_motion{false};

        public:
        static constexpr uint64_t gc_stale_frames = 120u;

        void beginFrame(uint64_t frameIndex, float deltaSeconds) noexcept;
        void endFrame() noexcept;

        void setReducedMotion(bool enabled) noexcept;
        [[nodiscard]] bool reducedMotion() const noexcept { return reduced_motion; }

        [[nodiscard]] float           animateFloat(WidgetId id, float target, const SpringConfig& config = springSmooth()) noexcept;
        [[nodiscard]] aru::math::Vec2 animateVec2(WidgetId id, aru::math::Vec2 target, const SpringConfig& config = springSmooth()) noexcept;
        [[nodiscard]] aru::math::Rect animateRect(WidgetId id, aru::math::Rect target, const SpringConfig& config = springSmooth()) noexcept;
        [[nodiscard]] Color           animateColor(WidgetId id, Color target, const SpringConfig& config = springSmooth()) noexcept;
        [[nodiscard]] float                 animateTween(WidgetId id, float target, float durationSeconds, EasingKind easing = EasingKind::EaseOutCubic) noexcept;
        [[nodiscard]] float                 animateAppear(WidgetId id, float durationSeconds = 0.16f, EasingKind easing = EasingKind::EaseOutCubic) noexcept;
        void                                seedSharedElement(WidgetId sharedKey, const aru::math::Rect& rect, float radius, Color color) noexcept;
        [[nodiscard]] SharedElementSnapshot animateSharedElement(WidgetId sharedKey, const aru::math::Rect& targetRect, float targetRadius, Color targetColor, const SpringConfig& config = springSmooth()) noexcept;

        [[nodiscard]] float    lastDeltaSeconds() const noexcept { return delta_seconds; }
        [[nodiscard]] uint32_t activeAnimationCount() const noexcept { return active_count; }
        [[nodiscard]] bool     hasActiveAnimations() const noexcept { return active_count > 0u; }
        [[nodiscard]] uint32_t trackCount() const noexcept;
        void                   clear() noexcept;
    };
}
