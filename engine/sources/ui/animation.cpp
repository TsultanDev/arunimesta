module;
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

module aru.ui;

import aru.core;
import :Types;
import :Animation;

namespace aru::ui {
    namespace {
        inline constexpr float kMaxFrameDt     = 0.05f;
        inline constexpr float kMaxSubstepDt   = 0.008f;
        inline constexpr float kTargetEpsilon  = 1e-5f;

        [[nodiscard]] float sanitizeDt(float dt) noexcept {
            if (!std::isfinite(dt) || dt <= 0.0f) {
                return 0.0f;
            }
            return (dt > kMaxFrameDt) ? kMaxFrameDt : dt;
        }

        [[nodiscard]] float clampUnit(float t) noexcept {
            if (!std::isfinite(t)) {
                return 0.0f;
            }
            if (t <= 0.0f) {
                return 0.0f;
            }
            if (t >= 1.0f) {
                return 1.0f;
            }
            return t;
        }

        [[nodiscard]] float sampleBezier1D(float u, float p1, float p2) noexcept {
            const auto inv = 1.0f - u;
            return (3.0f * inv * inv * u * p1) + (3.0f * inv * u * u * p2) + (u * u * u);
        }

        [[nodiscard]] float sampleBezierDerivative1D(float u, float p1, float p2) noexcept {
            const auto inv = 1.0f - u;
            return (3.0f * inv * inv * p1) + (6.0f * inv * u * (p2 - p1)) + (3.0f * u * u * (1.0f - p2));
        }

        template <typename TrackT>
        [[nodiscard]] TrackT* findTrack(std::vector<TrackT>& tracks, WidgetId id) noexcept {
            for (auto& track : tracks) {
                if (track.id == id) {
                    return &track;
                }
            }
            return nullptr;
        }

        template <typename TrackT>
        void sweepStaleTracks(std::vector<TrackT>& tracks, uint64_t currentFrame, uint64_t maxStaleFrames) noexcept {
            std::erase_if(tracks, [currentFrame, maxStaleFrames](const TrackT& track) noexcept {
                return (currentFrame > track.last_touched_frame) &&
                       ((currentFrame - track.last_touched_frame) > maxStaleFrames);
            });
        }

        void snapSpringState(SpringState& state, float value) noexcept {
            state.value    = value;
            state.target   = value;
            state.velocity = 0.0f;
            state.settled  = true;
        }

        void setSpringTarget(SpringState& state, float target) noexcept {
            state.target = target;
            if (std::abs(target - state.value) > kTargetEpsilon || std::abs(state.velocity) > kTargetEpsilon) {
                state.settled = false;
            }
        }
    }

    float evaluateEasing(EasingKind kind, float t) noexcept {
        const auto x = clampUnit(t);
        switch (kind) {
            case EasingKind::Linear:
                return x;
            case EasingKind::EaseOutCubic: {
                const auto inv = 1.0f - x;
                return 1.0f - inv * inv * inv;
            }
            case EasingKind::EaseInOutCubic: {
                if (x < 0.5f) {
                    return 4.0f * x * x * x;
                }
                const auto k = -2.0f * x + 2.0f;
                return 1.0f - (k * k * k) * 0.5f;
            }
            case EasingKind::EaseOutExpo:
                return (x >= 1.0f) ? 1.0f : (1.0f - std::pow(2.0f, -10.0f * x));
            case EasingKind::EaseOutQuint: {
                const auto inv = 1.0f - x;
                return 1.0f - inv * inv * inv * inv * inv;
            }
            case EasingKind::EaseOutBack: {
                constexpr auto c1 = 1.70158f;
                constexpr auto c3 = c1 + 1.0f;
                const auto     k  = x - 1.0f;
                return 1.0f + c3 * k * k * k + c1 * k * k;
            }
            default:
                return x;
        }
    }

