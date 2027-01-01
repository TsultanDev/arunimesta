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
        float    delta_seconds{0.0f};
        float    fixed_delta_seconds{1.0f / 60.0f};
        double   elapsed_seconds{0.0};
        uint64_t frame_index{0u};
        uint64_t fixed_step_count{0u};
    };

    struct FixedStepClock {
        float    fixed_delta_seconds{1.0f / 60.0f};
        float    max_frame_delta_seconds{0.1f};
        uint32_t max_sub_steps_per_frame{4u};
        float    accumulator{0.0f};
        double   elapsed_seconds{0.0};
        double   fixed_elapsed_seconds{0.0};
        uint64_t frame_index{0u};
        uint64_t total_fixed_steps{0u};

        [[nodiscard]] uint32_t     beginFrame(float raw_delta_seconds) noexcept;
        [[nodiscard]] float        alpha() const noexcept;
        [[nodiscard]] double       substepElapsedSeconds(uint32_t substep_index, uint32_t substep_count) const noexcept;
        [[nodiscard]] FrameContext currentContext(float clamped_delta_seconds) const noexcept;
        void                       reset() noexcept;
    };

    struct AppCallbacks {
        aru::base::Result<void> (*on_init)(void* user_state){};
        StepStatus (*on_fixed_tick)(void* user_state, float fixed_delta_seconds){};
        StepStatus (*on_update)(void* user_state, const FrameContext& frame){};
        aru::base::Result<void> (*on_render)(void* user_state, const FrameContext& frame){};
        void (*on_shutdown)(void* user_state) noexcept{};
        void* user_state{};
    };

    class StepApp {
        AppCallbacks   callbacks{};
        FixedStepClock step_clock{};
        bool           initialized{false};

        public:
        explicit StepApp(AppCallbacks app_callbacks, float fixed_delta_seconds = 1.0f / 60.0f) noexcept;

        [[nodiscard]] aru::base::Result<void>       init();
        [[nodiscard]] aru::base::Result<StepStatus> step(float raw_delta_seconds);
        void                                        shutdown() noexcept;

        [[nodiscard]] bool                  isInitialized() const noexcept;
        [[nodiscard]] const FixedStepClock& clock() const noexcept;
    };
}
