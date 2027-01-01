module;
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

module aru.editor;

import aru.core;
import aru.renderer;
import aru.engine;
import :ViewportInteraction;

namespace {
    [[nodiscard]] constexpr float baseBoundingRadius(aru::engine::PrimitiveMeshKind kind) noexcept {
        switch (kind) {
            case aru::engine::PrimitiveMeshKind::Pyramid:
                return 0.95f;
            case aru::engine::PrimitiveMeshKind::Cube:
                return 0.86f;
            case aru::engine::PrimitiveMeshKind::Sphere:
                return 0.36f;
            case aru::engine::PrimitiveMeshKind::Plane:
                return 1.20f;
            case aru::engine::PrimitiveMeshKind::None:
            default:
                return 0.0f;
        }
    }

    [[nodiscard]] float raySegmentDistance(
        const aru::render3d::Ray3D& ray,
        const aru::math::Vec3&      segA,
        const aru::math::Vec3&      segB
    ) noexcept {
        const aru::math::Vec3 u    = ray.direction;
        const aru::math::Vec3 v    = segB - segA;
        const aru::math::Vec3 w0   = ray.origin - segA;
        const float           aDot = aru::math::dot(u, u);
        const float           bDot = aru::math::dot(u, v);
        const float           cDot = aru::math::dot(v, v);
        const float           dDot = aru::math::dot(u, w0);
        const float           eDot = aru::math::dot(v, w0);

        if (aDot <= 1e-8f || cDot <= 1e-8f) {
            return aru::math::length(w0);
        }

        const float denom = aDot * cDot - bDot * bDot;
        float       t     = 0.0f;
        float       s     = 0.0f;

        if (denom <= 1e-6f) {
            s = std::clamp(eDot / cDot, 0.0f, 1.0f);
            t = std::max((bDot * s - dDot) / aDot, 0.0f);
        }
        else {
            t = (bDot * eDot - cDot * dDot) / denom;
            s = (aDot * eDot - bDot * dDot) / denom;

            if (s < 0.0f) {
                s = 0.0f;
                t = -dDot / aDot;
            }
            else if (s > 1.0f) {
                s = 1.0f;
                t = (bDot - dDot) / aDot;
            }

            if (t < 0.0f) {
                t = 0.0f;
                s = std::clamp(eDot / cDot, 0.0f, 1.0f);
            }
        }

        const aru::math::Vec3 closestOnRay = ray.origin + u * t;
        const aru::math::Vec3 closestOnSeg = segA + v * s;
        return aru::math::length(closestOnRay - closestOnSeg);
    }
}

namespace aru::editor {
    aru::math::Vec3 gizmoAxisDirection(GizmoAxis axis) noexcept {
        switch (axis) {
            case GizmoAxis::X:
                return {1.0f, 0.0f, 0.0f};
            case GizmoAxis::Y:
                return {0.0f, 1.0f, 0.0f};
            case GizmoAxis::Z:
                return {0.0f, 0.0f, 1.0f};
            case GizmoAxis::None:
            default:
                return {0.0f, 0.0f, 0.0f};
        }
    }

    aru::engine::EntityId pickEntity3D(
        const aru::engine::Scene&      scene,
        const aru::render3d::Camera3D& camera,
        aru::math::Vec2                localMousePos
    ) noexcept {
        const aru::render3d::Ray3D ray = camera.screenPointToRay(localMousePos);
        const float                a   = aru::math::dot(ray.direction, ray.direction);
        if (a <= aru::math::epsilon) {
            return {};
        }

        aru::engine::EntityId bestEntity{};
        float                 closestT = std::numeric_limits<float>::max();

        for (const aru::engine::EntityId entity : scene.entities()) {
            const aru::engine::MeshRendererComponent* mesh = scene.meshRenderers().get(entity);
            if (mesh == nullptr || !mesh->visible || mesh->mesh_kind == aru::engine::PrimitiveMeshKind::None) {
                continue;
            }

            const aru::engine::TransformComponent* transform = scene.transforms().get(entity);
            const aru::math::Vec3                  scale     = (transform != nullptr) ? transform->scale : aru::math::Vec3{1.0f, 1.0f, 1.0f};
            const float                            maxScale  = std::max({std::abs(scale.x), std::abs(scale.y), std::abs(scale.z)});
            const float                            radius    = baseBoundingRadius(mesh->mesh_kind) * maxScale;
            if (!(radius > 0.0f) || !std::isfinite(radius)) {
                continue;
            }

            aru::math::Vec3 center = scene.worldPosition(entity);
            if (mesh->mesh_kind == aru::engine::PrimitiveMeshKind::Pyramid) {
                center.y += 0.8f * std::abs(scale.y);
            }

            const aru::math::Vec3 oc           = ray.origin - center;
            const float           halfB        = aru::math::dot(oc, ray.direction);
            const float           c            = aru::math::dot(oc, oc) - radius * radius;
            const float           discriminant = halfB * halfB - a * c;
            if (discriminant < 0.0f) {
                continue;
            }

            const float sqrtD = std::sqrt(discriminant);
            float       t     = (-halfB - sqrtD) / a;
            if (t < 0.0f) {
                t = (-halfB + sqrtD) / a;
            }
            if (t >= 0.0f && t < closestT) {
                closestT   = t;
                bestEntity = entity;
            }
        }

        return bestEntity;
    }

