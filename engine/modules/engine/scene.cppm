module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

export module aru.engine:Scene;

import aru.core;
import :Behavior;

export namespace aru::engine {
    struct EntityTag {};
    using EntityId = aru::base::GenerationalHandle<EntityTag>;

    template <typename T>
    class ComponentPool {
        std::vector<uint32_t> sparse{};
        std::vector<EntityId> denseEntities{};
        std::vector<T>        denseData{};

        public:
        ComponentPool() = default;

        T* emplace(EntityId entity, T value) {
            if (!entity.isValid()) {
                return nullptr;
            }
            if (entity.index >= sparse.size()) {
                sparse.resize(static_cast<size_t>(entity.index) + 1u, aru::base::invalidIndex);
            }

            const uint32_t existingIdx = sparse[entity.index];
            if (existingIdx != aru::base::invalidIndex) {
                if (existingIdx < denseEntities.size() && denseEntities[existingIdx] == entity) {
                    denseData[existingIdx] = std::move(value);
                    return &denseData[existingIdx];
                }
                return nullptr;
            }

            const auto denseIdx = static_cast<uint32_t>(denseEntities.size());
            denseEntities.push_back(entity);
            denseData.push_back(std::move(value));
            sparse[entity.index] = denseIdx;
            return &denseData[denseIdx];
        }

        [[nodiscard]] bool has(EntityId entity) const noexcept {
            if (!entity.isValid() || entity.index >= sparse.size()) {
                return false;
            }
            const uint32_t denseIdx = sparse[entity.index];
            return denseIdx != aru::base::invalidIndex && denseIdx < denseEntities.size() && denseEntities[denseIdx] == entity;
        }

        [[nodiscard]] T* get(EntityId entity) noexcept {
            if (!has(entity)) {
                return nullptr;
            }
            return &denseData[sparse[entity.index]];
        }

        [[nodiscard]] const T* get(EntityId entity) const noexcept {
            if (!has(entity)) {
                return nullptr;
            }
            return &denseData[sparse[entity.index]];
        }

        bool remove(EntityId entity) noexcept {
            if (!has(entity)) {
                return false;
            }

            const uint32_t denseIdx = sparse[entity.index];
            const auto     lastIdx  = static_cast<uint32_t>(denseEntities.size() - 1u);
            if (denseIdx != lastIdx) {
                const EntityId movedEntity = denseEntities[lastIdx];
                denseEntities[denseIdx]    = movedEntity;
                denseData[denseIdx]        = std::move(denseData[lastIdx]);
                sparse[movedEntity.index]  = denseIdx;
            }

            denseEntities.pop_back();
            denseData.pop_back();
            sparse[entity.index] = aru::base::invalidIndex;
            return true;
        }

        void clear() noexcept {
            sparse.clear();
            denseEntities.clear();
            denseData.clear();
        }

        void swap(ComponentPool& other) noexcept {
            sparse.swap(other.sparse);
            denseEntities.swap(other.denseEntities);
            denseData.swap(other.denseData);
        }

        [[nodiscard]] size_t                    size() const noexcept { return denseData.size(); }
        [[nodiscard]] bool                      empty() const noexcept { return denseData.empty(); }
        [[nodiscard]] std::span<const EntityId> entities() const noexcept { return denseEntities; }
        [[nodiscard]] std::span<T>              data() noexcept { return denseData; }
        [[nodiscard]] std::span<const T>        data() const noexcept { return denseData; }
    };

    struct NameComponent {
        std::string name{};
    };

    struct TransformComponent {
        aru::math::Vec3 position{0.0f, 0.0f, 0.0f};
        aru::math::Vec3 rotationEuler{0.0f, 0.0f, 0.0f};
        aru::math::Vec3 scale{1.0f, 1.0f, 1.0f};
        EntityId        parent{};

        [[nodiscard]] aru::math::Mat4 localMatrix() const noexcept;
    };

    enum class PrimitiveMeshKind : uint32_t {
        None    = 0,
        Pyramid = 1,
        Cube    = 2,
        Sphere  = 3,
        Plane   = 4
    };

    [[nodiscard]] constexpr std::string_view primitiveMeshKindName(PrimitiveMeshKind kind) noexcept {
        switch (kind) {
            case PrimitiveMeshKind::Pyramid:
                return "Pyramid";
            case PrimitiveMeshKind::Cube:
                return "Cube";
            case PrimitiveMeshKind::Sphere:
                return "Sphere";
            case PrimitiveMeshKind::Plane:
                return "Plane";
            case PrimitiveMeshKind::None:
            default:
                return "None";
        }
    }

    [[nodiscard]] constexpr PrimitiveMeshKind parsePrimitiveMeshKind(std::string_view name) noexcept {
        if (name == "Pyramid") {
            return PrimitiveMeshKind::Pyramid;
        }
        if (name == "Cube") {
            return PrimitiveMeshKind::Cube;
        }
        if (name == "Sphere") {
            return PrimitiveMeshKind::Sphere;
        }
        if (name == "Plane") {
            return PrimitiveMeshKind::Plane;
        }
        return PrimitiveMeshKind::None;
    }

