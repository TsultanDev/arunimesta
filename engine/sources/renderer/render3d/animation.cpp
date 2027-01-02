module;
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

module aru.renderer;

import aru.core;
import :render3d.Mesh;
import :render3d.Animation;

namespace {
    [[nodiscard]] aru::math::Vec3 sampleVec3Channel(const aru::render3d::AnimChannel& channel, float time_seconds, const aru::math::Vec3& fallback) noexcept {
        if (channel.times.empty() || channel.values.empty()) {
            return fallback;
        }
        const auto count = std::min(channel.times.size(), channel.values.size());
        if (count == 1u || time_seconds <= channel.times[0]) {
            const auto& v = channel.values[0];
            return {v.x, v.y, v.z};
        }
        if (time_seconds >= channel.times[count - 1u]) {
            const auto& v = channel.values[count - 1u];
            return {v.x, v.y, v.z};
        }
        auto upper = std::upper_bound(channel.times.begin(), channel.times.begin() + static_cast<std::ptrdiff_t>(count), time_seconds);
        const auto i1 = static_cast<size_t>(std::distance(channel.times.begin(), upper));
        const auto i0 = (i1 > 0u) ? (i1 - 1u) : size_t{0u};
        const auto& v0 = channel.values[i0];
        if (channel.interpolation == aru::render3d::AnimInterpolation::Step) {
            return {v0.x, v0.y, v0.z};
        }
        const auto t0    = channel.times[i0];
        const auto t1    = channel.times[i1];
        const auto span  = t1 - t0;
        const auto alpha = (span > 1.0e-6f) ? std::clamp((time_seconds - t0) / span, 0.0f, 1.0f) : 0.0f;
        const auto& v1   = channel.values[i1];
        return {
            aru::math::lerp(v0.x, v1.x, alpha),
            aru::math::lerp(v0.y, v1.y, alpha),
            aru::math::lerp(v0.z, v1.z, alpha)
        };
    }

    [[nodiscard]] aru::math::Quat sampleQuatChannel(const aru::render3d::AnimChannel& channel, float time_seconds, const aru::math::Quat& fallback) noexcept {
        if (channel.times.empty() || channel.values.empty()) {
            return fallback;
        }
        const auto count = std::min(channel.times.size(), channel.values.size());
        if (count == 1u || time_seconds <= channel.times[0]) {
            const auto& v = channel.values[0];
            return aru::math::Quat{v.x, v.y, v.z, v.w}.normalize();
        }
        if (time_seconds >= channel.times[count - 1u]) {
            const auto& v = channel.values[count - 1u];
            return aru::math::Quat{v.x, v.y, v.z, v.w}.normalize();
        }
        auto upper = std::upper_bound(channel.times.begin(), channel.times.begin() + static_cast<std::ptrdiff_t>(count), time_seconds);
        const auto i1 = static_cast<size_t>(std::distance(channel.times.begin(), upper));
        const auto i0 = (i1 > 0u) ? (i1 - 1u) : size_t{0u};
        const auto& v0 = channel.values[i0];
        const auto q0  = aru::math::Quat{v0.x, v0.y, v0.z, v0.w}.normalize();
        if (channel.interpolation == aru::render3d::AnimInterpolation::Step) {
            return q0;
        }
        const auto t0    = channel.times[i0];
        const auto t1    = channel.times[i1];
        const auto span  = t1 - t0;
        const auto alpha = (span > 1.0e-6f) ? std::clamp((time_seconds - t0) / span, 0.0f, 1.0f) : 0.0f;
        const auto& v1   = channel.values[i1];
        const auto q1    = aru::math::Quat{v1.x, v1.y, v1.z, v1.w}.normalize();
        return aru::math::slerp(q0, q1, alpha);
    }
}

namespace aru::render3d {
    void AnimationPlayer::play(uint32_t clip_idx, bool loop_playback, bool restart) noexcept {
        const auto changed = (clip_index != clip_idx) || (loop != loop_playback);
        clip_index         = clip_idx;
        loop               = loop_playback;
        playing            = true;
        if (restart || changed || finished) {
            time_seconds = 0.0f;
            finished     = false;
        }
    }

