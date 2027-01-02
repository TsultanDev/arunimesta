module;
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

module aru.engine;

import aru.core;
import :Scene;
import :Collision;

namespace {
    inline constexpr auto collision_epsilon = 1.0e-6f;

    [[nodiscard]] constexpr float sanitizeFinite(float value) noexcept {
        return std::isfinite(value) ? value : 0.0f;
    }

    [[nodiscard]] constexpr float sanitizeNonNegative(float value) noexcept {
        return (std::isfinite(value) && value > 0.0f) ? value : 0.0f;
    }

    [[nodiscard]] constexpr bool isFiniteVec2(const aru::math::Vec2& v) noexcept {
        return std::isfinite(v.x) && std::isfinite(v.y);
    }

    [[nodiscard]] constexpr bool isFiniteVec3(const aru::math::Vec3& v) noexcept {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    }

    void writeMtv(
        aru::math::Vec3*       out_normal,
        float*                 out_penetration,
        const aru::math::Vec3& normal,
        float                  penetration
    ) noexcept {
        if (out_normal != nullptr) {
            *out_normal = normal;
        }
        if (out_penetration != nullptr) {
            *out_penetration = penetration;
        }
    }

    [[nodiscard]] bool testAabb3DOverlap(
        const aru::engine::WorldBounds& a,
        const aru::engine::WorldBounds& b,
        aru::math::Vec3*                out_normal,
        float*                          out_penetration
    ) noexcept {
        const auto dx = b.center.x - a.center.x;
        const auto dy = b.center.y - a.center.y;
        const auto dz = b.center.z - a.center.z;

        const auto px = (a.half_extents.x + b.half_extents.x) - std::abs(dx);
        if (px <= 0.0f) {
            return false;
        }
        const auto py = (a.half_extents.y + b.half_extents.y) - std::abs(dy);
        if (py <= 0.0f) {
            return false;
        }
        const auto pz = (a.half_extents.z + b.half_extents.z) - std::abs(dz);
        if (pz <= 0.0f) {
            return false;
        }

        if (px <= py && px <= pz) {
            const auto sign = (dx >= 0.0f) ? 1.0f : -1.0f;
            writeMtv(out_normal, out_penetration, {sign, 0.0f, 0.0f}, px);
        }
        else if (py <= pz) {
            const auto sign = (dy >= 0.0f) ? 1.0f : -1.0f;
            writeMtv(out_normal, out_penetration, {0.0f, sign, 0.0f}, py);
        }
        else {
            const auto sign = (dz >= 0.0f) ? 1.0f : -1.0f;
            writeMtv(out_normal, out_penetration, {0.0f, 0.0f, sign}, pz);
        }
        return true;
    }

    [[nodiscard]] bool testAabb2DOverlap(
        const aru::engine::WorldBounds& a,
        const aru::engine::WorldBounds& b,
        aru::math::Vec3*                out_normal,
        float*                          out_penetration
    ) noexcept {
        const auto dx = b.center.x - a.center.x;
        const auto dy = b.center.y - a.center.y;

        const auto px = (a.half_extents.x + b.half_extents.x) - std::abs(dx);
        if (px <= 0.0f) {
            return false;
        }
        const auto py = (a.half_extents.y + b.half_extents.y) - std::abs(dy);
        if (py <= 0.0f) {
            return false;
        }

        if (px <= py) {
            const auto sign = (dx >= 0.0f) ? 1.0f : -1.0f;
            writeMtv(out_normal, out_penetration, {sign, 0.0f, 0.0f}, px);
        }
        else {
            const auto sign = (dy >= 0.0f) ? 1.0f : -1.0f;
            writeMtv(out_normal, out_penetration, {0.0f, sign, 0.0f}, py);
        }
        return true;
    }

