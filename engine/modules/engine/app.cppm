module;
#include <cstdint>

export module aru.engine:App;

import aru.core;

export namespace aru::engine {
    enum class StepStatus : uint32_t {
        Continue = 0,
        Exit     = 1
    };

    struct FrameContext {
        float    deltaSeconds{0.0f};
        float    fixedDeltaSeconds{1.0f / 60.0f};
        double   elapsedSeconds{0.0};
        uint64_t frameIndex{0u};
        uint64_t fixedStepCount{0u};
    };

    struct FixedStepClock {
        float    fixedDeltaSeconds{1.0f / 60.0f};
        float    maxFrameDeltaSeconds{0.1f};
        uint32_t maxSubStepsPerFrame{4u};
        float    accumulator{0.0f};
        double   elapsedSeconds{0.0};
        uint64_t frameIndex{0u};
        uint64_t totalFixedSteps{0u};

        [[nodiscard]] uint32_t     beginFrame(float rawDeltaSeconds) noexcept;
        [[nodiscard]] float        alpha() const noexcept;
        [[nodiscard]] FrameContext currentContext(float clampedDeltaSeconds) const noexcept;
        void                       reset() noexcept;
    };

    struct AppCallbacks {
        aru::base::Result<void> (*onInit)(void* userState){};
        StepStatus (*onFixedTick)(void* userState, float fixedDeltaSeconds){};
        StepStatus (*onUpdate)(void* userState, const FrameContext& frame){};
        aru::base::Result<void> (*onRender)(void* userState, const FrameContext& frame){};
        void (*onShutdown)(void* userState) noexcept{};
        void* userState{};
    };

    class StepApp {
        AppCallbacks   callbacks{};
        FixedStepClock stepClock{};
        bool           initialized{false};

        public:
        explicit StepApp(AppCallbacks callbacks, float fixedDeltaSeconds = 1.0f / 60.0f) noexcept;

        [[nodiscard]] aru::base::Result<void>       init();
        [[nodiscard]] aru::base::Result<StepStatus> step(float rawDeltaSeconds);
        void                                        shutdown() noexcept;

        [[nodiscard]] bool                  isInitialized() const noexcept;
        [[nodiscard]] const FixedStepClock& clock() const noexcept;
    };
}