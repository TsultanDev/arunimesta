module;
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

module aru.renderer;

import aru.core;
import :render2d.Camera2D;
import :render2d.SpriteAnim;
import :render2d.SpriteBatch;
import :render2d.Tilemap;

namespace aru::render2d {
    void TilemapLayer::resize(uint32_t new_width, uint32_t new_height, uint32_t fill_tile_id) {
        width  = new_width;
        height = new_height;
        const auto total = static_cast<size_t>(width) * static_cast<size_t>(height);
        tiles.assign(total, fill_tile_id);
    }

    void TilemapLayer::fill(uint32_t tile_id) noexcept {
        std::fill(tiles.begin(), tiles.end(), tile_id);
    }

    bool TilemapLayer::setTile(uint32_t x, uint32_t y, uint32_t tile_id) noexcept {
        if (x >= width || y >= height) {
            return false;
        }
        const auto idx = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
        if (idx >= tiles.size()) {
            return false;
        }
        tiles[idx] = tile_id;
        return true;
    }

    uint32_t TilemapLayer::tileAt(int32_t x, int32_t y) const noexcept {
        if (!inBounds(x, y)) {
            return empty_tile_id;
        }
        const auto idx = static_cast<size_t>(static_cast<uint32_t>(y)) * static_cast<size_t>(width) + static_cast<size_t>(static_cast<uint32_t>(x));
        if (idx >= tiles.size()) {
            return empty_tile_id;
        }
        return tiles[idx];
    }

    std::optional<TileCoord> TilemapLayer::worldToCell(aru::math::Vec2 world_pos) const noexcept {
        if (width == 0u || height == 0u ||
            !(tile_size.x > 0.0f) || !(tile_size.y > 0.0f) ||
            !std::isfinite(tile_size.x) || !std::isfinite(tile_size.y) ||
            !std::isfinite(origin.x) || !std::isfinite(origin.y) ||
            !std::isfinite(world_pos.x) || !std::isfinite(world_pos.y)) {
            return std::nullopt;
        }

        const auto cx_f = std::floor((world_pos.x - origin.x) / tile_size.x);
        const auto cy_f = std::floor((world_pos.y - origin.y) / tile_size.y);
        if (!std::isfinite(cx_f) || !std::isfinite(cy_f)) {
            return std::nullopt;
        }
        if (cx_f < 0.0f || cy_f < 0.0f ||
            cx_f >= static_cast<float>(width) || cy_f >= static_cast<float>(height)) {
            return std::nullopt;
        }

        return TileCoord{
            .x = static_cast<int32_t>(cx_f),
            .y = static_cast<int32_t>(cy_f)
        };
    }

    aru::math::Vec2 TilemapLayer::cellToWorldCenter(uint32_t x, uint32_t y) const noexcept {
        return aru::math::Vec2{
            origin.x + (static_cast<float>(x) + 0.5f) * tile_size.x,
            origin.y + (static_cast<float>(y) + 0.5f) * tile_size.y
        };
    }

