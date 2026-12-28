module;
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module aru.engine;

import aru.core;
import :Behavior;
import :Scene;

namespace {
    inline constexpr uint32_t maxParentCycleCheckDepth = 64u;
    inline constexpr uint32_t maxWorldMatrixDepth      = 32u;

    [[nodiscard]] constexpr uint32_t advanceGeneration(uint32_t current) noexcept {
        ++current;
        return (current == aru::base::invalidGeneration) ? 1u : current;
    }
}

namespace aru::engine {
    aru::math::Mat4 TransformComponent::localMatrix() const noexcept {
        const aru::math::Mat4 t = aru::math::Mat4::translate(position);
        const aru::math::Mat4 r = aru::math::Quat::fromEuler(rotationEuler.x, rotationEuler.y, rotationEuler.z).toMat4();
        const aru::math::Mat4 s = aru::math::Mat4::scale(scale);
        return t * r * s;
    }

    EntityId Scene::createEntity(std::string_view name) {
        return createEntityWithUid(0u, name);
    }

    EntityId Scene::createEntityWithUid(uint64_t uid, std::string_view name) {
        uint64_t assignedUid = uid;
        if (assignedUid == 0u || findEntityByUid(assignedUid).isValid()) {
            do {
                assignedUid = nextUid;
                if (nextUid < std::numeric_limits<uint64_t>::max()) {
                    ++nextUid;
                }
                else {
                    nextUid = 1u;
                }
            } while (assignedUid == 0u || findEntityByUid(assignedUid).isValid());
        }
        else if (assignedUid >= nextUid && assignedUid < std::numeric_limits<uint64_t>::max()) {
            nextUid = assignedUid + 1u;
        }

        uint32_t index = aru::base::invalidIndex;
        if (!freeIndices.empty()) {
            index = freeIndices.back();
            freeIndices.pop_back();
            slots[index].alive = true;
            slots[index].uid   = assignedUid;
        }
        else {
            index = static_cast<uint32_t>(slots.size());
            if (freeIndices.capacity() < slots.size() + 1u) {
                freeIndices.reserve(slots.size() + 1u);
            }
            slots.push_back(EntitySlot{
                .generation = 1u,
                .alive      = true,
                .uid        = assignedUid
            });
        }

        const EntityId id{
            .index      = index,
            .generation = slots[index].generation
        };
        aliveOrder.push_back(id);
        namePool.emplace(id, NameComponent{.name = std::string{name}});
        transformPool.emplace(id, TransformComponent{});
        return id;
    }

    bool Scene::destroyEntity(EntityId entity) noexcept {
        if (!isAlive(entity)) {
            return false;
        }

        namePool.remove(entity);
        transformPool.remove(entity);
        meshPool.remove(entity);
        spritePool.remove(entity);
        cameraPool.remove(entity);
        lightPool.remove(entity);

        for (TransformComponent& transform : transformPool.data()) {
            if (transform.parent == entity) {
                transform.parent = {};
            }
        }

        EntitySlot& slot = slots[entity.index];
        slot.alive       = false;
        slot.uid         = 0u;
        slot.generation  = advanceGeneration(slot.generation);
        freeIndices.push_back(entity.index);

        const auto it = std::find(aliveOrder.begin(), aliveOrder.end(), entity);
        if (it != aliveOrder.end()) {
            aliveOrder.erase(it);
        }
        return true;
    }

    bool Scene::isAlive(EntityId entity) const noexcept {
        if (!entity.isValid() || entity.index >= slots.size()) {
            return false;
        }
        const EntitySlot& slot = slots[entity.index];
        return slot.alive && slot.generation == entity.generation;
    }

    uint64_t Scene::entityUid(EntityId entity) const noexcept {
        if (!isAlive(entity)) {
            return 0u;
        }
        return slots[entity.index].uid;
    }