    [[nodiscard]] bool testSphere3DOverlap(
        const aru::engine::WorldBounds& a,
        const aru::engine::WorldBounds& b,
        aru::math::Vec3*                out_normal,
        float*                          out_penetration
    ) noexcept {
        const auto delta   = b.center - a.center;
        const auto dist_sq = aru::math::lengthSquared(delta);
        const auto r_sum   = a.radius + b.radius;
        if (dist_sq >= r_sum * r_sum) {
            return false;
        }

        if (dist_sq > collision_epsilon * collision_epsilon) {
            const auto dist = std::sqrt(dist_sq);
            writeMtv(out_normal, out_penetration, delta / dist, r_sum - dist);
        }
        else {
            writeMtv(out_normal, out_penetration, {1.0f, 0.0f, 0.0f}, r_sum);
        }
        return true;
    }

    [[nodiscard]] bool testCircle2DOverlap(
        const aru::engine::WorldBounds& a,
        const aru::engine::WorldBounds& b,
        aru::math::Vec3*                out_normal,
        float*                          out_penetration
    ) noexcept {
        const auto dx      = b.center.x - a.center.x;
        const auto dy      = b.center.y - a.center.y;
        const auto dist_sq = dx * dx + dy * dy;
        const auto r_sum   = a.radius + b.radius;
        if (dist_sq >= r_sum * r_sum) {
            return false;
        }

        if (dist_sq > collision_epsilon * collision_epsilon) {
            const auto dist = std::sqrt(dist_sq);
            writeMtv(out_normal, out_penetration, {dx / dist, dy / dist, 0.0f}, r_sum - dist);
        }
        else {
            writeMtv(out_normal, out_penetration, {1.0f, 0.0f, 0.0f}, r_sum);
        }
        return true;
    }

    [[nodiscard]] bool testAabb3DSphere3DOverlap(
        const aru::engine::WorldBounds& box,
        const aru::engine::WorldBounds& sphere,
        aru::math::Vec3*                out_normal,
        float*                          out_penetration
    ) noexcept {
        const auto min_p = box.center - box.half_extents;
        const auto max_p = box.center + box.half_extents;

        const auto closest = aru::math::Vec3{
            std::clamp(sphere.center.x, min_p.x, max_p.x),
            std::clamp(sphere.center.y, min_p.y, max_p.y),
            std::clamp(sphere.center.z, min_p.z, max_p.z)
        };
        const auto delta   = sphere.center - closest;
        const auto dist_sq = aru::math::lengthSquared(delta);
        const auto r       = sphere.radius;

        if (dist_sq > collision_epsilon * collision_epsilon) {
            if (dist_sq >= r * r) {
                return false;
            }
            const auto dist = std::sqrt(dist_sq);
            writeMtv(out_normal, out_penetration, delta / dist, r - dist);
            return true;
        }

        // Sphere center is inside (or on) the AABB: pick nearest face.
        const auto dx_min = sphere.center.x - min_p.x;
        const auto dx_max = max_p.x - sphere.center.x;
        const auto dy_min = sphere.center.y - min_p.y;
        const auto dy_max = max_p.y - sphere.center.y;
        const auto dz_min = sphere.center.z - min_p.z;
        const auto dz_max = max_p.z - sphere.center.z;

        auto best_dist = dx_min;
        auto normal    = aru::math::Vec3{-1.0f, 0.0f, 0.0f};
        if (dx_max < best_dist) {
            best_dist = dx_max;
            normal    = {1.0f, 0.0f, 0.0f};
        }
        if (dy_min < best_dist) {
            best_dist = dy_min;
            normal    = {0.0f, -1.0f, 0.0f};
        }
        if (dy_max < best_dist) {
            best_dist = dy_max;
            normal    = {0.0f, 1.0f, 0.0f};
        }
        if (dz_min < best_dist) {
            best_dist = dz_min;
            normal    = {0.0f, 0.0f, -1.0f};
        }
        if (dz_max < best_dist) {
            best_dist = dz_max;
            normal    = {0.0f, 0.0f, 1.0f};
        }

        writeMtv(out_normal, out_penetration, normal, r + best_dist);
        return true;
    }