    struct MeshRendererComponent {
        PrimitiveMeshKind meshKind{PrimitiveMeshKind::Cube};
        aru::math::Vec4   color{1.0f, 1.0f, 1.0f, 1.0f};
        aru::math::Vec4   rimColor{0.40f, 0.72f, 1.0f, 0.45f};
        float             rimPower{3.0f};
        bool              visible{true};
        float             spinSpeed{0.0f};
    };

    struct SpriteRendererComponent {
        aru::math::Vec2 size{128.0f, 128.0f};
        aru::math::Vec2 origin{0.5f, 0.5f};
        aru::math::Vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
        float           sortLayer{0.0f};
        bool            useIconTexture{false};
        bool            visible{true};
    };

    struct CameraComponent {
        float fovYRadians{0.78539816f};
        float nearPlane{0.1f};
        float farPlane{200.0f};
        bool  primary{true};
    };

    struct LightComponent {
        aru::math::Vec3 direction{-0.45f, -0.82f, -0.35f};
        float           intensity{1.15f};
        aru::math::Vec4 skyColor{0.34f, 0.44f, 0.62f, 1.0f};
        aru::math::Vec4 groundColor{0.11f, 0.10f, 0.14f, 1.0f};
        bool            enabled{true};
    };

    class Scene {
        struct EntitySlot {
            uint32_t generation{1u};
            bool     alive{false};
            uint64_t uid{0u};
        };

        std::vector<EntitySlot>                slots{};
        std::vector<uint32_t>                  freeIndices{};
        std::vector<EntityId>                  aliveOrder{};
        uint64_t                               nextUid{1u};
        ComponentPool<NameComponent>           namePool{};
        ComponentPool<TransformComponent>      transformPool{};
        ComponentPool<MeshRendererComponent>   meshPool{};
        ComponentPool<SpriteRendererComponent> spritePool{};
        ComponentPool<CameraComponent>         cameraPool{};
        ComponentPool<LightComponent>          lightPool{};
        BehaviorGraph                          behavior{};

        public:
        Scene() = default;

        EntityId createEntity(std::string_view name = "Entity");
        EntityId createEntityWithUid(uint64_t uid, std::string_view name = "Entity");
        bool     destroyEntity(EntityId entity) noexcept;

        [[nodiscard]] bool                      isAlive(EntityId entity) const noexcept;
        [[nodiscard]] uint64_t                  entityUid(EntityId entity) const noexcept;
        [[nodiscard]] EntityId                  findEntityByUid(uint64_t uid) const noexcept;
        [[nodiscard]] EntityId                  findEntityByName(std::string_view name) const noexcept;
        [[nodiscard]] size_t                    entityCount() const noexcept;
        [[nodiscard]] std::span<const EntityId> entities() const noexcept;
        void                                    clear() noexcept;
        void                                    swap(Scene& other) noexcept;

        bool                          setParent(EntityId child, EntityId parent) noexcept;
        [[nodiscard]] aru::math::Mat4 worldMatrix(EntityId entity) const noexcept;
        [[nodiscard]] aru::math::Vec3 worldPosition(EntityId entity) const noexcept;

        [[nodiscard]] ComponentPool<NameComponent>&                 names() noexcept;
        [[nodiscard]] const ComponentPool<NameComponent>&           names() const noexcept;
        [[nodiscard]] ComponentPool<TransformComponent>&            transforms() noexcept;
        [[nodiscard]] const ComponentPool<TransformComponent>&      transforms() const noexcept;
        [[nodiscard]] ComponentPool<MeshRendererComponent>&         meshRenderers() noexcept;
        [[nodiscard]] const ComponentPool<MeshRendererComponent>&   meshRenderers() const noexcept;
        [[nodiscard]] ComponentPool<SpriteRendererComponent>&       spriteRenderers() noexcept;
        [[nodiscard]] const ComponentPool<SpriteRendererComponent>& spriteRenderers() const noexcept;
        [[nodiscard]] ComponentPool<CameraComponent>&               cameras() noexcept;
        [[nodiscard]] const ComponentPool<CameraComponent>&         cameras() const noexcept;
        [[nodiscard]] ComponentPool<LightComponent>&                lights() noexcept;
        [[nodiscard]] const ComponentPool<LightComponent>&          lights() const noexcept;

        bool setName(EntityId entity, std::string_view name);
        bool addMeshRenderer(EntityId entity, const MeshRendererComponent& component);
        bool addSpriteRenderer(EntityId entity, const SpriteRendererComponent& component);
        bool addCamera(EntityId entity, const CameraComponent& component);
        bool addLight(EntityId entity, const LightComponent& component);

        [[nodiscard]] BehaviorGraph&       behaviorGraph() noexcept;
        [[nodiscard]] const BehaviorGraph& behaviorGraph() const noexcept;
    };

    uint32_t evaluateBehaviorStep(
        Scene&                    scene,
        const BehaviorInputState& input,
        float                     fixedDeltaSeconds,
        float                     elapsedSeconds,
        bool                      justEnteredPlay
    ) noexcept;

    void seedDefaultShowcaseScene(Scene& scene);
}