    EntityId Scene::findEntityByUid(uint64_t uid) const noexcept {
        if (uid == 0u) {
            return {};
        }
        for (const EntityId id : aliveOrder) {
            if (isAlive(id) && slots[id.index].uid == uid) {
                return id;
            }
        }
        return {};
    }

    EntityId Scene::findEntityByName(std::string_view name) const noexcept {
        for (const EntityId id : aliveOrder) {
            const NameComponent* comp = namePool.get(id);
            if (comp != nullptr && comp->name == name) {
                return id;
            }
        }
        return {};
    }

    size_t Scene::entityCount() const noexcept {
        return aliveOrder.size();
    }

    std::span<const EntityId> Scene::entities() const noexcept {
        return aliveOrder;
    }

    void Scene::clear() noexcept {
        namePool.clear();
        transformPool.clear();
        meshPool.clear();
        spritePool.clear();
        cameraPool.clear();
        lightPool.clear();
        behavior.clear();
        aliveOrder.clear();
        freeIndices.clear();

        for (size_t i = slots.size(); i > 0u; --i) {
            EntitySlot& slot = slots[i - 1u];
            if (slot.alive) {
                slot.alive      = false;
                slot.uid        = 0u;
                slot.generation = advanceGeneration(slot.generation);
            }
            freeIndices.push_back(static_cast<uint32_t>(i - 1u));
        }

        nextUid = 1u;
    }

    void Scene::swap(Scene& other) noexcept {
        slots.swap(other.slots);
        freeIndices.swap(other.freeIndices);
        aliveOrder.swap(other.aliveOrder);
        std::swap(nextUid, other.nextUid);
        namePool.swap(other.namePool);
        transformPool.swap(other.transformPool);
        meshPool.swap(other.meshPool);
        spritePool.swap(other.spritePool);
        cameraPool.swap(other.cameraPool);
        lightPool.swap(other.lightPool);
        behavior.swap(other.behavior);
    }

    bool Scene::setParent(EntityId child, EntityId parent) noexcept {
        if (!isAlive(child)) {
            return false;
        }
        TransformComponent* childTransform = transformPool.get(child);
        if (childTransform == nullptr) {
            return false;
        }

        if (!parent.isValid()) {
            childTransform->parent = {};
            return true;
        }
        if (!isAlive(parent) || child == parent) {
            return false;
        }

        EntityId current = parent;
        uint32_t depth   = 0u;
        while (depth < maxParentCycleCheckDepth && current.isValid()) {
            if (current == child) {
                return false;
            }
            if (!isAlive(current)) {
                break;
            }
            const TransformComponent* currentTransform = transformPool.get(current);
            if (currentTransform == nullptr) {
                break;
            }
            current = currentTransform->parent;
            ++depth;
        }
        if (depth >= maxParentCycleCheckDepth && current.isValid()) {
            return false;
        }

        childTransform->parent = parent;
        return true;
    }

    aru::math::Mat4 Scene::worldMatrix(EntityId entity) const noexcept {
        if (!isAlive(entity)) {
            return aru::math::Mat4::identity();
        }

        aru::math::Mat4 world   = aru::math::Mat4::identity();
        EntityId        current = entity;
        for (uint32_t depth = 0u; depth < maxWorldMatrixDepth && current.isValid(); ++depth) {
            if (!isAlive(current)) {
                break;
            }
            const TransformComponent* transform = transformPool.get(current);
            if (transform == nullptr) {
                break;
            }
            world   = transform->localMatrix() * world;
            current = transform->parent;
        }
        return world;
    }

    aru::math::Vec3 Scene::worldPosition(EntityId entity) const noexcept {
        const aru::math::Mat4 world = worldMatrix(entity);
        return {world[3].x, world[3].y, world[3].z};
    }

    ComponentPool<NameComponent>& Scene::names() noexcept {
        return namePool;
    }

    const ComponentPool<NameComponent>& Scene::names() const noexcept {
        return namePool;
    }

    ComponentPool<TransformComponent>& Scene::transforms() noexcept {
        return transformPool;
    }