    [[nodiscard]] bool testAabb2DCircle2DOverlap(
        const aru::engine::WorldBounds& box,
        const aru::engine::WorldBounds& circle,
        aru::math::Vec3*                out_normal,
        float*                          out_penetration
    ) noexcept {
        const auto min_x = box.center.x - box.half_extents.x;
        const auto max_x = box.center.x + box.half_extents.x;
        const auto min_y = box.center.y - box.half_extents.y;
        const auto max_y = box.center.y + box.half_extents.y;

        const auto closest_x = std::clamp(circle.center.x, min_x, max_x);
        const auto closest_y = std::clamp(circle.center.y, min_y, max_y);
        const auto dx        = circle.center.x - closest_x;
        const auto dy        = circle.center.y - closest_y;
        const auto dist_sq   = dx * dx + dy * dy;
        const auto r         = circle.radius;

        if (dist_sq > collision_epsilon * collision_epsilon) {
            if (dist_sq >= r * r) {
                return false;
            }
            const auto dist = std::sqrt(dist_sq);
            writeMtv(out_normal, out_penetration, {dx / dist, dy / dist, 0.0f}, r - dist);
            return true;
        }

        // Circle center is inside (or on) the AABB: pick nearest edge.
        const auto dx_min = circle.center.x - min_x;
        const auto dx_max = max_x - circle.center.x;
        const auto dy_min = circle.center.y - min_y;
        const auto dy_max = max_y - circle.center.y;

        auto best_dist = dx_min;
        auto normal    = aru::math::Vec3{-1.0f, 0.0f, 0.0f};
        if (dx_max < best_dist) {
            best_dist = dx_max;
            normal    = {1.0f, 0.0f, 0.0f};
        }
        if (dy_min < best_dist) {
            best_dist = dy_min;
            normal    = {0.0f, -1.0f, 0.0f};
        }
        if (dy_max < best_dist) {
            best_dist = dy_max;
            normal    = {0.0f, 1.0f, 0.0f};
        }

        writeMtv(out_normal, out_penetration, normal, r + best_dist);
        return true;
    }

    [[nodiscard]] bool intersectRayAabb3D(
        const aru::math::Vec3&          origin,
        const aru::math::Vec3&          dir,
        float                           max_distance,
        const aru::engine::WorldBounds& box,
        float&                          out_distance,
        aru::math::Vec3&                out_normal
    ) noexcept {
        const auto min_p = box.center - box.half_extents;
        const auto max_p = box.center + box.half_extents;

        const auto o_arr   = std::array<float, 3>{origin.x, origin.y, origin.z};
        const auto d_arr   = std::array<float, 3>{dir.x, dir.y, dir.z};
        const auto min_arr = std::array<float, 3>{min_p.x, min_p.y, min_p.z};
        const auto max_arr = std::array<float, 3>{max_p.x, max_p.y, max_p.z};

        auto t_min      = 0.0f;
        auto t_max      = max_distance;
        auto hit_axis   = -1;
        auto hit_normal = 0.0f;

        for (auto axis = 0; axis < 3; ++axis) {
            if (std::abs(d_arr[axis]) <= 1.0e-8f) {
                if (o_arr[axis] < min_arr[axis] || o_arr[axis] > max_arr[axis]) {
                    return false;
                }
                continue;
            }
            const auto inv_d = 1.0f / d_arr[axis];
            auto       t1    = (min_arr[axis] - o_arr[axis]) * inv_d;
            auto       t2    = (max_arr[axis] - o_arr[axis]) * inv_d;
            auto       n_dir = -1.0f;
            if (t1 > t2) {
                std::swap(t1, t2);
                n_dir = 1.0f;
            }
            if (t1 > t_min) {
                t_min      = t1;
                hit_axis   = axis;
                hit_normal = n_dir;
            }
            t_max = std::min(t_max, t2);
            if (t_min > t_max) {
                return false;
            }
        }

        if (t_min < 0.0f || t_min > max_distance) {
            return false;
        }
        out_distance = t_min;
        if (hit_axis == 0) {
            out_normal = {hit_normal, 0.0f, 0.0f};
        }
        else if (hit_axis == 1) {
            out_normal = {0.0f, hit_normal, 0.0f};
        }
        else if (hit_axis == 2) {
            out_normal = {0.0f, 0.0f, hit_normal};
        }
        else {
            // Origin started inside the box.
            out_normal = -dir;
        }
        return true;
    }

