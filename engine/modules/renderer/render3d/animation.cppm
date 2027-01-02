module;
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <type_traits>
#include <vector>

export module aru.renderer:render3d.Animation;

import aru.core;
import :render3d.Mesh;

export namespace aru::render3d {
    inline constexpr auto max_skin_joints = uint32_t{64u};

    enum class AnimInterpolation : uint32_t {
        Step   = 0,
        Linear = 1
    };

    enum class AnimTargetPath : uint32_t {
        Translation = 0,
        Rotation    = 1,
        Scale       = 2
    };

    struct JointInfo {
        std::string     name{};
        int32_t         parent_index{-1};
        aru::math::Vec3 rest_translation{0.0f, 0.0f, 0.0f};
        aru::math::Quat rest_rotation{aru::math::Quat::identity()};
        aru::math::Vec3 rest_scale{1.0f, 1.0f, 1.0f};
        aru::math::Mat4 inverse_bind_matrix{aru::math::Mat4::identity()};
    };

    struct SkeletonData {
        std::string            name{};
        std::vector<JointInfo> joints{};

        [[nodiscard]] bool empty() const noexcept {
            return joints.empty();
        }

        [[nodiscard]] uint32_t jointCount() const noexcept {
            return static_cast<uint32_t>(joints.size());
        }
    };

    struct SkinVertexWeights {
        std::array<uint16_t, 4> joints{0u, 0u, 0u, 0u};
        std::array<float, 4>    weights{1.0f, 0.0f, 0.0f, 0.0f};
    };

    struct AnimChannel {
        uint32_t                     target_joint_index{0u};
        AnimTargetPath               path{AnimTargetPath::Translation};
        AnimInterpolation            interpolation{AnimInterpolation::Linear};
        std::vector<float>           times{};
        std::vector<aru::math::Vec4> values{};
    };

    struct AnimationClip {
        std::string              name{};
        uint32_t                 skeleton_index{0u};
        float                    duration{0.0f};
        std::vector<AnimChannel> channels{};
    };

    struct AnimationPlayer {
        uint32_t clip_index{0u};
        float    time_seconds{0.0f};
        float    speed{1.0f};
        bool     loop{true};
        bool     playing{true};
        bool     finished{false};

        void  play(uint32_t clip_idx, bool loop_playback = true, bool restart = false) noexcept;
        void  reset() noexcept;
        float update(float delta_seconds, float clip_duration) noexcept;
    };

    static_assert(std::is_trivially_copyable_v<AnimationPlayer>);

    void evaluateSkeletonPose(
        const SkeletonData&           skeleton,
        const AnimationClip*          clip,
        float                         time_seconds,
        std::vector<aru::math::Mat4>& out_global_matrices,
        std::vector<aru::math::Mat4>& out_skin_matrices
    );

    void applySkinningToMesh(
        const MeshData&                    rest_mesh,
        std::span<const SkinVertexWeights> weights,
        std::span<const aru::math::Mat4>   skin_matrices,
        MeshData&                          out_skinned_mesh
    );
}
