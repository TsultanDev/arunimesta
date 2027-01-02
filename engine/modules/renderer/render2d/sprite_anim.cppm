module;
#include <cstdint>
#include <type_traits>

export module aru.renderer:render2d.SpriteAnim;

import aru.core;

export namespace aru::render2d {
    struct SpriteUvRect {
        aru::math::Vec2 uv_min{0.0f, 0.0f};
        aru::math::Vec2 uv_max{1.0f, 1.0f};
    };

    struct SpriteAtlasGrid {
        uint32_t columns{1u};
        uint32_t rows{1u};
        float    inset_uv{0.0f};

        [[nodiscard]] constexpr uint32_t frameCount() const noexcept {
            const auto safe_cols = (columns > 0u) ? columns : 1u;
            const auto safe_rows = (rows > 0u) ? rows : 1u;
            return safe_cols * safe_rows;
        }

        [[nodiscard]] SpriteUvRect frameUv(uint32_t frame_index, bool flip_x = false, bool flip_y = false) const noexcept;
    };

    enum class SpriteAnimPlayback : uint32_t {
        Loop     = 0,
        Once     = 1,
        PingPong = 2
    };

    struct SpriteAnimClip {
        uint32_t           start_frame{0u};
        uint32_t           frame_count{1u};
        float              fps{12.0f};
        SpriteAnimPlayback playback{SpriteAnimPlayback::Loop};

        [[nodiscard]] constexpr bool operator==(const SpriteAnimClip&) const noexcept = default;
    };

    struct SpriteAnimator {
        SpriteAnimClip clip{};
        float          elapsed_seconds{0.0f};
        float          speed{1.0f};
        uint32_t       current_frame{0u};
        bool           playing{true};
        bool           finished{false};

        void                       play(const SpriteAnimClip& next_clip, bool restart = true) noexcept;
        void                       reset() noexcept;
        uint32_t                   update(float delta_seconds) noexcept;
        [[nodiscard]] SpriteUvRect currentUv(const SpriteAtlasGrid& atlas, bool flip_x = false, bool flip_y = false) const noexcept;
    };

    static_assert(std::is_trivially_copyable_v<SpriteUvRect>);
    static_assert(std::is_trivially_copyable_v<SpriteAtlasGrid>);
    static_assert(std::is_trivially_copyable_v<SpriteAnimClip>);
    static_assert(std::is_trivially_copyable_v<SpriteAnimator>);
}
