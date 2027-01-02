module;
#include <cstdint>
#include <optional>
#include <vector>

export module aru.renderer:render2d.Tilemap;

import aru.core;
import :render2d.Camera2D;
import :render2d.SpriteAnim;
import :render2d.SpriteBatch;

export namespace aru::render2d {
    inline constexpr auto empty_tile_id = uint32_t{0u};

    struct TileCoord {
        int32_t x{0};
        int32_t y{0};

        [[nodiscard]] constexpr bool operator==(const TileCoord&) const noexcept = default;
    };

    struct TilemapVisibleBounds {
        uint32_t min_x{0u};
        uint32_t max_x{0u};
        uint32_t min_y{0u};
        uint32_t max_y{0u};
        bool     empty{true};
    };

    struct TilemapLayer {
        uint32_t              width{0u};
        uint32_t              height{0u};
        aru::math::Vec2       tile_size{32.0f, 32.0f};
        aru::math::Vec2       origin{0.0f, 0.0f};
        SpriteAtlasGrid       atlas{};
        uint32_t              bindless_texture_index{0u};
        float                 sort_layer{0.0f};
        aru::math::Vec4       tint{1.0f, 1.0f, 1.0f, 1.0f};
        bool                  visible{true};
        std::vector<uint32_t> tiles{};

        void                                   resize(uint32_t new_width, uint32_t new_height, uint32_t fill_tile_id = empty_tile_id);
        void                                   fill(uint32_t tile_id) noexcept;
        [[nodiscard]] constexpr bool           inBounds(int32_t x, int32_t y) const noexcept {
            return x >= 0 && y >= 0 &&
                   static_cast<uint32_t>(x) < width &&
                   static_cast<uint32_t>(y) < height;
        }
        bool                                   setTile(uint32_t x, uint32_t y, uint32_t tile_id) noexcept;
        [[nodiscard]] uint32_t                 tileAt(int32_t x, int32_t y) const noexcept;
        [[nodiscard]] std::optional<TileCoord> worldToCell(aru::math::Vec2 world_pos) const noexcept;
        [[nodiscard]] aru::math::Vec2          cellToWorldCenter(uint32_t x, uint32_t y) const noexcept;
    };

    [[nodiscard]] TilemapVisibleBounds computeTilemapVisibleBounds(const TilemapLayer& layer, const Camera2D& camera) noexcept;
    uint32_t                           submitTilemapToBatch(SpriteBatch& batch, const TilemapLayer& layer, const Camera2D& camera, bool frustum_cull = true);
}