    aru::engine::EntityId pickEntity2D(
        const aru::engine::Scene&      scene,
        const aru::render2d::Camera2D& camera,
        aru::math::Vec2                localMousePos
    ) noexcept {
        const aru::math::Vec2 worldPos = camera.screenToWorld(localMousePos);

        aru::engine::EntityId bestEntity{};
        float                 bestSortLayer = -std::numeric_limits<float>::infinity();
        bool                  hasHit        = false;

        for (const aru::engine::EntityId entity : scene.entities()) {
            const aru::engine::SpriteRendererComponent* sprite = scene.spriteRenderers().get(entity);
            if (sprite == nullptr || !sprite->visible) {
                continue;
            }

            const aru::math::Vec3 worldP3 = scene.worldPosition(entity);
            const float           minX    = worldP3.x - sprite->origin.x * sprite->size.x;
            const float           minY    = worldP3.y - sprite->origin.y * sprite->size.y;
            const float           maxX    = minX + sprite->size.x;
            const float           maxY    = minY + sprite->size.y;
            const float           loX     = std::min(minX, maxX);
            const float           hiX     = std::max(minX, maxX);
            const float           loY     = std::min(minY, maxY);
            const float           hiY     = std::max(minY, maxY);

            if (worldPos.x >= loX && worldPos.x <= hiX && worldPos.y >= loY && worldPos.y <= hiY) {
                if (!hasHit || sprite->sort_layer >= bestSortLayer) {
                    hasHit        = true;
                    bestSortLayer = sprite->sort_layer;
                    bestEntity    = entity;
                }
            }
        }

        return bestEntity;
    }

    GizmoAxis hitTestGizmoAxis(
        const aru::render3d::Camera3D& camera,
        const aru::math::Vec3&         gizmoOrigin,
        aru::math::Vec2                localMousePos,
        float                          worldScaleFactor
    ) noexcept {
        const float                scale      = std::max(camera.safeDistance() * worldScaleFactor, 0.1f);
        const float                segStart   = 0.10f * scale;
        const float                segEnd     = 1.05f * scale;
        const float                pickRadius = 0.15f * scale;
        const aru::render3d::Ray3D ray        = camera.screenPointToRay(localMousePos);

        constexpr std::array<GizmoAxis, 3> axes{GizmoAxis::X, GizmoAxis::Y, GizmoAxis::Z};
        GizmoAxis                          bestAxis = GizmoAxis::None;
        float                              bestDist = pickRadius;

        for (const GizmoAxis axis : axes) {
            const aru::math::Vec3 dir  = gizmoAxisDirection(axis);
            const aru::math::Vec3 segA = gizmoOrigin + dir * segStart;
            const aru::math::Vec3 segB = gizmoOrigin + dir * segEnd;
            const float           dist = raySegmentDistance(ray, segA, segB);
            if (dist <= bestDist) {
                bestDist = dist;
                bestAxis = axis;
            }
        }

        return bestAxis;
    }

    float projectRayOntoAxis(
        const aru::render3d::Ray3D& ray,
        const aru::math::Vec3&      axisOrigin,
        const aru::math::Vec3&      axisDir
    ) noexcept {
        const aru::math::Vec3 d = aru::math::normalize(ray.direction);
        const aru::math::Vec3 a = aru::math::normalize(axisDir);
        if (aru::math::lengthSquared(d) <= aru::math::epsilon || aru::math::lengthSquared(a) <= aru::math::epsilon) {
            return 0.0f;
        }

        const float b     = aru::math::dot(d, a);
        const float denom = 1.0f - b * b;
        if (denom <= 1e-5f) {
            return 0.0f;
        }

        const aru::math::Vec3 w0 = ray.origin - axisOrigin;
        const float           c  = aru::math::dot(d, w0);
        const float           e  = aru::math::dot(a, w0);
        const float           s  = (e - b * c) / denom;
        return std::isfinite(s) ? s : 0.0f;
    }
}