    TilemapVisibleBounds computeTilemapVisibleBounds(const TilemapLayer& layer, const Camera2D& camera) noexcept {
        if (!layer.visible || layer.width == 0u || layer.height == 0u || layer.tiles.empty() ||
            !(layer.tile_size.x > 0.0f) || !(layer.tile_size.y > 0.0f) ||
            !std::isfinite(layer.tile_size.x) || !std::isfinite(layer.tile_size.y) ||
            !std::isfinite(layer.origin.x) || !std::isfinite(layer.origin.y)) {
            return TilemapVisibleBounds{};
        }

        const auto vw      = std::max(camera.viewport_size.x, 1.0f);
        const auto vh      = std::max(camera.viewport_size.y, 1.0f);
        const auto corners = std::array<aru::math::Vec2, 4>{{
            camera.screenToWorld({0.0f, 0.0f}),
            camera.screenToWorld({vw, 0.0f}),
            camera.screenToWorld({vw, vh}),
            camera.screenToWorld({0.0f, vh})
        }};

        auto world_min_x = corners[0].x;
        auto world_max_x = corners[0].x;
        auto world_min_y = corners[0].y;
        auto world_max_y = corners[0].y;
        for (auto i = size_t{1u}; i < corners.size(); ++i) {
            world_min_x = std::min(world_min_x, corners[i].x);
            world_max_x = std::max(world_max_x, corners[i].x);
            world_min_y = std::min(world_min_y, corners[i].y);
            world_max_y = std::max(world_max_y, corners[i].y);
        }

        const auto raw_min_x = std::floor((world_min_x - layer.origin.x) / layer.tile_size.x);
        const auto raw_max_x = std::floor((world_max_x - layer.origin.x) / layer.tile_size.x);
        const auto raw_min_y = std::floor((world_min_y - layer.origin.y) / layer.tile_size.y);
        const auto raw_max_y = std::floor((world_max_y - layer.origin.y) / layer.tile_size.y);

        if (!std::isfinite(raw_min_x) || !std::isfinite(raw_max_x) ||
            !std::isfinite(raw_min_y) || !std::isfinite(raw_max_y)) {
            return TilemapVisibleBounds{};
        }

        const auto max_w_f = static_cast<float>(layer.width);
        const auto max_h_f = static_cast<float>(layer.height);
        if (raw_max_x < 0.0f || raw_max_y < 0.0f || raw_min_x >= max_w_f || raw_min_y >= max_h_f) {
            return TilemapVisibleBounds{};
        }

        const auto clamped_min_x = static_cast<uint32_t>(std::max(0.0f, raw_min_x));
        const auto clamped_max_x = static_cast<uint32_t>(std::min(max_w_f - 1.0f, raw_max_x));
        const auto clamped_min_y = static_cast<uint32_t>(std::max(0.0f, raw_min_y));
        const auto clamped_max_y = static_cast<uint32_t>(std::min(max_h_f - 1.0f, raw_max_y));

        return TilemapVisibleBounds{
            .min_x = clamped_min_x,
            .max_x = clamped_max_x,
            .min_y = clamped_min_y,
            .max_y = clamped_max_y,
            .empty = false
        };
    }

    uint32_t submitTilemapToBatch(SpriteBatch& batch, const TilemapLayer& layer, const Camera2D& camera, bool frustum_cull) {
        if (!layer.visible || layer.width == 0u || layer.height == 0u || layer.tiles.empty() ||
            !(layer.tile_size.x > 0.0f) || !(layer.tile_size.y > 0.0f) ||
            !std::isfinite(layer.tile_size.x) || !std::isfinite(layer.tile_size.y)) {
            return 0u;
        }

        auto bounds = TilemapVisibleBounds{
            .min_x = 0u,
            .max_x = layer.width - 1u,
            .min_y = 0u,
            .max_y = layer.height - 1u,
            .empty = false
        };
        if (frustum_cull) {
            bounds = computeTilemapVisibleBounds(layer, camera);
            if (bounds.empty) {
                return 0u;
            }
        }

        auto submitted = uint32_t{0u};
        for (auto y = bounds.min_y; y <= bounds.max_y; ++y) {
            const auto row_base = static_cast<size_t>(y) * static_cast<size_t>(layer.width);
            for (auto x = bounds.min_x; x <= bounds.max_x; ++x) {
                const auto idx = row_base + static_cast<size_t>(x);
                if (idx >= layer.tiles.size()) {
                    continue;
                }
                const auto tile_id = layer.tiles[idx];
                if (tile_id == empty_tile_id) {
                    continue;
                }
                const auto uv = layer.atlas.frameUv(tile_id - 1u, false, false);
                batch.drawSprite(SpriteDesc{
                    .position               = layer.cellToWorldCenter(x, y),
                    .size                   = layer.tile_size,
                    .origin                 = {0.5f, 0.5f},
                    .rotation_radians       = 0.0f,
                    .uv_min                 = uv.uv_min,
                    .uv_max                 = uv.uv_max,
                    .color                  = layer.tint,
                    .bindless_texture_index = layer.bindless_texture_index,
                    .sort_layer             = layer.sort_layer
                });
                ++submitted;
            }
        }
        return submitted;
    }
}
