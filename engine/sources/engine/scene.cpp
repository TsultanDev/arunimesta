module;
#include <algorithm>
#include <atomic>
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
import :Components;
import :Scene;

namespace {
    inline constexpr auto max_parent_cycle_check_depth = uint32_t{64u};
    inline constexpr auto max_world_matrix_depth       = uint32_t{64u};

    [[nodiscard]] constexpr uint32_t advanceGeneration(uint32_t current) noexcept {
        ++current;
        return (current == aru::base::invalid_generation) ? 1u : current;
    }
}

namespace aru::engine {
    uint32_t Scene::nextCustomComponentTypeId() noexcept {
        static auto counter = std::atomic<uint32_t>{0u};
        return counter.fetch_add(1u, std::memory_order_relaxed);
    }

    size_t Scene::customPoolCount() const noexcept {
        auto count = size_t{0u};
        for (const auto& entry : custom_pools) {
            if (entry.ptr != nullptr) {
                ++count;
            }
        }
        return count;
    }

    aru::math::Mat4 TransformComponent::localMatrix() const noexcept {
        const auto t = aru::math::Mat4::translate(position);
        const auto r = aru::math::Quat::fromEuler(rotation_euler.x, rotation_euler.y, rotation_euler.z).toMat4();
        const auto s = aru::math::Mat4::scale(scale);
        return t * r * s;
    }

    EntityId Scene::createEntity(std::string_view name) {
        return createEntityWithUid(0u, name);
    }

    EntityId Scene::createEntityWithUid(uint64_t uid, std::string_view name) {
        auto assigned_uid = uid;
        if (assigned_uid == 0u || findEntityByUid(assigned_uid).isValid()) {
            do {
                assigned_uid = next_uid;
                if (next_uid < std::numeric_limits<uint64_t>::max()) {
                    ++next_uid;
                }
                else {
                    next_uid = 1u;
                }
            } while (assigned_uid == 0u || findEntityByUid(assigned_uid).isValid());
        }
        else if (assigned_uid >= next_uid && assigned_uid < std::numeric_limits<uint64_t>::max()) {
            next_uid = assigned_uid + 1u;
        }

        auto index = aru::base::invalid_index;
        if (!free_indices.empty()) {
            index = free_indices.back();
            free_indices.pop_back();
            slots[index].alive = true;
            slots[index].uid   = assigned_uid;
        }
        else {
            index = static_cast<uint32_t>(slots.size());
            if (free_indices.capacity() < slots.size() + 1u) {
                free_indices.reserve(slots.size() + 1u);
            }
            slots.push_back(EntitySlot{
                .generation = 1u,
                .alive      = true,
                .uid        = assigned_uid
            });
        }

        const auto id = EntityId{
            .index      = index,
            .generation = slots[index].generation
        };
        alive_order.push_back(id);
        name_pool.emplace(id, NameComponent{.name = std::string{name}});
        transform_pool.emplace(id, TransformComponent{});
        return id;
    }

    bool Scene::destroyEntity(EntityId entity) noexcept {
        if (!isAlive(entity)) {
            return false;
        }

        name_pool.remove(entity);
        transform_pool.remove(entity);
        mesh_pool.remove(entity);
        sprite_pool.remove(entity);
        camera_pool.remove(entity);
        light_pool.remove(entity);
        for (auto& entry : custom_pools) {
            if (entry.ptr != nullptr && entry.remove_fn != nullptr) {
                entry.remove_fn(entry.ptr, entity);
            }
        }

        for (auto& transform : transform_pool.data()) {
            if (transform.parent == entity) {
                transform.parent = {};
            }
        }

        auto& slot      = slots[entity.index];
        slot.alive      = false;
        slot.uid        = 0u;
        slot.generation = advanceGeneration(slot.generation);
        free_indices.push_back(entity.index);

        const auto it = std::find(alive_order.begin(), alive_order.end(), entity);
        if (it != alive_order.end()) {
            alive_order.erase(it);
        }
        return true;
    }