    float evaluateCubicBezier(const CubicBezier& curve, float t) noexcept {
        const auto x = clampUnit(t);
        if (x <= 0.0f) {
            return 0.0f;
        }
        if (x >= 1.0f) {
            return 1.0f;
        }

        const auto cx1 = clampUnit(curve.x1);
        const auto cx2 = clampUnit(curve.x2);

        // Newton-Raphson solver for x(u) = t with bisection fallback.
        auto u = x;
        for (uint32_t i = 0u; i < 6u; ++i) {
            const auto err = sampleBezier1D(u, cx1, cx2) - x;
            if (std::abs(err) <= 1e-5f) {
                return sampleBezier1D(u, curve.y1, curve.y2);
            }
            const auto deriv = sampleBezierDerivative1D(u, cx1, cx2);
            if (std::abs(deriv) <= 1e-6f) {
                break;
            }
            const auto next_u = u - err / deriv;
            if (next_u < 0.0f || next_u > 1.0f) {
                break;
            }
            u = next_u;
        }

        auto lo = 0.0f;
        auto hi = 1.0f;
        u       = x;
        for (uint32_t i = 0u; i < 16u; ++i) {
            const auto val = sampleBezier1D(u, cx1, cx2);
            if (std::abs(val - x) <= 1e-5f) {
                break;
            }
            if (val < x) {
                lo = u;
            }
            else {
                hi = u;
            }
            u = 0.5f * (lo + hi);
        }
        return sampleBezier1D(u, curve.y1, curve.y2);
    }

    bool stepSpring(SpringState& state, float dt, const SpringConfig& config) noexcept {
        if (!std::isfinite(state.value) || !std::isfinite(state.velocity) || !std::isfinite(state.target)) {
            snapSpringState(state, std::isfinite(state.target) ? state.target : 0.0f);
            return false;
        }

        const auto eps = (std::isfinite(config.epsilon) && config.epsilon > 0.0f) ? config.epsilon : 0.001f;
        if (std::abs(state.target - state.value) <= eps && std::abs(state.velocity) <= eps) {
            snapSpringState(state, state.target);
            return false;
        }

        auto remaining = sanitizeDt(dt);
        if (remaining <= 0.0f) {
            state.settled = false;
            return true;
        }

        const auto mass      = (std::isfinite(config.mass) && config.mass > 1e-4f) ? config.mass : 1.0f;
        const auto stiffness = (std::isfinite(config.stiffness) && config.stiffness > 0.0f) ? config.stiffness : 280.0f;
        const auto damping   = (std::isfinite(config.damping) && config.damping >= 0.0f) ? config.damping : 28.0f;

        while (remaining > 0.0f) {
            const auto sub_dt = (remaining > kMaxSubstepDt) ? kMaxSubstepDt : remaining;
            const auto disp   = state.target - state.value;
            const auto force  = disp * stiffness - state.velocity * damping;
            const auto accel  = force / mass;
            state.velocity += accel * sub_dt;
            state.value += state.velocity * sub_dt;
            remaining -= sub_dt;
        }

        if (std::abs(state.target - state.value) <= eps && std::abs(state.velocity) <= eps) {
            snapSpringState(state, state.target);
            return false;
        }
        state.settled = false;
        return true;
    }

    void SpringVec2::snap(aru::math::Vec2 v) noexcept {
        snapSpringState(x, v.x);
        snapSpringState(y, v.y);
    }

    void SpringVec2::setTarget(aru::math::Vec2 target) noexcept {
        setSpringTarget(x, target.x);
        setSpringTarget(y, target.y);
    }

    bool SpringVec2::step(float dt, const SpringConfig& config) noexcept {
        const auto ax = stepSpring(x, dt, config);
        const auto ay = stepSpring(y, dt, config);
        return ax || ay;
    }

    void SpringRect::snap(const aru::math::Rect& r) noexcept {
        snapSpringState(x, r.x);
        snapSpringState(y, r.y);
        snapSpringState(width, r.width);
        snapSpringState(height, r.height);
    }

    void SpringRect::setTarget(const aru::math::Rect& target) noexcept {
        setSpringTarget(x, target.x);
        setSpringTarget(y, target.y);
        setSpringTarget(width, target.width);
        setSpringTarget(height, target.height);
    }

    bool SpringRect::step(float dt, const SpringConfig& config) noexcept {
        const auto ax = stepSpring(x, dt, config);
        const auto ay = stepSpring(y, dt, config);
        const auto aw = stepSpring(width, dt, config);
        const auto ah = stepSpring(height, dt, config);
        return ax || ay || aw || ah;
    }

    void SpringColor::snap(const Color& c) noexcept {
        snapSpringState(r, c.r);
        snapSpringState(g, c.g);
        snapSpringState(b, c.b);
        snapSpringState(a, c.a);
    }

