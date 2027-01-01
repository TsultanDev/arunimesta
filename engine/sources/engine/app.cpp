module;
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <expected>
#include <utility>

module aru.engine;

import aru.core;
import :App;

namespace {
    inline constexpr auto min_fixed_delta_seconds = 1.0e-4f;
    inline constexpr auto default_fixed_delta     = 1.0f / 60.0f;
    inline constexpr auto default_max_frame_delta = 0.1f;

    [[nodiscard]] float sanitizeFixedDelta(float value) noexcept {
        if (!std::isfinite(value)) {
            return default_fixed_delta;
        }
        return std::max(value, min_fixed_delta_seconds);
    }

    [[nodiscard]] float sanitizeMaxFrameDelta(float value) noexcept {
        if (!std::isfinite(value) || value <= 0.0f) {
            return default_max_frame_delta;
        }
        return value;
    }

    [[nodiscard]] float clampRawFrameDelta(float raw_delta_seconds, float max_frame_delta_seconds) noexcept {
        if (!std::isfinite(raw_delta_seconds) || raw_delta_seconds <= 0.0f) {
            return 0.0f;
        }
        return std::min(raw_delta_seconds, sanitizeMaxFrameDelta(max_frame_delta_seconds));
    }
}

namespace aru::engine {
    uint32_t FixedStepClock::beginFrame(float raw_delta_seconds) noexcept {
        const auto safe_fixed = sanitizeFixedDelta(fixed_delta_seconds);
        const auto safe_dt    = clampRawFrameDelta(raw_delta_seconds, max_frame_delta_seconds);

        fixed_delta_seconds = safe_fixed;
        if (!std::isfinite(accumulator) || accumulator < 0.0f) {
            accumulator = 0.0f;
        }

        accumulator += safe_dt;

        auto steps = uint32_t{0u};
        while (steps < max_sub_steps_per_frame && accumulator >= safe_fixed) {
            accumulator -= safe_fixed;
            ++steps;
        }

        if (accumulator >= safe_fixed) {
            accumulator = std::fmod(accumulator, safe_fixed);
        }
        if (!std::isfinite(accumulator) || accumulator < 0.0f) {
            accumulator = 0.0f;
        }

        elapsed_seconds += static_cast<double>(safe_dt);
        fixed_elapsed_seconds += static_cast<double>(steps) * static_cast<double>(safe_fixed);
        total_fixed_steps += static_cast<uint64_t>(steps);
        ++frame_index;
        return steps;
    }

    float FixedStepClock::alpha() const noexcept {
        const auto safe_fixed = sanitizeFixedDelta(fixed_delta_seconds);
        if (!std::isfinite(accumulator) || accumulator <= 0.0f) {
            return 0.0f;
        }
        return std::clamp(accumulator / safe_fixed, 0.0f, 1.0f);
    }

    double FixedStepClock::substepElapsedSeconds(uint32_t substep_index, uint32_t substep_count) const noexcept {
        if (substep_count == 0u) {
            return fixed_elapsed_seconds;
        }
        const auto clamped_idx = std::min(substep_index, substep_count - 1u);
        const auto remaining   = static_cast<double>(substep_count - 1u - clamped_idx);
        const auto safe_fixed  = static_cast<double>(sanitizeFixedDelta(fixed_delta_seconds));
        return std::max(0.0, fixed_elapsed_seconds - remaining * safe_fixed);
    }

    FrameContext FixedStepClock::currentContext(float clamped_delta_seconds) const noexcept {
        const auto safe_dt = clampRawFrameDelta(clamped_delta_seconds, max_frame_delta_seconds);
        return FrameContext{
            .delta_seconds       = safe_dt,
            .fixed_delta_seconds = sanitizeFixedDelta(fixed_delta_seconds),
            .elapsed_seconds     = elapsed_seconds,
            .frame_index         = frame_index,
            .fixed_step_count    = total_fixed_steps
        };
    }

    void FixedStepClock::reset() noexcept {
        accumulator           = 0.0f;
        elapsed_seconds       = 0.0;
        fixed_elapsed_seconds = 0.0;
        frame_index           = 0u;
        total_fixed_steps     = 0u;
    }

    StepApp::StepApp(AppCallbacks app_callbacks, float fixed_delta_seconds) noexcept
        : callbacks{app_callbacks} {
        step_clock.fixed_delta_seconds = sanitizeFixedDelta(fixed_delta_seconds);
    }

    aru::base::Result<void> StepApp::init() {
        if (initialized) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "StepApp is already initialized.");
        }

        step_clock.reset();
        if (callbacks.on_init != nullptr) {
            auto init_result = callbacks.on_init(callbacks.user_state);
            if (!init_result) {
                return std::unexpected(std::move(init_result.error()));
            }
        }

        initialized = true;
        return {};
    }

    aru::base::Result<StepStatus> StepApp::step(float raw_delta_seconds) {
        if (!initialized) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "StepApp must be initialized before step().");
        }

        const auto clamped_dt  = clampRawFrameDelta(raw_delta_seconds, step_clock.max_frame_delta_seconds);
        const auto fixed_steps = step_clock.beginFrame(raw_delta_seconds);

        for (auto i = uint32_t{0u}; i < fixed_steps; ++i) {
            if (callbacks.on_fixed_tick != nullptr) {
                const auto status = callbacks.on_fixed_tick(callbacks.user_state, step_clock.fixed_delta_seconds);
                if (status == StepStatus::Exit) {
                    return StepStatus::Exit;
                }
            }
        }

        const auto frame = step_clock.currentContext(clamped_dt);
        if (callbacks.on_update != nullptr) {
            const auto status = callbacks.on_update(callbacks.user_state, frame);
            if (status == StepStatus::Exit) {
                return StepStatus::Exit;
            }
        }

        if (callbacks.on_render != nullptr) {
            auto render_result = callbacks.on_render(callbacks.user_state, frame);
            if (!render_result) {
                return std::unexpected(std::move(render_result.error()));
            }
        }

        return StepStatus::Continue;
    }

    void StepApp::shutdown() noexcept {
        if (!initialized) {
            return;
        }
        if (callbacks.on_shutdown != nullptr) {
            callbacks.on_shutdown(callbacks.user_state);
        }
        initialized = false;
    }

    bool StepApp::isInitialized() const noexcept {
        return initialized;
    }

    const FixedStepClock& StepApp::clock() const noexcept {
        return step_clock;
    }
}