    bool Scene::isAlive(EntityId entity) const noexcept {
        if (!entity.isValid() || entity.index >= slots.size()) {
            return false;
        }
        const auto& slot = slots[entity.index];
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
        for (const auto id : alive_order) {
            if (isAlive(id) && slots[id.index].uid == uid) {
                return id;
            }
        }
        return {};
    }

    EntityId Scene::findEntityByName(std::string_view name) const noexcept {
        for (const auto id : alive_order) {
            const auto* comp = name_pool.get(id);
            if (comp != nullptr && comp->name == name) {
                return id;
            }
        }
        return {};
    }

    size_t Scene::entityCount() const noexcept {
        return alive_order.size();
    }

    std::span<const EntityId> Scene::entities() const noexcept {
        return alive_order;
    }

    void Scene::clear() noexcept {
        name_pool.clear();
        transform_pool.clear();
        mesh_pool.clear();
        sprite_pool.clear();
        camera_pool.clear();
        light_pool.clear();
        custom_pools.clear();
        behavior.clear();
        scene_environment = SceneEnvironment{};
        alive_order.clear();
        free_indices.clear();

        for (auto i = slots.size(); i > 0u; --i) {
            auto& slot = slots[i - 1u];
            if (slot.alive) {
                slot.alive      = false;
                slot.uid        = 0u;
                slot.generation = advanceGeneration(slot.generation);
            }
            free_indices.push_back(static_cast<uint32_t>(i - 1u));
        }

        next_uid = 1u;
    }

    void Scene::swap(Scene& other) noexcept {
        slots.swap(other.slots);
        free_indices.swap(other.free_indices);
        alive_order.swap(other.alive_order);
        std::swap(next_uid, other.next_uid);
        name_pool.swap(other.name_pool);
        transform_pool.swap(other.transform_pool);
        mesh_pool.swap(other.mesh_pool);
        sprite_pool.swap(other.sprite_pool);
        camera_pool.swap(other.camera_pool);
        light_pool.swap(other.light_pool);
        custom_pools.swap(other.custom_pools);
        behavior.swap(other.behavior);
        std::swap(scene_environment, other.scene_environment);
    }

    SceneEnvironment& Scene::environment() noexcept {
        return scene_environment;
    }

    const SceneEnvironment& Scene::environment() const noexcept {
        return scene_environment;
    }

    bool Scene::setParent(EntityId child, EntityId parent) noexcept {
        if (!isAlive(child)) {
            return false;
        }
        auto* child_transform = transform_pool.get(child);
        if (child_transform == nullptr) {
            return false;
        }

        if (!parent.isValid()) {
            child_transform->parent = {};
            return true;
        }
        if (!isAlive(parent) || child == parent) {
            return false;
        }

        auto current = parent;
        auto depth   = uint32_t{0u};
        while (depth < max_parent_cycle_check_depth && current.isValid()) {
            if (current == child) {
                return false;
            }
            if (!isAlive(current)) {
                break;
            }
            const auto* current_transform = transform_pool.get(current);
            if (current_transform == nullptr) {
                break;
            }
            current = current_transform->parent;
            ++depth;
        }
        if (depth >= max_parent_cycle_check_depth && current.isValid()) {
            return false;
        }

        child_transform->parent = parent;
        return true;
    }

    aru::math::Mat4 Scene::worldMatrix(EntityId entity) const noexcept {
        if (!isAlive(entity)) {
            return aru::math::Mat4::identity();
        }

        auto world   = aru::math::Mat4::identity();
        auto current = entity;
        for (auto depth = uint32_t{0u}; depth < max_world_matrix_depth && current.isValid(); ++depth) {
            if (!isAlive(current)) {
                break;
            }
            const auto* transform = transform_pool.get(current);
            if (transform == nullptr) {
                break;
            }
            world   = transform->localMatrix() * world;
            current = transform->parent;
        }
        return world;
    }

    aru::math::Vec3 Scene::worldPosition(EntityId entity) const noexcept {
        const auto world = worldMatrix(entity);
        return {world[3].x, world[3].y, world[3].z};
    }