    void SpringColor::setTarget(const Color& target) noexcept {
        setSpringTarget(r, target.r);
        setSpringTarget(g, target.g);
        setSpringTarget(b, target.b);
        setSpringTarget(a, target.a);
    }

    bool SpringColor::step(float dt, const SpringConfig& config) noexcept {
        const auto ar = stepSpring(r, dt, config);
        const auto ag = stepSpring(g, dt, config);
        const auto ab = stepSpring(b, dt, config);
        const auto aa = stepSpring(a, dt, config);
        return ar || ag || ab || aa;
    }

    bool stepTween(TweenState& state, float dt) noexcept {
        if (!state.active) {
            return false;
        }
        if (!std::isfinite(state.duration) || state.duration <= 0.0f) {
            state.current = state.to;
            state.elapsed = 0.0f;
            state.active  = false;
            return false;
        }

        const auto safe_dt = sanitizeDt(dt);
        state.elapsed += safe_dt;
        if (state.elapsed >= state.duration) {
            state.elapsed = state.duration;
            state.current = state.to;
            state.active  = false;
            return false;
        }

        const auto raw_t = state.elapsed / state.duration;
        const auto eased = evaluateEasing(state.easing, raw_t);
        state.current    = lerpFloat(state.from, state.to, eased);
        return true;
    }

    void AnimationStore::beginFrame(uint64_t frameIndex, float deltaSeconds) noexcept {
        current_frame = frameIndex;
        delta_seconds = sanitizeDt(deltaSeconds);
        active_count  = 0u;
    }

    void AnimationStore::endFrame() noexcept {
        sweepStaleTracks(float_tracks, current_frame, gc_stale_frames);
        sweepStaleTracks(vec2_tracks, current_frame, gc_stale_frames);
        sweepStaleTracks(rect_tracks, current_frame, gc_stale_frames);
        sweepStaleTracks(color_tracks, current_frame, gc_stale_frames);
        sweepStaleTracks(tween_tracks, current_frame, gc_stale_frames);
        sweepStaleTracks(shared_tracks, current_frame, gc_stale_frames);
    }

    void AnimationStore::setReducedMotion(bool enabled) noexcept {
        reduced_motion = enabled;
        if (!enabled) {
            return;
        }
        for (auto& track : float_tracks) {
            snapSpringState(track.state, track.state.target);
        }
        for (auto& track : vec2_tracks) {
            track.state.snap({track.state.x.target, track.state.y.target});
        }
        for (auto& track : rect_tracks) {
            track.state.snap({
                track.state.x.target,
                track.state.y.target,
                track.state.width.target,
                track.state.height.target
            });
        }
        for (auto& track : color_tracks) {
            track.state.snap({
                track.state.r.target,
                track.state.g.target,
                track.state.b.target,
                track.state.a.target
            });
        }
        for (auto& track : tween_tracks) {
            track.state.current = track.state.to;
            track.state.elapsed = track.state.duration;
            track.state.active  = false;
        }
        for (auto& track : shared_tracks) {
            track.rect.snap({
                track.rect.x.target,
                track.rect.y.target,
                track.rect.width.target,
                track.rect.height.target
            });
            snapSpringState(track.radius, track.radius.target);
            track.color.snap({
                track.color.r.target,
                track.color.g.target,
                track.color.b.target,
                track.color.a.target
            });
        }
        active_count = 0u;
    }

    float AnimationStore::animateFloat(WidgetId id, float target, const SpringConfig& config) noexcept {
        if (!id.isValid() || reduced_motion) {
            if (auto* existing = findTrack(float_tracks, id); existing != nullptr) {
                snapSpringState(existing->state, target);
                existing->last_touched_frame = current_frame;
            }
            return target;
        }

        auto* track = findTrack(float_tracks, id);
        if (track == nullptr) {
            FloatTrack created{};
            created.id                 = id;
            created.last_touched_frame = current_frame;
            snapSpringState(created.state, target);
            float_tracks.push_back(created);
            return target;
        }

        track->last_touched_frame = current_frame;
        setSpringTarget(track->state, target);
        if (stepSpring(track->state, delta_seconds, config)) {
            ++active_count;
        }
        return track->state.value;
    }