    void AnimationPlayer::reset() noexcept {
        time_seconds = 0.0f;
        finished     = false;
    }

    float AnimationPlayer::update(float delta_seconds, float clip_duration) noexcept {
        if (!std::isfinite(time_seconds)) {
            time_seconds = 0.0f;
        }
        if (!(clip_duration > 0.0f) || !std::isfinite(clip_duration)) {
            time_seconds = 0.0f;
            finished     = !loop;
            return time_seconds;
        }
        if (!playing || !(delta_seconds > 0.0f) || !std::isfinite(delta_seconds) || !std::isfinite(speed)) {
            time_seconds = std::clamp(time_seconds, 0.0f, clip_duration);
            return time_seconds;
        }

        const auto next_time = time_seconds + delta_seconds * speed;
        if (loop) {
            auto wrapped = std::fmod(next_time, clip_duration);
            if (wrapped < 0.0f) {
                wrapped += clip_duration;
            }
            time_seconds = wrapped;
            finished     = false;
        }
        else {
            if (next_time >= clip_duration) {
                time_seconds = clip_duration;
                finished     = true;
                playing      = false;
            }
            else if (next_time <= 0.0f && speed < 0.0f) {
                time_seconds = 0.0f;
                finished     = true;
                playing      = false;
            }
            else {
                time_seconds = std::clamp(next_time, 0.0f, clip_duration);
                finished     = false;
            }
        }
        return time_seconds;
    }

    void evaluateSkeletonPose(
        const SkeletonData&           skeleton,
        const AnimationClip*          clip,
        float                         time_seconds,
        std::vector<aru::math::Mat4>& out_global_matrices,
        std::vector<aru::math::Mat4>& out_skin_matrices
    ) {
        const auto joint_count = std::min(skeleton.joints.size(), static_cast<size_t>(max_skin_joints));
        out_global_matrices.assign(joint_count, aru::math::Mat4::identity());
        out_skin_matrices.assign(joint_count, aru::math::Mat4::identity());
        if (joint_count == 0u) {
            return;
        }

        const auto sample_time = std::isfinite(time_seconds) ? time_seconds : 0.0f;

        auto translations = std::vector<aru::math::Vec3>(joint_count);
        auto rotations    = std::vector<aru::math::Quat>(joint_count);
        auto scales       = std::vector<aru::math::Vec3>(joint_count);
        for (auto j = size_t{0u}; j < joint_count; ++j) {
            translations[j] = skeleton.joints[j].rest_translation;
            rotations[j]    = skeleton.joints[j].rest_rotation.normalize();
            scales[j]       = skeleton.joints[j].rest_scale;
        }

        if (clip != nullptr) {
            for (const auto& channel : clip->channels) {
                if (channel.target_joint_index >= joint_count) {
                    continue;
                }
                const auto j = static_cast<size_t>(channel.target_joint_index);
                switch (channel.path) {
                    case AnimTargetPath::Translation:
                        translations[j] = sampleVec3Channel(channel, sample_time, translations[j]);
                        break;
                    case AnimTargetPath::Rotation:
                        rotations[j] = sampleQuatChannel(channel, sample_time, rotations[j]);
                        break;
                    case AnimTargetPath::Scale:
                        scales[j] = sampleVec3Channel(channel, sample_time, scales[j]);
                        break;
                }
            }
        }

        auto local_matrices = std::vector<aru::math::Mat4>(joint_count);
        for (auto j = size_t{0u}; j < joint_count; ++j) {
            local_matrices[j] = aru::math::Mat4::translate(translations[j]) *
                                rotations[j].normalize().toMat4() *
                                aru::math::Mat4::scale(scales[j]);
        }

        // Memoized recursion supports arbitrary joint orderings with a cycle guard.
        auto state = std::vector<uint8_t>(joint_count, 0u); // 0=unvisited, 1=visiting, 2=done
        auto resolve_global = [&](auto&& self, size_t j, uint32_t depth) -> aru::math::Mat4 {
            if (j >= joint_count || depth > max_skin_joints) {
                return aru::math::Mat4::identity();
            }
            if (state[j] == 2u) {
                return out_global_matrices[j];
            }
            if (state[j] == 1u) {
                return local_matrices[j];
            }
            state[j] = 1u;
            const auto parent_idx = skeleton.joints[j].parent_index;
            if (parent_idx >= 0 && static_cast<size_t>(parent_idx) < joint_count && static_cast<size_t>(parent_idx) != j) {
                out_global_matrices[j] = self(self, static_cast<size_t>(parent_idx), depth + 1u) * local_matrices[j];
            }
            else {
                out_global_matrices[j] = local_matrices[j];
            }
            state[j] = 2u;
            return out_global_matrices[j];
        };

        for (auto j = size_t{0u}; j < joint_count; ++j) {
            const auto global_mat = resolve_global(resolve_global, j, 0u);
            out_skin_matrices[j]  = global_mat * skeleton.joints[j].inverse_bind_matrix;
        }
    }