    [[nodiscard]] bool intersectRaySphere3D(
        const aru::math::Vec3&          origin,
        const aru::math::Vec3&          dir,
        float                           max_distance,
        const aru::engine::WorldBounds& sphere,
        float&                          out_distance,
        aru::math::Vec3&                out_normal
    ) noexcept {
        const auto m    = origin - sphere.center;
        const auto r    = sphere.radius;
        const auto c    = aru::math::dot(m, m) - r * r;
        const auto b    = aru::math::dot(m, dir);
        const auto disc = b * b - c;

        if (c <= 0.0f) {
            // Origin is inside or on the sphere surface.
            out_distance = 0.0f;
            out_normal   = -dir;
            return true;
        }
        if (b > 0.0f || disc < 0.0f) {
            return false;
        }

        const auto t = -b - std::sqrt(disc);
        if (t < 0.0f || t > max_distance) {
            return false;
        }
        out_distance = t;
        if (r > collision_epsilon) {
            const auto hit_point = origin + dir * t;
            out_normal           = (hit_point - sphere.center) / r;
        }
        else {
            out_normal = -dir;
        }
        return true;
    }
}

namespace aru::engine {
    WorldBounds computeWorldBounds(
        const Scene&             scene,
        EntityId                 entity,
        const ColliderComponent& collider
    ) noexcept {
        const auto world = scene.worldMatrix(entity);
        const auto c0    = aru::math::Vec3{world[0].x, world[0].y, world[0].z};
        const auto c1    = aru::math::Vec3{world[1].x, world[1].y, world[1].z};
        const auto c2    = aru::math::Vec3{world[2].x, world[2].y, world[2].z};
        const auto t     = aru::math::Vec3{world[3].x, world[3].y, world[3].z};

        const auto ox = sanitizeFinite(collider.offset.x);
        const auto oy = sanitizeFinite(collider.offset.y);
        const auto oz = sanitizeFinite(collider.offset.z);
        const auto hx = sanitizeNonNegative(collider.half_extents.x);
        const auto hy = sanitizeNonNegative(collider.half_extents.y);
        const auto hz = sanitizeNonNegative(collider.half_extents.z);
        const auto r  = sanitizeNonNegative(collider.radius);

        auto bounds  = WorldBounds{};
        bounds.shape = collider.shape;

        switch (collider.shape) {
            case ColliderShape::Aabb3D: {
                bounds.center       = t + c0 * ox + c1 * oy + c2 * oz;
                bounds.half_extents = {
                    std::abs(c0.x) * hx + std::abs(c1.x) * hy + std::abs(c2.x) * hz,
                    std::abs(c0.y) * hx + std::abs(c1.y) * hy + std::abs(c2.y) * hz,
                    std::abs(c0.z) * hx + std::abs(c1.z) * hy + std::abs(c2.z) * hz
                };
                bounds.radius = 0.0f;
                break;
            }
            case ColliderShape::Sphere3D: {
                const auto s0       = aru::math::length(c0);
                const auto s1       = aru::math::length(c1);
                const auto s2       = aru::math::length(c2);
                const auto max_s    = std::max({s0, s1, s2});
                bounds.center       = t + c0 * ox + c1 * oy + c2 * oz;
                bounds.radius       = r * max_s;
                bounds.half_extents = {bounds.radius, bounds.radius, bounds.radius};
                break;
            }
            case ColliderShape::Aabb2D: {
                bounds.center = {
                    t.x + c0.x * ox + c1.x * oy,
                    t.y + c0.y * ox + c1.y * oy,
                    0.0f
                };
                bounds.half_extents = {
                    std::abs(c0.x) * hx + std::abs(c1.x) * hy,
                    std::abs(c0.y) * hx + std::abs(c1.y) * hy,
                    0.0f
                };
                bounds.radius = 0.0f;
                break;
            }
            case ColliderShape::Circle2D: {
                const auto s0    = std::sqrt(c0.x * c0.x + c0.y * c0.y);
                const auto s1    = std::sqrt(c1.x * c1.x + c1.y * c1.y);
                const auto max_s = std::max(s0, s1);
                bounds.center    = {
                    t.x + c0.x * ox + c1.x * oy,
                    t.y + c0.y * ox + c1.y * oy,
                    0.0f
                };
                bounds.radius       = r * max_s;
                bounds.half_extents = {bounds.radius, bounds.radius, 0.0f};
                break;
            }
            default:
                break;
        }
        return bounds;
    }

