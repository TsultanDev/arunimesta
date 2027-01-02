module;
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

export module aru.engine:Runtime;

import aru.core;
import aru.renderer;
import :Asset;
import :Behavior;
import :Scene;

export namespace aru::engine {
    enum class RuntimeRenderMode : uint32_t {
        Auto   = 0,
        Only3D = 1,
        Only2D = 2
    };

    struct SceneRuntimeDesc {
        aru::graphics::Format   swapchain_format{aru::graphics::Format::B8G8R8A8Srgb};
        aru::graphics::Extent2D extent{1280u, 720u};
        uint32_t                max_frames_in_flight{2u};
        RuntimeRenderMode       render_mode{RuntimeRenderMode::Auto};
        std::string             shader_dir{};
        std::string             asset_base_dir{};
        bool                    enable_audio{true};
        bool                    audio_null_backend{false};
        bool                    enable_postfx{true};
        bool                    enable_particles{true};
        bool                    enable_shadows{true};
        bool                    enable_profiler{false};
    };

    struct SceneRuntimeStats {
        uint32_t meshes_rendered{0u};
        uint32_t shadow_draws{0u};
        uint32_t models_rendered{0u};
        uint32_t sprites_rendered{0u};
        uint32_t tilemap_tiles_rendered{0u};
        uint32_t particles_3d_rendered{0u};
        uint32_t particles_2d_rendered{0u};
        uint32_t point_lights_active{0u};
        uint32_t postfx_draws{0u};
        uint32_t loaded_textures{0u};
        uint32_t loaded_models{0u};
        uint32_t loaded_audio_clips{0u};
        uint32_t active_audio_voices{0u};
        uint64_t behavior_actions_executed{0u};
        bool     postfx_active{false};
        bool     camera_rig_active{false};
    };

    class SceneRuntime;
    using SceneRuntimeHandle = aru::base::Handle<SceneRuntime>;

    [[nodiscard]] aru::base::Result<SceneRuntimeHandle> createSceneRuntime(
        aru::graphics::Device&  device,
        const SceneRuntimeDesc& desc,
        AssetRegistry*          assets = nullptr
    );

    class SceneRuntime {
        void* native_state{nullptr};

        SceneRuntime() noexcept = default;

        friend aru::base::Result<SceneRuntimeHandle> createSceneRuntime(
            aru::graphics::Device&  device,
            const SceneRuntimeDesc& desc,
            AssetRegistry*          assets
        );

        public:
        ~SceneRuntime() noexcept;

        SceneRuntime(const SceneRuntime&)            = delete("Pinned engine object; manage via Handle<T>");
        SceneRuntime& operator=(const SceneRuntime&) = delete("Pinned engine object; manage via Handle<T>");

        SceneRuntime(SceneRuntime&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        SceneRuntime& operator=(SceneRuntime&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] aru::base::Result<void> bindScene(aru::graphics::Device& device, Scene& scene);
        void                                  unbindScene(aru::graphics::Device& device) noexcept;
        [[nodiscard]] aru::base::Result<void> onSwapchainChanged(
            aru::graphics::Device&  device,
            aru::graphics::Format   new_format,
            aru::graphics::Extent2D new_extent
        );

        uint32_t fixedStep(Scene& scene, const BehaviorInputState& input, float fixed_dt);

        [[nodiscard]] aru::base::Result<void> recordFrame(
            aru::graphics::Device&              device,
            const aru::graphics::CommandBuffer& cmd,
            const aru::graphics::Swapchain&     swapchain,
            uint32_t                            image_index,
            uint32_t                            frame_slot,
            const Scene&                        scene
        );

        [[nodiscard]] aru::render3d::Camera3D&       camera3D() noexcept;
        [[nodiscard]] const aru::render3d::Camera3D& camera3D() const noexcept;
        [[nodiscard]] aru::render2d::Camera2D&       camera2D() noexcept;
        [[nodiscard]] const aru::render2d::Camera2D& camera2D() const noexcept;

        void                                  addCameraShake(float trauma) noexcept;
        void                                  setAudioMuted(bool muted) noexcept;
        [[nodiscard]] bool                    isAudioMuted() const noexcept;
        [[nodiscard]] SceneRuntimeStats       stats() const noexcept;
        void                                  destroy(aru::graphics::Device& device) noexcept;
    };

    static_assert(aru::base::PinnedObject<SceneRuntime>);
}