    ComponentPool<NameComponent>& Scene::names() noexcept {
        return name_pool;
    }

    const ComponentPool<NameComponent>& Scene::names() const noexcept {
        return name_pool;
    }

    ComponentPool<TransformComponent>& Scene::transforms() noexcept {
        return transform_pool;
    }

    const ComponentPool<TransformComponent>& Scene::transforms() const noexcept {
        return transform_pool;
    }

    ComponentPool<MeshRendererComponent>& Scene::meshRenderers() noexcept {
        return mesh_pool;
    }

    const ComponentPool<MeshRendererComponent>& Scene::meshRenderers() const noexcept {
        return mesh_pool;
    }

    ComponentPool<SpriteRendererComponent>& Scene::spriteRenderers() noexcept {
        return sprite_pool;
    }

    const ComponentPool<SpriteRendererComponent>& Scene::spriteRenderers() const noexcept {
        return sprite_pool;
    }

    ComponentPool<CameraComponent>& Scene::cameras() noexcept {
        return camera_pool;
    }

    const ComponentPool<CameraComponent>& Scene::cameras() const noexcept {
        return camera_pool;
    }

    ComponentPool<LightComponent>& Scene::lights() noexcept {
        return light_pool;
    }

    const ComponentPool<LightComponent>& Scene::lights() const noexcept {
        return light_pool;
    }

    bool Scene::setName(EntityId entity, std::string_view name) {
        if (!isAlive(entity)) {
            return false;
        }
        return name_pool.emplace(entity, NameComponent{.name = std::string{name}}) != nullptr;
    }

    bool Scene::addMeshRenderer(EntityId entity, const MeshRendererComponent& component) {
        if (!isAlive(entity)) {
            return false;
        }
        return mesh_pool.emplace(entity, component) != nullptr;
    }

    bool Scene::addSpriteRenderer(EntityId entity, const SpriteRendererComponent& component) {
        if (!isAlive(entity)) {
            return false;
        }
        return sprite_pool.emplace(entity, component) != nullptr;
    }

    bool Scene::addCamera(EntityId entity, const CameraComponent& component) {
        if (!isAlive(entity)) {
            return false;
        }
        return camera_pool.emplace(entity, component) != nullptr;
    }

    bool Scene::addLight(EntityId entity, const LightComponent& component) {
        if (!isAlive(entity)) {
            return false;
        }
        return light_pool.emplace(entity, component) != nullptr;
    }

    BehaviorGraph& Scene::behaviorGraph() noexcept {
        return behavior;
    }

    const BehaviorGraph& Scene::behaviorGraph() const noexcept {
        return behavior;
    }