    bool testBoundsOverlap(
        const WorldBounds& a,
        const WorldBounds& b,
        aru::math::Vec3*   out_normal,
        float*             out_penetration
    ) noexcept {
        if (isCollider2D(a.shape) != isCollider2D(b.shape)) {
            return false;
        }

        switch (a.shape) {
            case ColliderShape::Aabb3D:
                if (b.shape == ColliderShape::Aabb3D) {
                    return testAabb3DOverlap(a, b, out_normal, out_penetration);
                }
                return testAabb3DSphere3DOverlap(a, b, out_normal, out_penetration);
            case ColliderShape::Sphere3D:
                if (b.shape == ColliderShape::Sphere3D) {
                    return testSphere3DOverlap(a, b, out_normal, out_penetration);
                }
                if (testAabb3DSphere3DOverlap(b, a, out_normal, out_penetration)) {
                    if (out_normal != nullptr) {
                        *out_normal = -(*out_normal);
                    }
                    return true;
                }
                return false;
            case ColliderShape::Aabb2D:
                if (b.shape == ColliderShape::Aabb2D) {
                    return testAabb2DOverlap(a, b, out_normal, out_penetration);
                }
                return testAabb2DCircle2DOverlap(a, b, out_normal, out_penetration);
            case ColliderShape::Circle2D:
                if (b.shape == ColliderShape::Circle2D) {
                    return testCircle2DOverlap(a, b, out_normal, out_penetration);
                }
                if (testAabb2DCircle2DOverlap(b, a, out_normal, out_penetration)) {
                    if (out_normal != nullptr) {
                        *out_normal = -(*out_normal);
                    }
                    return true;
                }
                return false;
            default:
                return false;
        }
    }

