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
    inline constexpr float minFixedDeltaSeconds = 1.0e-4f;
    inline constexpr float defaultFixedDelta    = 1.0f / 60.0f;
    inline constexpr float defaultMaxFrameDelta = 0.1f;

    [[nodiscard]] float sanitizeFixedDelta(float value) noexcept {
        if (!std::isfinite(value)) {
            return defaultFixedDelta;
        }
        return std::max(value, minFixedDeltaSeconds);
    }

    [[nodiscard]] float sanitizeMaxFrameDelta(float value) noexcept {
        if (!std::isfinite(value) || value <= 0.0f) {
            return defaultMaxFrameDelta;
        }
        return value;
    }

    [[nodiscard]] float clampRawFrameDelta(float rawDeltaSeconds, float maxFrameDeltaSeconds) noexcept {
        if (!std::isfinite(rawDeltaSeconds) || rawDeltaSeconds <= 0.0f) {
            return 0.0f;
        }
        return std::min(rawDeltaSeconds, sanitizeMaxFrameDelta(maxFrameDeltaSeconds));
    }
}

namespace aru::engine {
    uint32_t FixedStepClock::beginFrame(float rawDeltaSeconds) noexcept {
        const float safeFixed = sanitizeFixedDelta(fixedDeltaSeconds);
        const float safeDt    = clampRawFrameDelta(rawDeltaSeconds, maxFrameDeltaSeconds);

        fixedDeltaSeconds = safeFixed;
        if (!std::isfinite(accumulator) || accumulator < 0.0f) {
            accumulator = 0.0f;
        }

        accumulator += safeDt;

        uint32_t steps = 0u;
        while (steps < maxSubStepsPerFrame && accumulator >= safeFixed) {
            accumulator -= safeFixed;
            ++steps;
        }

        if (accumulator >= safeFixed) {
            accumulator = std::fmod(accumulator, safeFixed);
        }
        if (!std::isfinite(accumulator) || accumulator < 0.0f) {
            accumulator = 0.0f;
        }

        elapsedSeconds += static_cast<double>(safeDt);
        totalFixedSteps += static_cast<uint64_t>(steps);
        ++frameIndex;
        return steps;
    }

    float FixedStepClock::alpha() const noexcept {
        const float safeFixed = sanitizeFixedDelta(fixedDeltaSeconds);
        if (!std::isfinite(accumulator) || accumulator <= 0.0f) {
            return 0.0f;
        }
        return std::clamp(accumulator / safeFixed, 0.0f, 1.0f);
    }

    FrameContext FixedStepClock::currentContext(float clampedDeltaSeconds) const noexcept {
        const float safeDt = clampRawFrameDelta(clampedDeltaSeconds, maxFrameDeltaSeconds);
        return FrameContext{
            .deltaSeconds      = safeDt,
            .fixedDeltaSeconds = sanitizeFixedDelta(fixedDeltaSeconds),
            .elapsedSeconds    = elapsedSeconds,
            .frameIndex        = frameIndex,
            .fixedStepCount    = totalFixedSteps
        };
    }

    void FixedStepClock::reset() noexcept {
        accumulator     = 0.0f;
        elapsedSeconds  = 0.0;
        frameIndex      = 0u;
        totalFixedSteps = 0u;
    }

    StepApp::StepApp(AppCallbacks appCallbacks, float fixedDeltaSeconds) noexcept
        : callbacks{appCallbacks} {
        stepClock.fixedDeltaSeconds = sanitizeFixedDelta(fixedDeltaSeconds);
    }

    aru::base::Result<void> StepApp::init() {
        if (initialized) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "StepApp is already initialized.");
        }

        stepClock.reset();
        if (callbacks.onInit != nullptr) {
            auto initResult = callbacks.onInit(callbacks.userState);
            if (!initResult) {
                return std::unexpected(std::move(initResult.error()));
            }
        }

        initialized = true;
        return {};
    }

    aru::base::Result<StepStatus> StepApp::step(float rawDeltaSeconds) {
        if (!initialized) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "StepApp must be initialized before step().");
        }

        const float    clampedDt  = clampRawFrameDelta(rawDeltaSeconds, stepClock.maxFrameDeltaSeconds);
        const uint32_t fixedSteps = stepClock.beginFrame(rawDeltaSeconds);

        for (uint32_t i = 0u; i < fixedSteps; ++i) {
            if (callbacks.onFixedTick != nullptr) {
                const StepStatus status = callbacks.onFixedTick(callbacks.userState, stepClock.fixedDeltaSeconds);
                if (status == StepStatus::Exit) {
                    return StepStatus::Exit;
                }
            }
        }

        const FrameContext frame = stepClock.currentContext(clampedDt);
        if (callbacks.onUpdate != nullptr) {
            const StepStatus status = callbacks.onUpdate(callbacks.userState, frame);
            if (status == StepStatus::Exit) {
                return StepStatus::Exit;
            }
        }

        if (callbacks.onRender != nullptr) {
            auto renderResult = callbacks.onRender(callbacks.userState, frame);
            if (!renderResult) {
                return std::unexpected(std::move(renderResult.error()));
            }
        }

        return StepStatus::Continue;
    }

    void StepApp::shutdown() noexcept {
        if (!initialized) {
            return;
        }
        if (callbacks.onShutdown != nullptr) {
            callbacks.onShutdown(callbacks.userState);
        }
        initialized = false;
    }

    bool StepApp::isInitialized() const noexcept {
        return initialized;
    }

    const FixedStepClock& StepApp::clock() const noexcept {
        return stepClock;
    }
}