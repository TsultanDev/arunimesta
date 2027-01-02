module;
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

module aru.renderer;

import :render2d.SpriteAnim;

namespace aru::render2d {
    SpriteUvRect SpriteAtlasGrid::frameUv(uint32_t frame_index, bool flip_x, bool flip_y) const noexcept {
        const auto safe_cols  = (columns > 0u) ? columns : 1u;
        const auto safe_rows  = (rows > 0u) ? rows : 1u;
        const auto total      = safe_cols * safe_rows;
        const auto idx        = (frame_index < total) ? frame_index : (total - 1u);
        const auto col        = idx % safe_cols;
        const auto row        = idx / safe_cols;
        const auto inv_cols   = 1.0f / static_cast<float>(safe_cols);
        const auto inv_rows   = 1.0f / static_cast<float>(safe_rows);
        const auto max_inset  = 0.49f * std::min(inv_cols, inv_rows);
        const auto safe_inset = (std::isfinite(inset_uv) && inset_uv > 0.0f) ? std::min(inset_uv, max_inset) : 0.0f;

        auto u0 = static_cast<float>(col) * inv_cols + safe_inset;
        auto u1 = static_cast<float>(col + 1u) * inv_cols - safe_inset;
        auto v0 = static_cast<float>(row) * inv_rows + safe_inset;
        auto v1 = static_cast<float>(row + 1u) * inv_rows - safe_inset;

        if (flip_x) {
            std::swap(u0, u1);
        }
        if (flip_y) {
            std::swap(v0, v1);
        }

        return SpriteUvRect{
            .uv_min = {u0, v0},
            .uv_max = {u1, v1}
        };
    }

    void SpriteAnimator::play(const SpriteAnimClip& next_clip, bool restart) noexcept {
        if (restart || !(next_clip == clip)) {
            clip            = next_clip;
            elapsed_seconds = 0.0f;
            current_frame   = next_clip.start_frame;
            playing         = true;
            finished        = false;
        }
        else {
            playing = true;
        }
    }

    void SpriteAnimator::reset() noexcept {
        elapsed_seconds = 0.0f;
        current_frame   = clip.start_frame;
        finished        = false;
    }

    uint32_t SpriteAnimator::update(float delta_seconds) noexcept {
        const auto count = (clip.frame_count > 0u) ? clip.frame_count : 1u;
        if (count == 1u) {
            current_frame = clip.start_frame;
            if (clip.playback == SpriteAnimPlayback::Once) {
                finished = true;
            }
            return current_frame;
        }

        const auto max_frame = clip.start_frame + (count - 1u);
        if (current_frame < clip.start_frame || current_frame > max_frame) {
            current_frame = clip.start_frame;
        }

        if (!playing || !(delta_seconds > 0.0f) || !std::isfinite(delta_seconds) ||
            !(clip.fps > 0.0f) || !std::isfinite(clip.fps) ||
            !(speed > 0.0f) || !std::isfinite(speed)) {
            return current_frame;
        }

        elapsed_seconds += delta_seconds * speed;
        const auto step_d = std::floor(static_cast<double>(elapsed_seconds) * static_cast<double>(clip.fps));
        const auto step   = (step_d > 0.0) ? static_cast<uint64_t>(step_d) : uint64_t{0u};

        auto offset = uint32_t{0u};
        switch (clip.playback) {
            case SpriteAnimPlayback::Loop: {
                offset                = static_cast<uint32_t>(step % static_cast<uint64_t>(count));
                const auto loop_dur   = static_cast<double>(count) / static_cast<double>(clip.fps);
                elapsed_seconds       = static_cast<float>(std::fmod(static_cast<double>(elapsed_seconds), loop_dur));
                finished              = false;
                break;
            }
            case SpriteAnimPlayback::Once: {
                const auto last_offset = count - 1u;
                if (step >= static_cast<uint64_t>(last_offset)) {
                    offset          = last_offset;
                    finished        = true;
                    playing         = false;
                    elapsed_seconds = static_cast<float>(last_offset) / clip.fps;
                }
                else {
                    offset   = static_cast<uint32_t>(step);
                    finished = false;
                }
                break;
            }
            case SpriteAnimPlayback::PingPong: {
                const auto period     = 2u * (count - 1u);
                const auto phase      = static_cast<uint32_t>(step % static_cast<uint64_t>(period));
                offset                = (phase < count) ? phase : (period - phase);
                const auto cycle_dur  = static_cast<double>(period) / static_cast<double>(clip.fps);
                elapsed_seconds       = static_cast<float>(std::fmod(static_cast<double>(elapsed_seconds), cycle_dur));
                finished              = false;
                break;
            }
        }

        current_frame = clip.start_frame + offset;
        return current_frame;
    }

    SpriteUvRect SpriteAnimator::currentUv(const SpriteAtlasGrid& atlas, bool flip_x, bool flip_y) const noexcept {
        return atlas.frameUv(current_frame, flip_x, flip_y);
    }
}