    std::optional<RaycastHit> raycast3D(
        const Scene&           scene,
        const aru::math::Vec3& origin,
        const aru::math::Vec3& direction,
        float                  max_distance,
        uint32_t               query_mask,
        bool                   include_triggers
    ) noexcept {
        if (!std::isfinite(max_distance) || max_distance <= 0.0f || !isFiniteVec3(origin) || !isFiniteVec3(direction)) {
            return std::nullopt;
        }
        const auto dir_len_sq = aru::math::lengthSquared(direction);
        if (dir_len_sq <= 1.0e-12f) {
            return std::nullopt;
        }
        const auto dir = direction / std::sqrt(dir_len_sq);

        const auto* col_pool = scene.tryPool<ColliderComponent>();
        if (col_pool == nullptr || col_pool->empty()) {
            return std::nullopt;
        }

        auto best_hit      = std::optional<RaycastHit>{};
        auto best_distance = max_distance;

        const auto entities = col_pool->entities();
        const auto data     = col_pool->data();
        for (auto i = size_t{0u}; i < entities.size(); ++i) {
            const auto  entity = entities[i];
            const auto& col    = data[i];
            if (!col.enabled || isCollider2D(col.shape) || !scene.isAlive(entity)) {
                continue;
            }
            if ((col.layer_mask & query_mask) == 0u) {
                continue;
            }
            if (!include_triggers && col.is_trigger) {
                continue;
            }

            const auto bounds = computeWorldBounds(scene, entity, col);
            auto       hit_d  = 0.0f;
            auto       hit_n  = aru::math::Vec3{};
            const auto hit    = (bounds.shape == ColliderShape::Aabb3D)
                                    ? intersectRayAabb3D(origin, dir, best_distance, bounds, hit_d, hit_n)
                                    : intersectRaySphere3D(origin, dir, best_distance, bounds, hit_d, hit_n);
            if (!hit) {
                continue;
            }

            if (!best_hit.has_value() || hit_d < best_distance) {
                best_distance = hit_d;
                best_hit      = RaycastHit{
                    .entity     = entity,
                    .distance   = hit_d,
                    .point      = origin + dir * hit_d,
                    .normal     = hit_n,
                    .is_trigger = col.is_trigger
                };
            }
        }
        return best_hit;
    }

    size_t overlapPoint2D(
        const Scene&           scene,
        const aru::math::Vec2& point,
        std::vector<EntityId>& out_entities,
        uint32_t               query_mask,
        bool                   include_triggers
    ) {
        out_entities.clear();
        if (!isFiniteVec2(point)) {
            return 0u;
        }
        const auto* col_pool = scene.tryPool<ColliderComponent>();
        if (col_pool == nullptr || col_pool->empty()) {
            return 0u;
        }

        const auto entities = col_pool->entities();
        const auto data     = col_pool->data();
        for (auto i = size_t{0u}; i < entities.size(); ++i) {
            const auto  entity = entities[i];
            const auto& col    = data[i];
            if (!col.enabled || !isCollider2D(col.shape) || !scene.isAlive(entity)) {
                continue;
            }
            if ((col.layer_mask & query_mask) == 0u) {
                continue;
            }
            if (!include_triggers && col.is_trigger) {
                continue;
            }

            const auto bounds = computeWorldBounds(scene, entity, col);
            auto       inside = false;
            if (bounds.shape == ColliderShape::Aabb2D) {
                inside = std::abs(point.x - bounds.center.x) <= bounds.half_extents.x &&
                         std::abs(point.y - bounds.center.y) <= bounds.half_extents.y;
            }
            else {
                const auto dx = point.x - bounds.center.x;
                const auto dy = point.y - bounds.center.y;
                inside        = (dx * dx + dy * dy) <= (bounds.radius * bounds.radius);
            }
            if (inside) {
                out_entities.push_back(entity);
            }
        }
        return out_entities.size();
    }

    size_t overlapSphere3D(
        const Scene&           scene,
        const aru::math::Vec3& center,
        float                  radius,
        std::vector<EntityId>& out_entities,
        uint32_t               query_mask,
        bool                   include_triggers
    ) {
        out_entities.clear();
        if (!isFiniteVec3(center) || !std::isfinite(radius) || radius < 0.0f) {
            return 0u;
        }
        const auto* col_pool = scene.tryPool<ColliderComponent>();
        if (col_pool == nullptr || col_pool->empty()) {
            return 0u;
        }

        const auto query = WorldBounds{
            .shape        = ColliderShape::Sphere3D,
            .center       = center,
            .half_extents = {radius, radius, radius},
            .radius       = radius
        };

        const auto entities = col_pool->entities();
        const auto data     = col_pool->data();
        for (auto i = size_t{0u}; i < entities.size(); ++i) {
            const auto  entity = entities[i];
            const auto& col    = data[i];
            if (!col.enabled || isCollider2D(col.shape) || !scene.isAlive(entity)) {
                continue;
            }
            if ((col.layer_mask & query_mask) == 0u) {
                continue;
            }
            if (!include_triggers && col.is_trigger) {
                continue;
            }

            const auto bounds = computeWorldBounds(scene, entity, col);
            if (testBoundsOverlap(query, bounds)) {
                out_entities.push_back(entity);
            }
        }
        return out_entities.size();
    }

