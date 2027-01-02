module;
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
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

    struct ShapeCastHit {
        EntityId        entity{};
        float           fraction{1.0f};
        float           distance{0.0f};
        aru::math::Vec3 point{0.0f, 0.0f, 0.0f};
        aru::math::Vec3 normal{0.0f, 1.0f, 0.0f};
        bool            started_penetrating{false};
        bool            is_trigger{false};
    };

    struct MoveSlideResult {
        aru::math::Vec3 applied_motion{0.0f, 0.0f, 0.0f};
        aru::math::Vec3 remaining_velocity{0.0f, 0.0f, 0.0f};
        aru::math::Vec3 last_normal{0.0f, 0.0f, 0.0f};
        uint32_t        slide_iterations{0u};
        bool            hit_wall{false};
        bool            hit_floor{false};
        EntityId        last_hit_entity{};
    };

    enum class ContactEventKind : uint32_t {
        Enter = 0,
        Stay  = 1,
        Exit  = 2
    };

    struct ContactEvent {
        ContactEventKind kind{ContactEventKind::Enter};
        CollisionPair    pair{};
    };

    class ContactTracker {
        struct TrackedPair {
            uint64_t      key_low{0u};
            uint64_t      key_high{0u};
            CollisionPair pair{};
        };

        std::vector<TrackedPair> prev_pairs{};
        std::vector<TrackedPair> curr_pairs{};

        public:
        void                 clear() noexcept;
        size_t               update(std::span<const CollisionPair> current_pairs, std::vector<ContactEvent>& out_events);
        [[nodiscard]] size_t activePairCount() const noexcept;
    };

    class SpatialGrid {
        public:
        struct Entry {
            EntityId          entity{};
            ColliderComponent collider{};
            WorldBounds       bounds{};
        };

        private:
        float                              cell_size{4.0f};
        uint32_t                           bucket_mask{1023u};
        std::vector<Entry>                 entries{};
        std::vector<std::vector<uint32_t>> buckets{};
        std::vector<uint32_t>              touched_buckets{};
        std::vector<uint32_t>              large_entries{};
        mutable std::vector<uint64_t>      candidate_pairs_scratch{};
        mutable std::vector<uint32_t>      visit_stamps{};
        mutable uint32_t                   current_stamp{0u};
        mutable size_t                     last_candidate_pairs{0u};

        public:
        explicit SpatialGrid(float initial_cell_size = 4.0f, uint32_t bucket_count = 1024u);

        void                                 clear() noexcept;
        void                                 setCellSize(float new_cell_size) noexcept;
        [[nodiscard]] float                  cellSize() const noexcept;
        void                                 rebuild(const Scene& scene);
        [[nodiscard]] size_t                 entryCount() const noexcept;
        [[nodiscard]] size_t                 occupiedBucketCount() const noexcept;
        [[nodiscard]] size_t                 lastCandidatePairCount() const noexcept;
        [[nodiscard]] std::span<const Entry> gridEntries() const noexcept;
        size_t                               collectOverlaps(std::vector<CollisionPair>& out_pairs) const;
        size_t                               queryAabb3D(const aru::math::Vec3& min_p, const aru::math::Vec3& max_p, std::vector<uint32_t>& out_indices) const;
        size_t                               queryAabb2D(const aru::math::Vec2& min_p, const aru::math::Vec2& max_p, std::vector<uint32_t>& out_indices) const;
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

    [[nodiscard]] std::optional<ShapeCastHit> shapeCastSphere3D(
        const Scene&           scene,
        const aru::math::Vec3& origin,
        float                  radius,
        const aru::math::Vec3& direction,
        float                  max_distance     = 1000.0f,
        uint32_t               query_mask       = 0xFFFFFFFFu,
        bool                   include_triggers = true,
        EntityId               ignore_entity    = {},
        const SpatialGrid*     broadphase       = nullptr
    ) noexcept;

    [[nodiscard]] std::optional<ShapeCastHit> shapeCastBox3D(
        const Scene&           scene,
        const aru::math::Vec3& origin,
        const aru::math::Vec3& half_extents,
        const aru::math::Vec3& direction,
        float                  max_distance     = 1000.0f,
        uint32_t               query_mask       = 0xFFFFFFFFu,
        bool                   include_triggers = true,
        EntityId               ignore_entity    = {},
        const SpatialGrid*     broadphase       = nullptr
    ) noexcept;

    [[nodiscard]] std::optional<ShapeCastHit> shapeCastCircle2D(
        const Scene&           scene,
        const aru::math::Vec2& origin,
        float                  radius,
        const aru::math::Vec2& direction,
        float                  max_distance     = 1000.0f,
        uint32_t               query_mask       = 0xFFFFFFFFu,
        bool                   include_triggers = true,
        EntityId               ignore_entity    = {},
        const SpatialGrid*     broadphase       = nullptr
    ) noexcept;

    [[nodiscard]] std::optional<ShapeCastHit> shapeCastBox2D(
        const Scene&           scene,
        const aru::math::Vec2& origin,
        const aru::math::Vec2& half_extents,
        const aru::math::Vec2& direction,
        float                  max_distance     = 1000.0f,
        uint32_t               query_mask       = 0xFFFFFFFFu,
        bool                   include_triggers = true,
        EntityId               ignore_entity    = {},
        const SpatialGrid*     broadphase       = nullptr
    ) noexcept;

    [[nodiscard]] MoveSlideResult moveAndSlide3D(
        Scene&                 scene,
        EntityId               entity,
        const aru::math::Vec3& motion,
        uint32_t               max_slides = 4u,
        float                  skin_width = 0.005f,
        const SpatialGrid*     broadphase = nullptr
    ) noexcept;

    [[nodiscard]] MoveSlideResult moveAndSlide2D(
        Scene&                 scene,
        EntityId               entity,
        const aru::math::Vec2& motion,
        uint32_t               max_slides = 4u,
        float                  skin_width = 0.005f,
        const SpatialGrid*     broadphase = nullptr
    ) noexcept;
}