    aru::math::Vec2 AnimationStore::animateVec2(WidgetId id, aru::math::Vec2 target, const SpringConfig& config) noexcept {
        if (!id.isValid() || reduced_motion) {
            if (auto* existing = findTrack(vec2_tracks, id); existing != nullptr) {
                existing->state.snap(target);
                existing->last_touched_frame = current_frame;
            }
            return target;
        }

        auto* track = findTrack(vec2_tracks, id);
        if (track == nullptr) {
            Vec2Track created{};
            created.id                 = id;
            created.last_touched_frame = current_frame;
            created.state.snap(target);
            vec2_tracks.push_back(created);
            return target;
        }

        track->last_touched_frame = current_frame;
        track->state.setTarget(target);
        if (track->state.step(delta_seconds, config)) {
            ++active_count;
        }
        return track->state.value();
    }

    aru::math::Rect AnimationStore::animateRect(WidgetId id, aru::math::Rect target, const SpringConfig& config) noexcept {
        if (!id.isValid() || reduced_motion) {
            if (auto* existing = findTrack(rect_tracks, id); existing != nullptr) {
                existing->state.snap(target);
                existing->last_touched_frame = current_frame;
            }
            return target;
        }

        auto* track = findTrack(rect_tracks, id);
        if (track == nullptr) {
            RectTrack created{};
            created.id                 = id;
            created.last_touched_frame = current_frame;
            created.state.snap(target);
            rect_tracks.push_back(created);
            return target;
        }

        track->last_touched_frame = current_frame;
        track->state.setTarget(target);
        if (track->state.step(delta_seconds, config)) {
            ++active_count;
        }
        return track->state.value();
    }

    Color AnimationStore::animateColor(WidgetId id, Color target, const SpringConfig& config) noexcept {
        if (!id.isValid() || reduced_motion) {
            if (auto* existing = findTrack(color_tracks, id); existing != nullptr) {
                existing->state.snap(target);
                existing->last_touched_frame = current_frame;
            }
            return target;
        }

        auto* track = findTrack(color_tracks, id);
        if (track == nullptr) {
            ColorTrack created{};
            created.id                 = id;
            created.last_touched_frame = current_frame;
            created.state.snap(target);
            color_tracks.push_back(created);
            return target;
        }

        track->last_touched_frame = current_frame;
        track->state.setTarget(target);
        if (track->state.step(delta_seconds, config)) {
            ++active_count;
        }
        return track->state.value();
    }

    float AnimationStore::animateTween(WidgetId id, float target, float durationSeconds, EasingKind easing) noexcept {
        if (!id.isValid() || reduced_motion || !std::isfinite(durationSeconds) || durationSeconds <= 0.0f) {
            if (auto* existing = findTrack(tween_tracks, id); existing != nullptr) {
                existing->state.from     = target;
                existing->state.to       = target;
                existing->state.current  = target;
                existing->state.elapsed  = 0.0f;
                existing->state.duration = 0.0f;
                existing->state.active   = false;
                existing->last_touched_frame = current_frame;
            }
            return target;
        }

        auto* track = findTrack(tween_tracks, id);
        if (track == nullptr) {
            TweenTrack created{};
            created.id                 = id;
            created.last_touched_frame = current_frame;
            created.state.from         = target;
            created.state.to           = target;
            created.state.current      = target;
            created.state.elapsed      = 0.0f;
            created.state.duration     = durationSeconds;
            created.state.easing       = easing;
            created.state.active       = false;
            tween_tracks.push_back(created);
            return target;
        }

        track->last_touched_frame = current_frame;
        if (std::abs(target - track->state.to) > kTargetEpsilon) {
            track->state.from     = track->state.current;
            track->state.to       = target;
            track->state.elapsed  = 0.0f;
            track->state.duration = durationSeconds;
            track->state.easing   = easing;
            track->state.active   = (std::abs(track->state.to - track->state.from) > kTargetEpsilon);
        }

        if (stepTween(track->state, delta_seconds)) {
            ++active_count;
        }
        return track->state.current;
    }

