module;
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

export module aru.engine:Collision;

import aru.core;
import :Scene;

export namespace aru::engine {
    enum class ColliderShape : uint32_t {
        Aabb3D   = 0,
        Sphere3D = 1,
        Aabb2D   = 2,
        Circle2D = 3
    };

    [[nodiscard]] constexpr bool isCollider2D(ColliderShape shape) noexcept {
        return shape == ColliderShape::Aabb2D || shape == ColliderShape::Circle2D;
    }

    [[nodiscard]] constexpr std::string_view colliderShapeName(ColliderShape shape) noexcept {
        switch (shape) {
            case ColliderShape::Aabb3D:
                return "Aabb3D";
            case ColliderShape::Sphere3D:
                return "Sphere3D";
            case ColliderShape::Aabb2D:
                return "Aabb2D";
            case ColliderShape::Circle2D:
                return "Circle2D";
            default:
                return "Aabb3D";
        }
    }

    [[nodiscard]] constexpr bool tryParseColliderShape(std::string_view name, ColliderShape& out_shape) noexcept {
        if (name == "Aabb3D") {
            out_shape = ColliderShape::Aabb3D;
            return true;
        }
        if (name == "Sphere3D") {
            out_shape = ColliderShape::Sphere3D;
            return true;
        }
        if (name == "Aabb2D") {
            out_shape = ColliderShape::Aabb2D;
            return true;
        }
        if (name == "Circle2D") {
            out_shape = ColliderShape::Circle2D;
            return true;
        }
        return false;
    }

    struct ColliderComponent {
        ColliderShape   shape{ColliderShape::Aabb3D};
        aru::math::Vec3 offset{0.0f, 0.0f, 0.0f};
        aru::math::Vec3 half_extents{0.5f, 0.5f, 0.5f};
        float           radius{0.5f};
        uint32_t        layer_mask{1u};
        uint32_t        collide_mask{0xFFFFFFFFu};
        bool            is_trigger{false};
        bool            enabled{true};
    };

    struct WorldBounds {
        ColliderShape   shape{ColliderShape::Aabb3D};
        aru::math::Vec3 center{0.0f, 0.0f, 0.0f};
        aru::math::Vec3 half_extents{0.5f, 0.5f, 0.5f};
        float           radius{0.5f};
    };

    struct RaycastHit {
        EntityId        entity{};
        float           distance{0.0f};
        aru::math::Vec3 point{0.0f, 0.0f, 0.0f};
        aru::math::Vec3 normal{0.0f, 1.0f, 0.0f};
        bool            is_trigger{false};
    };

    struct CollisionPair {
        EntityId        entity_a{};
        EntityId        entity_b{};
        aru::math::Vec3 normal{0.0f, 0.0f, 0.0f};
        float           penetration{0.0f};
        bool            is_trigger{false};
    };

    [[nodiscard]] constexpr bool colliderLayersCompatible(const ColliderComponent& a, const ColliderComponent& b) noexcept {
        return (a.layer_mask & b.collide_mask) != 0u && (b.layer_mask & a.collide_mask) != 0u;
    }

    [[nodiscard]] WorldBounds computeWorldBounds(
        const Scene&             scene,
        EntityId                 entity,
        const ColliderComponent& collider
    ) noexcept;

    [[nodiscard]] bool testBoundsOverlap(
        const WorldBounds& a,
        const WorldBounds& b,
        aru::math::Vec3*   out_normal      = nullptr,
        float*             out_penetration = nullptr
    ) noexcept;

    [[nodiscard]] std::optional<RaycastHit> raycast3D(
        const Scene&           scene,
        const aru::math::Vec3& origin,
        const aru::math::Vec3& direction,
        float                  max_distance     = 1000.0f,
        uint32_t               query_mask       = 0xFFFFFFFFu,
        bool                   include_triggers = true
    ) noexcept;

    size_t overlapPoint2D(
        const Scene&           scene,
        const aru::math::Vec2& point,
        std::vector<EntityId>& out_entities,
        uint32_t               query_mask       = 0xFFFFFFFFu,
        bool                   include_triggers = true
    );

    size_t overlapSphere3D(
        const Scene&           scene,
        const aru::math::Vec3& center,
        float                  radius,
        std::vector<EntityId>& out_entities,
        uint32_t               query_mask       = 0xFFFFFFFFu,
        bool                   include_triggers = true
    );

    size_t overlapBox3D(
        const Scene&           scene,
        const aru::math::Vec3& center,
        const aru::math::Vec3& half_extents,
        std::vector<EntityId>& out_entities,
        uint32_t               query_mask       = 0xFFFFFFFFu,
        bool                   include_triggers = true
    );

    size_t collectOverlaps(
        const Scene&                scene,
        std::vector<CollisionPair>& out_pairs
    );
}