    const ComponentPool<TransformComponent>& Scene::transforms() const noexcept {
        return transformPool;
    }

    ComponentPool<MeshRendererComponent>& Scene::meshRenderers() noexcept {
        return meshPool;
    }

    const ComponentPool<MeshRendererComponent>& Scene::meshRenderers() const noexcept {
        return meshPool;
    }

    ComponentPool<SpriteRendererComponent>& Scene::spriteRenderers() noexcept {
        return spritePool;
    }

    const ComponentPool<SpriteRendererComponent>& Scene::spriteRenderers() const noexcept {
        return spritePool;
    }

    ComponentPool<CameraComponent>& Scene::cameras() noexcept {
        return cameraPool;
    }

    const ComponentPool<CameraComponent>& Scene::cameras() const noexcept {
        return cameraPool;
    }

    ComponentPool<LightComponent>& Scene::lights() noexcept {
        return lightPool;
    }

    const ComponentPool<LightComponent>& Scene::lights() const noexcept {
        return lightPool;
    }

    bool Scene::setName(EntityId entity, std::string_view name) {
        if (!isAlive(entity)) {
            return false;
        }
        return namePool.emplace(entity, NameComponent{.name = std::string{name}}) != nullptr;
    }

    bool Scene::addMeshRenderer(EntityId entity, const MeshRendererComponent& component) {
        if (!isAlive(entity)) {
            return false;
        }
        return meshPool.emplace(entity, component) != nullptr;
    }

    bool Scene::addSpriteRenderer(EntityId entity, const SpriteRendererComponent& component) {
        if (!isAlive(entity)) {
            return false;
        }
        return spritePool.emplace(entity, component) != nullptr;
    }

    bool Scene::addCamera(EntityId entity, const CameraComponent& component) {
        if (!isAlive(entity)) {
            return false;
        }
        return cameraPool.emplace(entity, component) != nullptr;
    }

    bool Scene::addLight(EntityId entity, const LightComponent& component) {
        if (!isAlive(entity)) {
            return false;
        }
        return lightPool.emplace(entity, component) != nullptr;
    }

    BehaviorGraph& Scene::behaviorGraph() noexcept {
        return behavior;
    }

    const BehaviorGraph& Scene::behaviorGraph() const noexcept {
        return behavior;
    }