    void seedDefaultShowcaseScene(Scene& scene) {
        scene.clear();

        const auto pyramid = scene.createEntity("Pyramid3D");
        if (auto* tr = scene.transforms().get(pyramid)) {
            tr->position = {0.0f, 0.4f, 0.0f};
        }
        scene.addMeshRenderer(pyramid, MeshRendererComponent{
            .mesh_kind  = PrimitiveMeshKind::Pyramid,
            .color      = {1.0f, 1.0f, 1.0f, 1.0f},
            .rim_color  = {0.45f, 0.75f, 1.0f, 0.50f},
            .rim_power  = 3.0f,
            .visible    = true,
            .spin_speed = 0.75f
        });

        const auto pedestal = scene.createEntity("PedestalCube");
        if (auto* tr = scene.transforms().get(pedestal)) {
            tr->position = {0.0f, 0.2f, 0.0f};
            tr->scale    = {1.8f, 0.4f, 1.8f};
        }
        scene.addMeshRenderer(pedestal, MeshRendererComponent{
            .mesh_kind  = PrimitiveMeshKind::Cube,
            .color      = {0.85f, 0.90f, 1.0f, 1.0f},
            .rim_color  = {0.35f, 0.52f, 0.85f, 0.28f},
            .rim_power  = 2.5f,
            .visible    = true,
            .spin_speed = 0.0f
        });

        const auto sphere = scene.createEntity("OrbitSphere");
        if (auto* tr = scene.transforms().get(sphere)) {
            tr->position = {1.55f, 1.05f, 0.0f};
        }
        scene.addMeshRenderer(sphere, MeshRendererComponent{
            .mesh_kind  = PrimitiveMeshKind::Sphere,
            .color      = {1.0f, 0.86f, 0.55f, 1.0f},
            .rim_color  = {1.0f, 0.72f, 0.30f, 0.55f},
            .rim_power  = 3.2f,
            .visible    = true,
            .spin_speed = 0.9f
        });

        const auto camera = scene.createEntity("MainCamera");
        if (auto* tr = scene.transforms().get(camera)) {
            tr->position = {0.0f, 2.5f, 5.5f};
        }
        scene.addCamera(camera, CameraComponent{});

        const auto sun_light = scene.createEntity("SunLight");
        if (auto* tr = scene.transforms().get(sun_light)) {
            tr->position = {0.0f, 5.0f, 0.0f};
        }
        scene.addLight(sun_light, LightComponent{});

        const auto hero_sprite = scene.createEntity("HeroSprite");
        if (auto* tr = scene.transforms().get(hero_sprite)) {
            tr->position = {0.0f, 0.0f, 0.0f};
        }
        scene.addSpriteRenderer(hero_sprite, SpriteRendererComponent{
            .size             = {160.0f, 160.0f},
            .origin           = {0.5f, 0.5f},
            .color            = {1.0f, 1.0f, 1.0f, 1.0f},
            .sort_layer       = 2.0f,
            .use_icon_texture = true,
            .visible          = true
        });

        auto&      graph        = scene.behaviorGraph();
        const auto n_tick       = graph.addNode(BehaviorNode{
            .kind            = BehaviorNodeKind::OnTick,
            .editor_position = {20.0f, 12.0f}
        });
        const auto n_rot_pyr    = graph.addNode(BehaviorNode{
            .kind              = BehaviorNodeKind::RotateEntity,
            .target_entity_uid = scene.entityUid(pyramid),
            .vec_param         = {0.0f, 1.0f, 0.0f},
            .scalar_a          = 0.85f,
            .editor_position   = {220.0f, 12.0f}
        });
        const auto n_orbit_sph  = graph.addNode(BehaviorNode{
            .kind              = BehaviorNodeKind::OrbitAround,
            .target_entity_uid = scene.entityUid(sphere),
            .vec_param         = {0.0f, 1.05f, 0.0f},
            .scalar_a          = 1.55f,
            .scalar_b          = 0.90f,
            .editor_position   = {220.0f, 94.0f}
        });
        const auto n_key_w      = graph.addNode(BehaviorNode{
            .kind            = BehaviorNodeKind::OnKeyHeld,
            .key             = aru::windowing::KeyCode::W,
            .editor_position = {440.0f, 12.0f}
        });
        const auto n_move_pyr   = graph.addNode(BehaviorNode{
            .kind              = BehaviorNodeKind::MoveEntity,
            .target_entity_uid = scene.entityUid(pyramid),
            .vec_param         = {0.0f, 0.0f, -1.0f},
            .scalar_a          = 2.0f,
            .editor_position   = {640.0f, 12.0f}
        });
        const auto n_key_space  = graph.addNode(BehaviorNode{
            .kind            = BehaviorNodeKind::OnKeyPressed,
            .key             = aru::windowing::KeyCode::Space,
            .editor_position = {440.0f, 94.0f}
        });
        const auto n_toggle_sph = graph.addNode(BehaviorNode{
            .kind              = BehaviorNodeKind::ToggleVisible,
            .target_entity_uid = scene.entityUid(sphere),
            .editor_position   = {640.0f, 94.0f}
        });

        static_cast<void>(graph.connect(n_tick, n_rot_pyr));
        static_cast<void>(graph.connect(n_tick, n_orbit_sph));
        static_cast<void>(graph.connect(n_key_w, n_move_pyr));
        static_cast<void>(graph.connect(n_key_space, n_toggle_sph));
    }
}
