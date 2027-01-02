module;
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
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

    [[nodiscard]] bool intersectRayAabb3DSlab(
        const aru::math::Vec3&          origin,
        const aru::math::Vec3&          dir,
        float                           max_distance,
        const aru::engine::WorldBounds& box,
        float&                          out_entry,
        float&                          out_exit,
        aru::math::Vec3&                out_entry_normal
    ) noexcept {
        const auto min_p   = box.center - box.half_extents;
        const auto max_p   = box.center + box.half_extents;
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

        if (t_max < 0.0f || t_min > max_distance) {
            return false;
        }
        out_entry = t_min;
        out_exit  = t_max;
        if (hit_axis == 0) {
            out_entry_normal = {hit_normal, 0.0f, 0.0f};
        }
        else if (hit_axis == 1) {
            out_entry_normal = {0.0f, hit_normal, 0.0f};
        }
        else if (hit_axis == 2) {
            out_entry_normal = {0.0f, 0.0f, hit_normal};
        }
        else {
            out_entry_normal = -dir;
        }
        return true;
    }

    [[nodiscard]] bool intersectRayAabb2DSlab(
        const aru::math::Vec2&          origin,
        const aru::math::Vec2&          dir,
        float                           max_distance,
        const aru::engine::WorldBounds& box,
        float&                          out_entry,
        float&                          out_exit,
        aru::math::Vec3&                out_entry_normal
    ) noexcept {
        const auto min_x   = box.center.x - box.half_extents.x;
        const auto max_x   = box.center.x + box.half_extents.x;
        const auto min_y   = box.center.y - box.half_extents.y;
        const auto max_y   = box.center.y + box.half_extents.y;
        const auto o_arr   = std::array<float, 2>{origin.x, origin.y};
        const auto d_arr   = std::array<float, 2>{dir.x, dir.y};
        const auto min_arr = std::array<float, 2>{min_x, min_y};
        const auto max_arr = std::array<float, 2>{max_x, max_y};

        auto t_min      = 0.0f;
        auto t_max      = max_distance;
        auto hit_axis   = -1;
        auto hit_normal = 0.0f;

        for (auto axis = 0; axis < 2; ++axis) {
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

        if (t_max < 0.0f || t_min > max_distance) {
            return false;
        }
        out_entry = t_min;
        out_exit  = t_max;
        if (hit_axis == 0) {
            out_entry_normal = {hit_normal, 0.0f, 0.0f};
        }
        else if (hit_axis == 1) {
            out_entry_normal = {0.0f, hit_normal, 0.0f};
        }
        else {
            out_entry_normal = {-dir.x, -dir.y, 0.0f};
        }
        return true;
    }

    [[nodiscard]] bool intersectRayCircle2D(
        const aru::math::Vec2&          origin,
        const aru::math::Vec2&          dir,
        float                           max_distance,
        const aru::engine::WorldBounds& circle,
        float&                          out_distance,
        aru::math::Vec3&                out_normal
    ) noexcept {
        const auto mx   = origin.x - circle.center.x;
        const auto my   = origin.y - circle.center.y;
        const auto r    = circle.radius;
        const auto c    = (mx * mx + my * my) - r * r;
        const auto b    = mx * dir.x + my * dir.y;
        const auto disc = b * b - c;

        if (c <= 0.0f) {
            out_distance = 0.0f;
            out_normal   = {-dir.x, -dir.y, 0.0f};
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
            const auto hx = origin.x + dir.x * t;
            const auto hy = origin.y + dir.y * t;
            out_normal    = {(hx - circle.center.x) / r, (hy - circle.center.y) / r, 0.0f};
        }
        else {
            out_normal = {-dir.x, -dir.y, 0.0f};
        }
        return true;
    }

    [[nodiscard]] bool sweepSphereVsAabb3D(
        const aru::engine::WorldBounds& sphere,
        const aru::math::Vec3&          dir,
        float                           max_distance,
        const aru::engine::WorldBounds& box,
        float&                          out_distance,
        aru::math::Vec3&                out_point,
        aru::math::Vec3&                out_normal
    ) noexcept {
        const auto expanded = aru::engine::WorldBounds{
            .shape        = aru::engine::ColliderShape::Aabb3D,
            .center       = box.center,
            .half_extents = {
                box.half_extents.x + sphere.radius,
                box.half_extents.y + sphere.radius,
                box.half_extents.z + sphere.radius
            },
            .radius = 0.0f
        };

        auto t_entry      = 0.0f;
        auto t_exit       = 0.0f;
        auto entry_normal = aru::math::Vec3{};
        if (!intersectRayAabb3DSlab(sphere.center, dir, max_distance, expanded, t_entry, t_exit, entry_normal)) {
            return false;
        }

        const auto bmin = box.center - box.half_extents;
        const auto bmax = box.center + box.half_extents;
        const auto t_hi = std::min(t_exit, max_distance);
        auto       t    = std::max(0.0f, t_entry);

        for (auto step = 0; step < 32; ++step) {
            const auto q = sphere.center + dir * t;
            const auto closest = aru::math::Vec3{
                std::clamp(q.x, bmin.x, bmax.x),
                std::clamp(q.y, bmin.y, bmax.y),
                std::clamp(q.z, bmin.z, bmax.z)
            };
            const auto delta   = q - closest;
            const auto dist_sq = aru::math::lengthSquared(delta);
            const auto dist    = std::sqrt(dist_sq);
            const auto sdf     = dist - sphere.radius;
            if (sdf <= 1.0e-4f) {
                out_distance = t;
                out_point    = closest;
                out_normal   = (dist > collision_epsilon) ? (delta / dist) : entry_normal;
                return true;
            }
            t += std::max(sdf, 1.0e-5f);
            if (t > t_hi + 1.0e-5f) {
                return false;
            }
        }
        return false;
    }

    [[nodiscard]] bool sweepCircleVsAabb2D(
        const aru::engine::WorldBounds& circle,
        const aru::math::Vec2&          dir,
        float                           max_distance,
        const aru::engine::WorldBounds& box,
        float&                          out_distance,
        aru::math::Vec3&                out_point,
        aru::math::Vec3&                out_normal
    ) noexcept {
        const auto expanded = aru::engine::WorldBounds{
            .shape        = aru::engine::ColliderShape::Aabb2D,
            .center       = box.center,
            .half_extents = {
                box.half_extents.x + circle.radius,
                box.half_extents.y + circle.radius,
                0.0f
            },
            .radius = 0.0f
        };

        auto t_entry      = 0.0f;
        auto t_exit       = 0.0f;
        auto entry_normal = aru::math::Vec3{};
        if (!intersectRayAabb2DSlab({circle.center.x, circle.center.y}, dir, max_distance, expanded, t_entry, t_exit, entry_normal)) {
            return false;
        }

        const auto min_x = box.center.x - box.half_extents.x;
        const auto max_x = box.center.x + box.half_extents.x;
        const auto min_y = box.center.y - box.half_extents.y;
        const auto max_y = box.center.y + box.half_extents.y;
        const auto t_hi  = std::min(t_exit, max_distance);
        auto       t     = std::max(0.0f, t_entry);

        for (auto step = 0; step < 32; ++step) {
            const auto qx      = circle.center.x + dir.x * t;
            const auto qy      = circle.center.y + dir.y * t;
            const auto cx      = std::clamp(qx, min_x, max_x);
            const auto cy      = std::clamp(qy, min_y, max_y);
            const auto dx      = qx - cx;
            const auto dy      = qy - cy;
            const auto dist    = std::sqrt(dx * dx + dy * dy);
            const auto sdf     = dist - circle.radius;
            if (sdf <= 1.0e-4f) {
                out_distance = t;
                out_point    = {cx, cy, 0.0f};
                out_normal   = (dist > collision_epsilon) ? aru::math::Vec3{dx / dist, dy / dist, 0.0f} : entry_normal;
                return true;
            }
            t += std::max(sdf, 1.0e-5f);
            if (t > t_hi + 1.0e-5f) {
                return false;
            }
        }
        return false;
    }

    [[nodiscard]] bool sweepBounds(
        const aru::engine::WorldBounds& mover,
        const aru::math::Vec3&          dir,
        float                           max_distance,
        const aru::engine::WorldBounds& target,
        float&                          out_distance,
        aru::math::Vec3&                out_point,
        aru::math::Vec3&                out_normal,
        bool&                           out_penetrating
    ) noexcept {
        if (aru::engine::isCollider2D(mover.shape) != aru::engine::isCollider2D(target.shape)) {
            return false;
        }

        auto mtv_n = aru::math::Vec3{};
        auto pen   = 0.0f;
        if (aru::engine::testBoundsOverlap(mover, target, &mtv_n, &pen)) {
            out_penetrating = true;
            out_distance    = 0.0f;
            out_normal      = -mtv_n;
            out_point       = mover.center + mtv_n * ((mover.radius > 0.0f) ? mover.radius : 0.0f);
            return true;
        }

        out_penetrating = false;

        switch (mover.shape) {
            case aru::engine::ColliderShape::Aabb3D: {
                if (target.shape == aru::engine::ColliderShape::Aabb3D) {
                    const auto expanded = aru::engine::WorldBounds{
                        .shape        = aru::engine::ColliderShape::Aabb3D,
                        .center       = target.center,
                        .half_extents = target.half_extents + mover.half_extents,
                        .radius       = 0.0f
                    };
                    if (!intersectRayAabb3D(mover.center, dir, max_distance, expanded, out_distance, out_normal)) {
                        return false;
                    }
                    const auto hit_center = mover.center + dir * out_distance;
                    const auto bmin       = target.center - target.half_extents;
                    const auto bmax       = target.center + target.half_extents;
                    out_point = {
                        std::clamp(hit_center.x, bmin.x, bmax.x),
                        std::clamp(hit_center.y, bmin.y, bmax.y),
                        std::clamp(hit_center.z, bmin.z, bmax.z)
                    };
                    return true;
                }
                // Symmetrically sweep target sphere against mover box along -dir.
                auto dummy_point = aru::math::Vec3{};
                auto rev_normal  = aru::math::Vec3{};
                if (!sweepSphereVsAabb3D(target, -dir, max_distance, mover, out_distance, dummy_point, rev_normal)) {
                    return false;
                }
                out_normal = -rev_normal;
                out_point  = target.center - out_normal * target.radius;
                return true;
            }
            case aru::engine::ColliderShape::Sphere3D: {
                if (target.shape == aru::engine::ColliderShape::Sphere3D) {
                    const auto expanded = aru::engine::WorldBounds{
                        .shape        = aru::engine::ColliderShape::Sphere3D,
                        .center       = target.center,
                        .half_extents = {target.radius + mover.radius, target.radius + mover.radius, target.radius + mover.radius},
                        .radius       = target.radius + mover.radius
                    };
                    if (!intersectRaySphere3D(mover.center, dir, max_distance, expanded, out_distance, out_normal)) {
                        return false;
                    }
                    out_point = target.center + out_normal * target.radius;
                    return true;
                }
                return sweepSphereVsAabb3D(mover, dir, max_distance, target, out_distance, out_point, out_normal);
            }
            case aru::engine::ColliderShape::Aabb2D: {
                const auto dir2 = aru::math::Vec2{dir.x, dir.y};
                if (target.shape == aru::engine::ColliderShape::Aabb2D) {
                    const auto expanded = aru::engine::WorldBounds{
                        .shape        = aru::engine::ColliderShape::Aabb2D,
                        .center       = target.center,
                        .half_extents = {
                            target.half_extents.x + mover.half_extents.x,
                            target.half_extents.y + mover.half_extents.y,
                            0.0f
                        },
                        .radius = 0.0f
                    };
                    auto t_exit = 0.0f;
                    if (!intersectRayAabb2DSlab({mover.center.x, mover.center.y}, dir2, max_distance, expanded, out_distance, t_exit, out_normal)) {
                        return false;
                    }
                    const auto hx = mover.center.x + dir2.x * out_distance;
                    const auto hy = mover.center.y + dir2.y * out_distance;
                    out_point     = {
                        std::clamp(hx, target.center.x - target.half_extents.x, target.center.x + target.half_extents.x),
                        std::clamp(hy, target.center.y - target.half_extents.y, target.center.y + target.half_extents.y),
                        0.0f
                    };
                    return true;
                }
                auto dummy_point = aru::math::Vec3{};
                auto rev_normal  = aru::math::Vec3{};
                if (!sweepCircleVsAabb2D(target, {-dir2.x, -dir2.y}, max_distance, mover, out_distance, dummy_point, rev_normal)) {
                    return false;
                }
                out_normal = -rev_normal;
                out_point  = {
                    target.center.x - out_normal.x * target.radius,
                    target.center.y - out_normal.y * target.radius,
                    0.0f
                };
                return true;
            }
            case aru::engine::ColliderShape::Circle2D: {
                const auto dir2 = aru::math::Vec2{dir.x, dir.y};
                if (target.shape == aru::engine::ColliderShape::Circle2D) {
                    const auto expanded = aru::engine::WorldBounds{
                        .shape        = aru::engine::ColliderShape::Circle2D,
                        .center       = target.center,
                        .half_extents = {target.radius + mover.radius, target.radius + mover.radius, 0.0f},
                        .radius       = target.radius + mover.radius
                    };
                    if (!intersectRayCircle2D({mover.center.x, mover.center.y}, dir2, max_distance, expanded, out_distance, out_normal)) {
                        return false;
                    }
                    out_point = {
                        target.center.x + out_normal.x * target.radius,
                        target.center.y + out_normal.y * target.radius,
                        0.0f
                    };
                    return true;
                }
                return sweepCircleVsAabb2D(mover, dir2, max_distance, target, out_distance, out_point, out_normal);
            }
            default:
                return false;
        }
    }

    [[nodiscard]] constexpr uint32_t nextPowerOfTwo(uint32_t value) noexcept {
        if (value <= 64u) {
            return 64u;
        }
        if (value >= 65536u) {
            return 65536u;
        }
        auto p = uint32_t{64u};
        while (p < value && p < 65536u) {
            p <<= 1u;
        }
        return p;
    }

    [[nodiscard]] constexpr uint32_t hashCell(int32_t x, int32_t y, int32_t z, uint32_t mask) noexcept {
        const auto hx = static_cast<uint32_t>(x) * 73856093u;
        const auto hy = static_cast<uint32_t>(y) * 19349663u;
        const auto hz = static_cast<uint32_t>(z) * 83492791u;
        return (hx ^ hy ^ hz) & mask;
    }

    [[nodiscard]] int32_t worldToGridCoord(float value, float inv_cell_size) noexcept {
        const auto scaled = std::floor(value * inv_cell_size);
        if (!std::isfinite(scaled)) {
            return 0;
        }
        constexpr auto min_c = static_cast<float>(-1000000);
        constexpr auto max_c = static_cast<float>(1000000);
        return static_cast<int32_t>(std::clamp(scaled, min_c, max_c));
    }

    [[nodiscard]] constexpr bool boundsOverlapAabb3D(
        const aru::engine::WorldBounds& bounds,
        const aru::math::Vec3&          min_p,
        const aru::math::Vec3&          max_p
    ) noexcept {
        const auto bmin = bounds.center - bounds.half_extents;
        const auto bmax = bounds.center + bounds.half_extents;
        return (bmin.x <= max_p.x && bmax.x >= min_p.x) &&
               (bmin.y <= max_p.y && bmax.y >= min_p.y) &&
               (bmin.z <= max_p.z && bmax.z >= min_p.z);
    }

    [[nodiscard]] constexpr bool boundsOverlapAabb2D(
        const aru::engine::WorldBounds& bounds,
        const aru::math::Vec2&          min_p,
        const aru::math::Vec2&          max_p
    ) noexcept {
        const auto min_x = bounds.center.x - bounds.half_extents.x;
        const auto max_x = bounds.center.x + bounds.half_extents.x;
        const auto min_y = bounds.center.y - bounds.half_extents.y;
        const auto max_y = bounds.center.y + bounds.half_extents.y;
        return (min_x <= max_p.x && max_x >= min_p.x) &&
               (min_y <= max_p.y && max_y >= min_p.y);
    }

    [[nodiscard]] constexpr uint64_t packEntityKey(aru::engine::EntityId entity) noexcept {
        return (static_cast<uint64_t>(entity.generation) << 32u) | static_cast<uint64_t>(entity.index);
    }

    [[nodiscard]] std::optional<aru::engine::ShapeCastHit> runShapeCast(
        const aru::engine::Scene&       scene,
        const aru::engine::WorldBounds& mover,
        const aru::math::Vec3&          dir,
        float                           max_distance,
        uint32_t                        query_mask,
        bool                            include_triggers,
        aru::engine::EntityId           ignore_entity,
        const aru::engine::SpatialGrid* broadphase
    ) noexcept {
        auto best_hit  = std::optional<aru::engine::ShapeCastHit>{};
        auto best_dist = max_distance;

        auto evaluate_candidate = [&](aru::engine::EntityId entity, const aru::engine::ColliderComponent& col, const aru::engine::WorldBounds& bounds) {
            if (!col.enabled || entity == ignore_entity || aru::engine::isCollider2D(col.shape) != aru::engine::isCollider2D(mover.shape)) {
                return;
            }
            if ((col.layer_mask & query_mask) == 0u) {
                return;
            }
            if (!include_triggers && col.is_trigger) {
                return;
            }

            auto hit_dist    = 0.0f;
            auto hit_point   = aru::math::Vec3{};
            auto hit_normal  = aru::math::Vec3{};
            auto penetrating = false;
            if (!sweepBounds(mover, dir, best_dist, bounds, hit_dist, hit_point, hit_normal, penetrating)) {
                return;
            }

            if (!best_hit.has_value() || hit_dist < best_dist || (penetrating && !best_hit->started_penetrating)) {
                best_dist = hit_dist;
                best_hit  = aru::engine::ShapeCastHit{
                    .entity              = entity,
                    .fraction            = (max_distance > 0.0f) ? (hit_dist / max_distance) : 0.0f,
                    .distance            = hit_dist,
                    .point               = hit_point,
                    .normal              = hit_normal,
                    .started_penetrating = penetrating,
                    .is_trigger          = col.is_trigger
                };
            }
        };

        if (broadphase != nullptr) {
            const auto end_c = mover.center + dir * max_distance;
            const auto min_p = aru::math::Vec3{
                std::min(mover.center.x, end_c.x) - mover.half_extents.x,
                std::min(mover.center.y, end_c.y) - mover.half_extents.y,
                std::min(mover.center.z, end_c.z) - mover.half_extents.z
            };
            const auto max_p = aru::math::Vec3{
                std::max(mover.center.x, end_c.x) + mover.half_extents.x,
                std::max(mover.center.y, end_c.y) + mover.half_extents.y,
                std::max(mover.center.z, end_c.z) + mover.half_extents.z
            };
            auto       indices = std::vector<uint32_t>{};
            const auto entries = broadphase->gridEntries();
            if (aru::engine::isCollider2D(mover.shape)) {
                static_cast<void>(broadphase->queryAabb2D({min_p.x, min_p.y}, {max_p.x, max_p.y}, indices));
            }
            else {
                static_cast<void>(broadphase->queryAabb3D(min_p, max_p, indices));
            }
            for (const auto idx : indices) {
                const auto& entry = entries[idx];
                evaluate_candidate(entry.entity, entry.collider, entry.bounds);
            }
            return best_hit;
        }

        const auto* col_pool = scene.tryPool<aru::engine::ColliderComponent>();
        if (col_pool == nullptr || col_pool->empty()) {
            return std::nullopt;
        }

        const auto entities = col_pool->entities();
        const auto data     = col_pool->data();
        for (auto i = size_t{0u}; i < entities.size(); ++i) {
            const auto entity = entities[i];
            if (!scene.isAlive(entity)) {
                continue;
            }
            const auto& col = data[i];
            if (!col.enabled || entity == ignore_entity || aru::engine::isCollider2D(col.shape) != aru::engine::isCollider2D(mover.shape)) {
                continue;
            }
            const auto bounds = aru::engine::computeWorldBounds(scene, entity, col);
            evaluate_candidate(entity, col, bounds);
        }
        return best_hit;
    }

    [[nodiscard]] aru::engine::MoveSlideResult runMoveAndSlide(
        aru::engine::Scene&             scene,
        aru::engine::EntityId           entity,
        const aru::math::Vec3&          motion,
        uint32_t                        max_slides,
        float                           skin_width,
        bool                            mode_2d,
        const aru::engine::SpatialGrid* broadphase
    ) noexcept {
        auto result = aru::engine::MoveSlideResult{};
        if (!scene.isAlive(entity) || !isFiniteVec3(motion)) {
            return result;
        }
        auto* tr        = scene.transforms().get(entity);
        const auto* col = scene.get<aru::engine::ColliderComponent>(entity);
        if (tr == nullptr || col == nullptr || !col->enabled) {
            return result;
        }
        if (aru::engine::isCollider2D(col->shape) != mode_2d) {
            return result;
        }

        const auto clamped_slides = std::clamp(max_slides, uint32_t{1u}, uint32_t{16u});
        const auto safe_skin      = std::clamp(sanitizeNonNegative(skin_width), 0.0005f, 0.25f);

        // Pre-depenetration (2 iterations) against solid compatible colliders.
        auto depen_indices = std::vector<uint32_t>{};
        for (auto dp = 0; dp < 2; ++dp) {
            auto mover = aru::engine::computeWorldBounds(scene, entity, *col);
            auto any_pushed = false;

            auto try_push = [&](aru::engine::EntityId other, const aru::engine::ColliderComponent& other_col, const aru::engine::WorldBounds& other_bounds) {
                if (other == entity || !other_col.enabled || other_col.is_trigger ||
                    !aru::engine::colliderLayersCompatible(*col, other_col) ||
                    aru::engine::isCollider2D(other_col.shape) != mode_2d) {
                    return;
                }
                auto mtv_n = aru::math::Vec3{};
                auto pen   = 0.0f;
                if (aru::engine::testBoundsOverlap(mover, other_bounds, &mtv_n, &pen)) {
                    const auto push = mtv_n * (pen + safe_skin * 0.25f);
                    tr->position.x -= push.x;
                    tr->position.y -= push.y;
                    if (!mode_2d) {
                        tr->position.z -= push.z;
                    }
                    mover      = aru::engine::computeWorldBounds(scene, entity, *col);
                    any_pushed = true;
                }
            };

            if (broadphase != nullptr) {
                const auto pad = aru::math::Vec3{safe_skin, safe_skin, mode_2d ? 0.0f : safe_skin};
                const auto min_p = mover.center - mover.half_extents - pad;
                const auto max_p = mover.center + mover.half_extents + pad;
                const auto entries = broadphase->gridEntries();
                if (mode_2d) {
                    static_cast<void>(broadphase->queryAabb2D({min_p.x, min_p.y}, {max_p.x, max_p.y}, depen_indices));
                }
                else {
                    static_cast<void>(broadphase->queryAabb3D(min_p, max_p, depen_indices));
                }
                for (const auto idx : depen_indices) {
                    const auto& e = entries[idx];
                    try_push(e.entity, e.collider, e.bounds);
                }
            }
            else if (const auto* col_pool = scene.tryPool<aru::engine::ColliderComponent>()) {
                const auto entities = col_pool->entities();
                const auto data     = col_pool->data();
                for (auto i = size_t{0u}; i < entities.size(); ++i) {
                    if (!scene.isAlive(entities[i])) {
                        continue;
                    }
                    try_push(entities[i], data[i], aru::engine::computeWorldBounds(scene, entities[i], data[i]));
                }
            }

            if (!any_pushed) {
                break;
            }
        }

        auto remaining       = aru::math::Vec3{motion.x, motion.y, mode_2d ? 0.0f : motion.z};
        auto prev_normal     = aru::math::Vec3{};
        auto has_prev_normal = false;

        for (auto iter = uint32_t{0u}; iter < clamped_slides; ++iter) {
            const auto rem_len_sq = aru::math::lengthSquared(remaining);
            if (rem_len_sq <= 1.0e-10f) {
                remaining = {};
                break;
            }
            const auto rem_len = std::sqrt(rem_len_sq);
            const auto dir     = remaining / rem_len;
            const auto mover   = aru::engine::computeWorldBounds(scene, entity, *col);

            const auto hit = runShapeCast(scene, mover, dir, rem_len + safe_skin, col->collide_mask, false, entity, broadphase);
            if (!hit.has_value()) {
                tr->position.x += remaining.x;
                tr->position.y += remaining.y;
                if (!mode_2d) {
                    tr->position.z += remaining.z;
                }
                result.applied_motion += remaining;
                remaining = {};
                break;
            }

            // Ensure target's layer also accepts our layer (bidirectional mask check).
            auto compat_hit = hit;
            if (const auto* hit_col = scene.get<aru::engine::ColliderComponent>(hit->entity)) {
                if (!aru::engine::colliderLayersCompatible(*col, *hit_col)) {
                    compat_hit = std::nullopt;
                }
            }
            if (!compat_hit.has_value()) {
                tr->position.x += remaining.x;
                tr->position.y += remaining.y;
                if (!mode_2d) {
                    tr->position.z += remaining.z;
                }
                result.applied_motion += remaining;
                remaining = {};
                break;
            }

            const auto safe_travel = std::min(rem_len, std::max(0.0f, compat_hit->distance - safe_skin));
            const auto step_delta  = dir * safe_travel;
            tr->position.x += step_delta.x;
            tr->position.y += step_delta.y;
            if (!mode_2d) {
                tr->position.z += step_delta.z;
            }
            result.applied_motion += step_delta;
            result.last_normal     = compat_hit->normal;
            result.last_hit_entity = compat_hit->entity;
            ++result.slide_iterations;

            if (mode_2d) {
                if (compat_hit->normal.y > 0.65f) {
                    result.hit_floor = true;
                }
                if (std::abs(compat_hit->normal.x) > 0.35f) {
                    result.hit_wall = true;
                }
            }
            else {
                if (compat_hit->normal.y > 0.65f) {
                    result.hit_floor = true;
                }
                else if (std::abs(compat_hit->normal.y) <= 0.65f) {
                    result.hit_wall = true;
                }
            }

            auto leftover = remaining - step_delta;
            const auto vn = aru::math::dot(leftover, compat_hit->normal);
            if (vn < 0.0f) {
                leftover -= compat_hit->normal * vn;
            }
            if (mode_2d) {
                leftover.z = 0.0f;
            }

            if (has_prev_normal && aru::math::dot(leftover, prev_normal) < -1.0e-5f) {
                if (mode_2d) {
                    leftover = {};
                }
                else {
                    const auto crease     = aru::math::cross(prev_normal, compat_hit->normal);
                    const auto crease_len = aru::math::length(crease);
                    if (crease_len > 1.0e-5f) {
                        const auto axis = crease / crease_len;
                        leftover        = axis * aru::math::dot(leftover, axis);
                    }
                    else {
                        leftover = {};
                    }
                }
            }

            prev_normal     = compat_hit->normal;
            has_prev_normal = true;
            remaining       = leftover;
        }

        result.remaining_velocity = remaining;
        return result;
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

    void ContactTracker::clear() noexcept {
        prev_pairs.clear();
        curr_pairs.clear();
    }

    size_t ContactTracker::update(std::span<const CollisionPair> current_pairs, std::vector<ContactEvent>& out_events) {
        out_events.clear();
        curr_pairs.clear();
        curr_pairs.reserve(current_pairs.size());

        for (const auto& pair : current_pairs) {
            auto ka = packEntityKey(pair.entity_a);
            auto kb = packEntityKey(pair.entity_b);
            if (ka > kb) {
                std::swap(ka, kb);
            }
            curr_pairs.push_back(TrackedPair{
                .key_low  = ka,
                .key_high = kb,
                .pair     = pair
            });
        }

        auto pair_less = [](const TrackedPair& a, const TrackedPair& b) noexcept {
            return (a.key_low < b.key_low) || (a.key_low == b.key_low && a.key_high < b.key_high);
        };
        auto pair_eq = [](const TrackedPair& a, const TrackedPair& b) noexcept {
            return a.key_low == b.key_low && a.key_high == b.key_high;
        };

        std::sort(curr_pairs.begin(), curr_pairs.end(), pair_less);
        curr_pairs.erase(std::unique(curr_pairs.begin(), curr_pairs.end(), pair_eq), curr_pairs.end());

        auto i = size_t{0u};
        auto j = size_t{0u};
        while (i < prev_pairs.size() && j < curr_pairs.size()) {
            if (pair_less(prev_pairs[i], curr_pairs[j])) {
                out_events.push_back(ContactEvent{.kind = ContactEventKind::Exit, .pair = prev_pairs[i].pair});
                ++i;
            }
            else if (pair_less(curr_pairs[j], prev_pairs[i])) {
                out_events.push_back(ContactEvent{.kind = ContactEventKind::Enter, .pair = curr_pairs[j].pair});
                ++j;
            }
            else {
                out_events.push_back(ContactEvent{.kind = ContactEventKind::Stay, .pair = curr_pairs[j].pair});
                ++i;
                ++j;
            }
        }
        while (i < prev_pairs.size()) {
            out_events.push_back(ContactEvent{.kind = ContactEventKind::Exit, .pair = prev_pairs[i].pair});
            ++i;
        }
        while (j < curr_pairs.size()) {
            out_events.push_back(ContactEvent{.kind = ContactEventKind::Enter, .pair = curr_pairs[j].pair});
            ++j;
        }

        prev_pairs.swap(curr_pairs);
        return out_events.size();
    }

    size_t ContactTracker::activePairCount() const noexcept {
        return prev_pairs.size();
    }

    SpatialGrid::SpatialGrid(float initial_cell_size, uint32_t bucket_count) {
        const auto sanitized_size = (std::isfinite(initial_cell_size) && initial_cell_size > 0.01f) ? initial_cell_size : 4.0f;
        const auto pow2_buckets   = nextPowerOfTwo(bucket_count);
        cell_size                 = sanitized_size;
        bucket_mask               = pow2_buckets - 1u;
        buckets.resize(pow2_buckets);
    }

    void SpatialGrid::clear() noexcept {
        for (const auto b_idx : touched_buckets) {
            buckets[b_idx].clear();
        }
        touched_buckets.clear();
        large_entries.clear();
        entries.clear();
        last_candidate_pairs = 0u;
    }

    void SpatialGrid::setCellSize(float new_cell_size) noexcept {
        if (std::isfinite(new_cell_size) && new_cell_size > 0.01f) {
            cell_size = new_cell_size;
        }
    }

    float SpatialGrid::cellSize() const noexcept {
        return cell_size;
    }

    void SpatialGrid::rebuild(const Scene& scene) {
        clear();
        const auto* col_pool = scene.tryPool<ColliderComponent>();
        if (col_pool == nullptr || col_pool->empty()) {
            return;
        }

        const auto inv_cell = 1.0f / cell_size;
        const auto entities = col_pool->entities();
        const auto data     = col_pool->data();
        entries.reserve(entities.size());

        for (auto i = size_t{0u}; i < entities.size(); ++i) {
            const auto  entity = entities[i];
            const auto& col    = data[i];
            if (!col.enabled || !scene.isAlive(entity)) {
                continue;
            }
            const auto bounds    = computeWorldBounds(scene, entity, col);
            const auto entry_idx = static_cast<uint32_t>(entries.size());
            entries.push_back(Entry{
                .entity   = entity,
                .collider = col,
                .bounds   = bounds
            });

            const auto min_cx = worldToGridCoord(bounds.center.x - bounds.half_extents.x, inv_cell);
            const auto max_cx = worldToGridCoord(bounds.center.x + bounds.half_extents.x, inv_cell);
            const auto min_cy = worldToGridCoord(bounds.center.y - bounds.half_extents.y, inv_cell);
            const auto max_cy = worldToGridCoord(bounds.center.y + bounds.half_extents.y, inv_cell);
            const auto min_cz = isCollider2D(col.shape) ? 0 : worldToGridCoord(bounds.center.z - bounds.half_extents.z, inv_cell);
            const auto max_cz = isCollider2D(col.shape) ? 0 : worldToGridCoord(bounds.center.z + bounds.half_extents.z, inv_cell);

            const auto span_x = static_cast<uint64_t>(max_cx - min_cx) + 1u;
            const auto span_y = static_cast<uint64_t>(max_cy - min_cy) + 1u;
            const auto span_z = static_cast<uint64_t>(max_cz - min_cz) + 1u;
            if (span_x * span_y * span_z > 64u) {
                large_entries.push_back(entry_idx);
                continue;
            }

            for (auto cz = min_cz; cz <= max_cz; ++cz) {
                for (auto cy = min_cy; cy <= max_cy; ++cy) {
                    for (auto cx = min_cx; cx <= max_cx; ++cx) {
                        const auto b_idx  = hashCell(cx, cy, cz, bucket_mask);
                        auto&      bucket = buckets[b_idx];
                        if (bucket.empty()) {
                            touched_buckets.push_back(b_idx);
                            bucket.push_back(entry_idx);
                        }
                        else if (std::find(bucket.begin(), bucket.end(), entry_idx) == bucket.end()) {
                            bucket.push_back(entry_idx);
                        }
                    }
                }
            }
        }
    }

    size_t SpatialGrid::entryCount() const noexcept {
        return entries.size();
    }

    size_t SpatialGrid::occupiedBucketCount() const noexcept {
        return touched_buckets.size();
    }

    size_t SpatialGrid::lastCandidatePairCount() const noexcept {
        return last_candidate_pairs;
    }

    std::span<const SpatialGrid::Entry> SpatialGrid::gridEntries() const noexcept {
        return entries;
    }

    size_t SpatialGrid::collectOverlaps(std::vector<CollisionPair>& out_pairs) const {
        out_pairs.clear();
        candidate_pairs_scratch.clear();
        last_candidate_pairs = 0u;
        if (entries.size() < 2u) {
            return 0u;
        }

        for (const auto b_idx : touched_buckets) {
            const auto& bucket = buckets[b_idx];
            for (auto i = size_t{0u}; i < bucket.size(); ++i) {
                for (auto j = i + 1u; j < bucket.size(); ++j) {
                    auto a = bucket[i];
                    auto b = bucket[j];
                    if (a > b) {
                        std::swap(a, b);
                    }
                    candidate_pairs_scratch.push_back((static_cast<uint64_t>(a) << 32u) | static_cast<uint64_t>(b));
                }
            }
        }

        const auto entry_count = static_cast<uint32_t>(entries.size());
        for (const auto le : large_entries) {
            for (auto other = uint32_t{0u}; other < entry_count; ++other) {
                if (other == le) {
                    continue;
                }
                const auto a = (le < other) ? le : other;
                const auto b = (le < other) ? other : le;
                candidate_pairs_scratch.push_back((static_cast<uint64_t>(a) << 32u) | static_cast<uint64_t>(b));
            }
        }

        std::sort(candidate_pairs_scratch.begin(), candidate_pairs_scratch.end());
        candidate_pairs_scratch.erase(std::unique(candidate_pairs_scratch.begin(), candidate_pairs_scratch.end()), candidate_pairs_scratch.end());
        last_candidate_pairs = candidate_pairs_scratch.size();

        for (const auto packed : candidate_pairs_scratch) {
            const auto  idx_a = static_cast<uint32_t>(packed >> 32u);
            const auto  idx_b = static_cast<uint32_t>(packed & 0xFFFFFFFFu);
            const auto& a     = entries[idx_a];
            const auto& b     = entries[idx_b];
            if (!colliderLayersCompatible(a.collider, b.collider)) {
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
                    .is_trigger  = a.collider.is_trigger || b.collider.is_trigger
                });
            }
        }
        return out_pairs.size();
    }

    size_t SpatialGrid::queryAabb3D(const aru::math::Vec3& min_p, const aru::math::Vec3& max_p, std::vector<uint32_t>& out_indices) const {
        out_indices.clear();
        if (entries.empty() || !isFiniteVec3(min_p) || !isFiniteVec3(max_p)) {
            return 0u;
        }

        const auto inv_cell = 1.0f / cell_size;
        const auto min_cx   = worldToGridCoord(min_p.x, inv_cell);
        const auto max_cx   = worldToGridCoord(max_p.x, inv_cell);
        const auto min_cy   = worldToGridCoord(min_p.y, inv_cell);
        const auto max_cy   = worldToGridCoord(max_p.y, inv_cell);
        const auto min_cz   = worldToGridCoord(min_p.z, inv_cell);
        const auto max_cz   = worldToGridCoord(max_p.z, inv_cell);

        const auto span_x = static_cast<uint64_t>(std::max(0, max_cx - min_cx)) + 1u;
        const auto span_y = static_cast<uint64_t>(std::max(0, max_cy - min_cy)) + 1u;
        const auto span_z = static_cast<uint64_t>(std::max(0, max_cz - min_cz)) + 1u;
        if (span_x * span_y * span_z > 256u) {
            for (auto i = uint32_t{0u}; i < static_cast<uint32_t>(entries.size()); ++i) {
                if (!isCollider2D(entries[i].collider.shape) && boundsOverlapAabb3D(entries[i].bounds, min_p, max_p)) {
                    out_indices.push_back(i);
                }
            }
            return out_indices.size();
        }

        if (visit_stamps.size() < entries.size()) {
            visit_stamps.resize(entries.size(), 0u);
        }
        ++current_stamp;
        if (current_stamp == 0u) {
            std::fill(visit_stamps.begin(), visit_stamps.end(), 0u);
            current_stamp = 1u;
        }

        for (const auto idx : large_entries) {
            if (visit_stamps[idx] != current_stamp) {
                visit_stamps[idx] = current_stamp;
                if (!isCollider2D(entries[idx].collider.shape) && boundsOverlapAabb3D(entries[idx].bounds, min_p, max_p)) {
                    out_indices.push_back(idx);
                }
            }
        }

        for (auto cz = min_cz; cz <= max_cz; ++cz) {
            for (auto cy = min_cy; cy <= max_cy; ++cy) {
                for (auto cx = min_cx; cx <= max_cx; ++cx) {
                    const auto b_idx = hashCell(cx, cy, cz, bucket_mask);
                    for (const auto idx : buckets[b_idx]) {
                        if (visit_stamps[idx] != current_stamp) {
                            visit_stamps[idx] = current_stamp;
                            if (!isCollider2D(entries[idx].collider.shape) && boundsOverlapAabb3D(entries[idx].bounds, min_p, max_p)) {
                                out_indices.push_back(idx);
                            }
                        }
                    }
                }
            }
        }
        return out_indices.size();
    }

    size_t SpatialGrid::queryAabb2D(const aru::math::Vec2& min_p, const aru::math::Vec2& max_p, std::vector<uint32_t>& out_indices) const {
        out_indices.clear();
        if (entries.empty() || !isFiniteVec2(min_p) || !isFiniteVec2(max_p)) {
            return 0u;
        }

        const auto inv_cell = 1.0f / cell_size;
        const auto min_cx   = worldToGridCoord(min_p.x, inv_cell);
        const auto max_cx   = worldToGridCoord(max_p.x, inv_cell);
        const auto min_cy   = worldToGridCoord(min_p.y, inv_cell);
        const auto max_cy   = worldToGridCoord(max_p.y, inv_cell);

        const auto span_x = static_cast<uint64_t>(std::max(0, max_cx - min_cx)) + 1u;
        const auto span_y = static_cast<uint64_t>(std::max(0, max_cy - min_cy)) + 1u;
        if (span_x * span_y > 256u) {
            for (auto i = uint32_t{0u}; i < static_cast<uint32_t>(entries.size()); ++i) {
                if (isCollider2D(entries[i].collider.shape) && boundsOverlapAabb2D(entries[i].bounds, min_p, max_p)) {
                    out_indices.push_back(i);
                }
            }
            return out_indices.size();
        }

        if (visit_stamps.size() < entries.size()) {
            visit_stamps.resize(entries.size(), 0u);
        }
        ++current_stamp;
        if (current_stamp == 0u) {
            std::fill(visit_stamps.begin(), visit_stamps.end(), 0u);
            current_stamp = 1u;
        }

        for (const auto idx : large_entries) {
            if (visit_stamps[idx] != current_stamp) {
                visit_stamps[idx] = current_stamp;
                if (isCollider2D(entries[idx].collider.shape) && boundsOverlapAabb2D(entries[idx].bounds, min_p, max_p)) {
                    out_indices.push_back(idx);
                }
            }
        }

        for (auto cy = min_cy; cy <= max_cy; ++cy) {
            for (auto cx = min_cx; cx <= max_cx; ++cx) {
                const auto b_idx = hashCell(cx, cy, 0, bucket_mask);
                for (const auto idx : buckets[b_idx]) {
                    if (visit_stamps[idx] != current_stamp) {
                        visit_stamps[idx] = current_stamp;
                        if (isCollider2D(entries[idx].collider.shape) && boundsOverlapAabb2D(entries[idx].bounds, min_p, max_p)) {
                            out_indices.push_back(idx);
                        }
                    }
                }
            }
        }
        return out_indices.size();
    }

    std::optional<ShapeCastHit> shapeCastSphere3D(
        const Scene&           scene,
        const aru::math::Vec3& origin,
        float                  radius,
        const aru::math::Vec3& direction,
        float                  max_distance,
        uint32_t               query_mask,
        bool                   include_triggers,
        EntityId               ignore_entity,
        const SpatialGrid*     broadphase
    ) noexcept {
        if (!isFiniteVec3(origin) || !isFiniteVec3(direction) || !std::isfinite(radius) || radius < 0.0f ||
            !std::isfinite(max_distance) || max_distance <= 0.0f) {
            return std::nullopt;
        }
        const auto len_sq = aru::math::lengthSquared(direction);
        if (len_sq <= 1.0e-12f) {
            return std::nullopt;
        }
        const auto dir   = direction / std::sqrt(len_sq);
        const auto mover = WorldBounds{
            .shape        = ColliderShape::Sphere3D,
            .center       = origin,
            .half_extents = {radius, radius, radius},
            .radius       = radius
        };
        return runShapeCast(scene, mover, dir, max_distance, query_mask, include_triggers, ignore_entity, broadphase);
    }

    std::optional<ShapeCastHit> shapeCastBox3D(
        const Scene&           scene,
        const aru::math::Vec3& origin,
        const aru::math::Vec3& half_extents,
        const aru::math::Vec3& direction,
        float                  max_distance,
        uint32_t               query_mask,
        bool                   include_triggers,
        EntityId               ignore_entity,
        const SpatialGrid*     broadphase
    ) noexcept {
        if (!isFiniteVec3(origin) || !isFiniteVec3(half_extents) || !isFiniteVec3(direction) ||
            half_extents.x < 0.0f || half_extents.y < 0.0f || half_extents.z < 0.0f ||
            !std::isfinite(max_distance) || max_distance <= 0.0f) {
            return std::nullopt;
        }
        const auto len_sq = aru::math::lengthSquared(direction);
        if (len_sq <= 1.0e-12f) {
            return std::nullopt;
        }
        const auto dir   = direction / std::sqrt(len_sq);
        const auto mover = WorldBounds{
            .shape        = ColliderShape::Aabb3D,
            .center       = origin,
            .half_extents = half_extents,
            .radius       = 0.0f
        };
        return runShapeCast(scene, mover, dir, max_distance, query_mask, include_triggers, ignore_entity, broadphase);
    }

    std::optional<ShapeCastHit> shapeCastCircle2D(
        const Scene&           scene,
        const aru::math::Vec2& origin,
        float                  radius,
        const aru::math::Vec2& direction,
        float                  max_distance,
        uint32_t               query_mask,
        bool                   include_triggers,
        EntityId               ignore_entity,
        const SpatialGrid*     broadphase
    ) noexcept {
        if (!isFiniteVec2(origin) || !isFiniteVec2(direction) || !std::isfinite(radius) || radius < 0.0f ||
            !std::isfinite(max_distance) || max_distance <= 0.0f) {
            return std::nullopt;
        }
        const auto len_sq = direction.x * direction.x + direction.y * direction.y;
        if (len_sq <= 1.0e-12f) {
            return std::nullopt;
        }
        const auto inv_len = 1.0f / std::sqrt(len_sq);
        const auto dir     = aru::math::Vec3{direction.x * inv_len, direction.y * inv_len, 0.0f};
        const auto mover   = WorldBounds{
            .shape        = ColliderShape::Circle2D,
            .center       = {origin.x, origin.y, 0.0f},
            .half_extents = {radius, radius, 0.0f},
            .radius       = radius
        };
        return runShapeCast(scene, mover, dir, max_distance, query_mask, include_triggers, ignore_entity, broadphase);
    }

    std::optional<ShapeCastHit> shapeCastBox2D(
        const Scene&           scene,
        const aru::math::Vec2& origin,
        const aru::math::Vec2& half_extents,
        const aru::math::Vec2& direction,
        float                  max_distance,
        uint32_t               query_mask,
        bool                   include_triggers,
        EntityId               ignore_entity,
        const SpatialGrid*     broadphase
    ) noexcept {
        if (!isFiniteVec2(origin) || !isFiniteVec2(half_extents) || !isFiniteVec2(direction) ||
            half_extents.x < 0.0f || half_extents.y < 0.0f ||
            !std::isfinite(max_distance) || max_distance <= 0.0f) {
            return std::nullopt;
        }
        const auto len_sq = direction.x * direction.x + direction.y * direction.y;
        if (len_sq <= 1.0e-12f) {
            return std::nullopt;
        }
        const auto inv_len = 1.0f / std::sqrt(len_sq);
        const auto dir     = aru::math::Vec3{direction.x * inv_len, direction.y * inv_len, 0.0f};
        const auto mover   = WorldBounds{
            .shape        = ColliderShape::Aabb2D,
            .center       = {origin.x, origin.y, 0.0f},
            .half_extents = {half_extents.x, half_extents.y, 0.0f},
            .radius       = 0.0f
        };
        return runShapeCast(scene, mover, dir, max_distance, query_mask, include_triggers, ignore_entity, broadphase);
    }

    MoveSlideResult moveAndSlide3D(
        Scene&                 scene,
        EntityId               entity,
        const aru::math::Vec3& motion,
        uint32_t               max_slides,
        float                  skin_width,
        const SpatialGrid*     broadphase
    ) noexcept {
        return runMoveAndSlide(scene, entity, motion, max_slides, skin_width, false, broadphase);
    }

    MoveSlideResult moveAndSlide2D(
        Scene&                 scene,
        EntityId               entity,
        const aru::math::Vec2& motion,
        uint32_t               max_slides,
        float                  skin_width,
        const SpatialGrid*     broadphase
    ) noexcept {
        return runMoveAndSlide(scene, entity, {motion.x, motion.y, 0.0f}, max_slides, skin_width, true, broadphase);
    }
}