    float AnimationStore::animateAppear(WidgetId id, float durationSeconds, EasingKind easing) noexcept {
        if (!id.isValid() || reduced_motion || !std::isfinite(durationSeconds) || durationSeconds <= 0.0f) {
            if (auto* existing = findTrack(tween_tracks, id); existing != nullptr) {
                existing->state.from         = 1.0f;
                existing->state.to           = 1.0f;
                existing->state.current      = 1.0f;
                existing->state.elapsed      = 0.0f;
                existing->state.duration     = 0.0f;
                existing->state.active       = false;
                existing->last_touched_frame = current_frame;
            }
            return 1.0f;
        }

        auto* track = findTrack(tween_tracks, id);
        if (track == nullptr) {
            TweenTrack created{};
            created.id                 = id;
            created.last_touched_frame = current_frame;
            created.state.from         = 0.0f;
            created.state.to           = 1.0f;
            created.state.current      = 0.0f;
            created.state.elapsed      = 0.0f;
            created.state.duration     = durationSeconds;
            created.state.easing       = easing;
            created.state.active       = true;
            tween_tracks.push_back(created);
            track = &tween_tracks.back();
        }
        else if (current_frame > track->last_touched_frame + 1u) {
            track->state.from     = 0.0f;
            track->state.to       = 1.0f;
            track->state.current  = 0.0f;
            track->state.elapsed  = 0.0f;
            track->state.duration = durationSeconds;
            track->state.easing   = easing;
            track->state.active   = true;
        }

        track->last_touched_frame = current_frame;
        if (stepTween(track->state, delta_seconds)) {
            ++active_count;
        }
        return track->state.current;
    }

    void AnimationStore::seedSharedElement(WidgetId sharedKey, const aru::math::Rect& rect, float radius, Color color) noexcept {
        if (!sharedKey.isValid() || rect.empty()) {
            return;
        }

        auto* track = findTrack(shared_tracks, sharedKey);
        if (track == nullptr) {
            SharedElementTrack created{};
            created.id                 = sharedKey;
            created.last_touched_frame = current_frame;
            created.rect.snap(rect);
            snapSpringState(created.radius, radius);
            created.color.snap(color);
            shared_tracks.push_back(created);
            return;
        }

        track->last_touched_frame = current_frame;
        track->rect.snap(rect);
        snapSpringState(track->radius, radius);
        track->color.snap(color);
    }

    SharedElementSnapshot AnimationStore::animateSharedElement(
        WidgetId               sharedKey,
        const aru::math::Rect& targetRect,
        float                  targetRadius,
        Color                  targetColor,
        const SpringConfig&    config
    ) noexcept {
        if (!sharedKey.isValid() || reduced_motion || targetRect.empty()) {
            if (auto* existing = findTrack(shared_tracks, sharedKey); existing != nullptr) {
                if (!targetRect.empty()) {
                    existing->rect.snap(targetRect);
                }
                snapSpringState(existing->radius, targetRadius);
                existing->color.snap(targetColor);
                existing->last_touched_frame = current_frame;
            }
            return {targetRect, targetRadius, targetColor, !targetRect.empty()};
        }

        auto* track = findTrack(shared_tracks, sharedKey);
        if (track == nullptr) {
            SharedElementTrack created{};
            created.id                 = sharedKey;
            created.last_touched_frame = current_frame;
            created.rect.snap(targetRect);
            snapSpringState(created.radius, targetRadius);
            created.color.snap(targetColor);
            shared_tracks.push_back(created);
            return {targetRect, targetRadius, targetColor, true};
        }

        track->last_touched_frame = current_frame;
        track->rect.setTarget(targetRect);
        setSpringTarget(track->radius, targetRadius);
        track->color.setTarget(targetColor);

        const auto activeRect   = track->rect.step(delta_seconds, config);
        const auto activeRadius = stepSpring(track->radius, delta_seconds, config);
        const auto activeColor  = track->color.step(delta_seconds, config);
        if (activeRect || activeRadius || activeColor) {
            ++active_count;
        }
        return {track->rect.value(), track->radius.value, track->color.value(), true};
    }

    uint32_t AnimationStore::trackCount() const noexcept {
        const auto total = float_tracks.size() + vec2_tracks.size() + rect_tracks.size() +
                           color_tracks.size() + tween_tracks.size() + shared_tracks.size();
        return static_cast<uint32_t>(total);
    }

    void AnimationStore::clear() noexcept {
        float_tracks.clear();
        vec2_tracks.clear();
        rect_tracks.clear();
        color_tracks.clear();
        tween_tracks.clear();
        shared_tracks.clear();
        active_count = 0u;
    }
}