    void seedDefaultShowcaseScene(Scene& scene) {
        scene.clear();

        const EntityId pyramid = scene.createEntity("Pyramid3D");
        if (TransformComponent* tr = scene.transforms().get(pyramid)) {
            tr->position = {0.0f, 0.4f, 0.0f};
        }
        scene.addMeshRenderer(pyramid, MeshRendererComponent{
            .meshKind  = PrimitiveMeshKind::Pyramid,
            .color     = {1.0f, 1.0f, 1.0f, 1.0f},
            .rimColor  = {0.45f, 0.75f, 1.0f, 0.50f},
            .rimPower  = 3.0f,
            .visible   = true,
            .spinSpeed = 0.75f
        });

        const EntityId pedestal = scene.createEntity("PedestalCube");
        if (TransformComponent* tr = scene.transforms().get(pedestal)) {
            tr->position = {0.0f, 0.2f, 0.0f};
            tr->scale    = {1.8f, 0.4f, 1.8f};
        }
        scene.addMeshRenderer(pedestal, MeshRendererComponent{
            .meshKind  = PrimitiveMeshKind::Cube,
            .color     = {0.85f, 0.90f, 1.0f, 1.0f},
            .rimColor  = {0.35f, 0.52f, 0.85f, 0.28f},
            .rimPower  = 2.5f,
            .visible   = true,
            .spinSpeed = 0.0f
        });

        const EntityId sphere = scene.createEntity("OrbitSphere");
        if (TransformComponent* tr = scene.transforms().get(sphere)) {
            tr->position = {1.55f, 1.05f, 0.0f};
        }
        scene.addMeshRenderer(sphere, MeshRendererComponent{
            .meshKind  = PrimitiveMeshKind::Sphere,
            .color     = {1.0f, 0.86f, 0.55f, 1.0f},
            .rimColor  = {1.0f, 0.72f, 0.30f, 0.55f},
            .rimPower  = 3.2f,
            .visible   = true,
            .spinSpeed = 0.9f
        });

        const EntityId camera = scene.createEntity("MainCamera");
        if (TransformComponent* tr = scene.transforms().get(camera)) {
            tr->position = {0.0f, 2.5f, 5.5f};
        }
        scene.addCamera(camera, CameraComponent{});

        const EntityId sunLight = scene.createEntity("SunLight");
        if (TransformComponent* tr = scene.transforms().get(sunLight)) {
            tr->position = {0.0f, 5.0f, 0.0f};
        }
        scene.addLight(sunLight, LightComponent{});

        const EntityId heroSprite = scene.createEntity("HeroSprite");
        if (TransformComponent* tr = scene.transforms().get(heroSprite)) {
            tr->position = {0.0f, 0.0f, 0.0f};
        }
        scene.addSpriteRenderer(heroSprite, SpriteRendererComponent{
            .size           = {160.0f, 160.0f},
            .origin         = {0.5f, 0.5f},
            .color          = {1.0f, 1.0f, 1.0f, 1.0f},
            .sortLayer      = 2.0f,
            .useIconTexture = true,
            .visible        = true
        });

        BehaviorGraph& graph       = scene.behaviorGraph();
        const uint32_t nTick       = graph.addNode(BehaviorNode{
            .kind           = BehaviorNodeKind::OnTick,
            .editorPosition = {20.0f, 12.0f}
        });
        const uint32_t nRotPyr     = graph.addNode(BehaviorNode{
            .kind            = BehaviorNodeKind::RotateEntity,
            .targetEntityUid = scene.entityUid(pyramid),
            .vecParam        = {0.0f, 1.0f, 0.0f},
            .scalarA         = 0.85f,
            .editorPosition  = {220.0f, 12.0f}
        });
        const uint32_t nOrbitSph   = graph.addNode(BehaviorNode{
            .kind            = BehaviorNodeKind::OrbitAround,
            .targetEntityUid = scene.entityUid(sphere),
            .vecParam        = {0.0f, 1.05f, 0.0f},
            .scalarA         = 1.55f,
            .scalarB         = 0.90f,
            .editorPosition  = {220.0f, 94.0f}
        });
        const uint32_t nKeyW       = graph.addNode(BehaviorNode{
            .kind           = BehaviorNodeKind::OnKeyHeld,
            .key            = aru::windowing::KeyCode::W,
            .editorPosition = {440.0f, 12.0f}
        });
        const uint32_t nMovePyr    = graph.addNode(BehaviorNode{
            .kind            = BehaviorNodeKind::MoveEntity,
            .targetEntityUid = scene.entityUid(pyramid),
            .vecParam        = {0.0f, 0.0f, -1.0f},
            .scalarA         = 2.0f,
            .editorPosition  = {640.0f, 12.0f}
        });
        const uint32_t nKeySpace   = graph.addNode(BehaviorNode{
            .kind           = BehaviorNodeKind::OnKeyPressed,
            .key            = aru::windowing::KeyCode::Space,
            .editorPosition = {440.0f, 94.0f}
        });
        const uint32_t nToggleSph  = graph.addNode(BehaviorNode{
            .kind            = BehaviorNodeKind::ToggleVisible,
            .targetEntityUid = scene.entityUid(sphere),
            .editorPosition  = {640.0f, 94.0f}
        });

        static_cast<void>(graph.connect(nTick, nRotPyr));
        static_cast<void>(graph.connect(nTick, nOrbitSph));
        static_cast<void>(graph.connect(nKeyW, nMovePyr));
        static_cast<void>(graph.connect(nKeySpace, nToggleSph));
    }
}