    size_t overlapBox3D(
        const Scene&           scene,
        const aru::math::Vec3& center,
        const aru::math::Vec3& half_extents,
        std::vector<EntityId>& out_entities,
        uint32_t               query_mask,
        bool                   include_triggers
    ) {
        out_entities.clear();
        if (!isFiniteVec3(center) || !isFiniteVec3(half_extents) ||
            half_extents.x < 0.0f || half_extents.y < 0.0f || half_extents.z < 0.0f) {
            return 0u;
        }
        const auto* col_pool = scene.tryPool<ColliderComponent>();
        if (col_pool == nullptr || col_pool->empty()) {
            return 0u;
        }

        const auto query = WorldBounds{
            .shape        = ColliderShape::Aabb3D,
            .center       = center,
            .half_extents = half_extents,
            .radius       = 0.0f
        };

        const auto entities = col_pool->entities();
        const auto data     = col_pool->data();
        for (auto i = size_t{0u}; i < entities.size(); ++i) {
            const auto  entity = entities[i];
            const auto& col    = data[i];
            if (!col.enabled || isCollider2D(col.shape) || !scene.isAlive(entity)) {
                continue;
            }
            if ((col.layer_mask & query_mask) == 0u) {
                continue;
            }
            if (!include_triggers && col.is_trigger) {
                continue;
            }

            const auto bounds = computeWorldBounds(scene, entity, col);
            if (testBoundsOverlap(query, bounds)) {
                out_entities.push_back(entity);
            }
        }
        return out_entities.size();
    }

    size_t collectOverlaps(
        const Scene&                scene,
        std::vector<CollisionPair>& out_pairs
    ) {
        out_pairs.clear();
        const auto* col_pool = scene.tryPool<ColliderComponent>();
        if (col_pool == nullptr || col_pool->size() < 2u) {
            return 0u;
        }

        struct ActiveEntry {
            EntityId                 entity{};
            const ColliderComponent* col{nullptr};
            WorldBounds              bounds{};
        };

        auto active = std::vector<ActiveEntry>{};
        active.reserve(col_pool->size());

        const auto entities = col_pool->entities();
        const auto data     = col_pool->data();
        for (auto i = size_t{0u}; i < entities.size(); ++i) {
            const auto  entity = entities[i];
            const auto& col    = data[i];
            if (!col.enabled || !scene.isAlive(entity)) {
                continue;
            }
            active.push_back(ActiveEntry{
                .entity = entity,
                .col    = &col,
                .bounds = computeWorldBounds(scene, entity, col)
            });
        }

        for (auto i = size_t{0u}; i < active.size(); ++i) {
            for (auto j = i + 1u; j < active.size(); ++j) {
                const auto& a = active[i];
                const auto& b = active[j];
                if (!colliderLayersCompatible(*a.col, *b.col)) {
                    continue;
                }
                auto normal      = aru::math::Vec3{};
                auto penetration = 0.0f;
                if (testBoundsOverlap(a.bounds, b.bounds, &normal, &penetration)) {
                    out_pairs.push_back(CollisionPair{
                        .entity_a    = a.entity,
                        .entity_b    = b.entity,
                        .normal      = normal,
                        .penetration = penetration,
                        .is_trigger  = a.col->is_trigger || b.col->is_trigger
                    });
                }
            }
        }
        return out_pairs.size();
    }
}