    void applySkinningToMesh(
        const MeshData&                    rest_mesh,
        std::span<const SkinVertexWeights> weights,
        std::span<const aru::math::Mat4>   skin_matrices,
        MeshData&                          out_skinned_mesh
    ) {
        out_skinned_mesh.vertices.resize(rest_mesh.vertices.size());
        if (out_skinned_mesh.indices.size() != rest_mesh.indices.size()) {
            out_skinned_mesh.indices = rest_mesh.indices;
        }

        const auto can_skin = (weights.size() == rest_mesh.vertices.size()) && !skin_matrices.empty();
        for (auto vi = size_t{0u}; vi < rest_mesh.vertices.size(); ++vi) {
            const auto& rest_v = rest_mesh.vertices[vi];
            auto&       out_v  = out_skinned_mesh.vertices[vi];

            if (!can_skin) {
                out_v = rest_v;
                continue;
            }

            const auto& sw = weights[vi];
            const auto  p  = aru::math::Vec4{rest_v.pos_u.x, rest_v.pos_u.y, rest_v.pos_u.z, 1.0f};
            const auto  n  = aru::math::Vec4{rest_v.normal_v.x, rest_v.normal_v.y, rest_v.normal_v.z, 0.0f};

            auto skinned_p  = aru::math::Vec3{};
            auto skinned_n  = aru::math::Vec3{};
            auto weight_sum = 0.0f;

            for (auto k = size_t{0u}; k < 4u; ++k) {
                const auto w = sw.weights[k];
                if (!(w > 0.0f) || !std::isfinite(w)) {
                    continue;
                }
                const auto j_idx = static_cast<size_t>(sw.joints[k]);
                if (j_idx >= skin_matrices.size()) {
                    continue;
                }
                const auto& m = skin_matrices[j_idx];
                const auto tp = m * p;
                const auto tn = m * n;
                skinned_p += aru::math::Vec3{tp.x, tp.y, tp.z} * w;
                skinned_n += aru::math::Vec3{tn.x, tn.y, tn.z} * w;
                weight_sum += w;
            }

            if (weight_sum <= 1.0e-5f) {
                out_v = rest_v;
                continue;
            }

            if (std::abs(weight_sum - 1.0f) > 1.0e-4f) {
                const auto inv = 1.0f / weight_sum;
                skinned_p *= inv;
                skinned_n *= inv;
            }

            auto final_n = aru::math::normalize(skinned_n);
            if (aru::math::lengthSquared(final_n) <= aru::math::epsilon) {
                final_n = {0.0f, 1.0f, 0.0f};
            }

            out_v.pos_u    = {skinned_p.x, skinned_p.y, skinned_p.z, rest_v.pos_u.w};
            out_v.normal_v = {final_n.x, final_n.y, final_n.z, rest_v.normal_v.w};
            out_v.color    = rest_v.color;
        }
    }
}
