module;
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

export module aru.engine:Scene;

import aru.core;
import :Behavior;
import :Components;

export namespace aru::engine {
    struct EntityTag {};
    using EntityId = aru::base::GenerationalHandle<EntityTag>;

    template <typename T>
    class ComponentPool {
        std::vector<uint32_t> sparse{};
        std::vector<EntityId> dense_entities{};
        std::vector<T>        dense_data{};

        public:
        ComponentPool() = default;

        T* emplace(EntityId entity, T value) {
            if (!entity.isValid()) {
                return nullptr;
            }
            if (entity.index >= sparse.size()) {
                sparse.resize(static_cast<size_t>(entity.index) + 1u, aru::base::invalid_index);
            }

            const auto existing_idx = sparse[entity.index];
            if (existing_idx != aru::base::invalid_index) {
                if (existing_idx < dense_entities.size() && dense_entities[existing_idx] == entity) {
                    dense_data[existing_idx] = std::move(value);
                    return &dense_data[existing_idx];
                }
                return nullptr;
            }

            const auto dense_idx = static_cast<uint32_t>(dense_entities.size());
            dense_entities.push_back(entity);
            dense_data.push_back(std::move(value));
            sparse[entity.index] = dense_idx;
            return &dense_data[dense_idx];
        }

        [[nodiscard]] bool has(EntityId entity) const noexcept {
            if (!entity.isValid() || entity.index >= sparse.size()) {
                return false;
            }
            const auto dense_idx = sparse[entity.index];
            return dense_idx != aru::base::invalid_index && dense_idx < dense_entities.size() && dense_entities[dense_idx] == entity;
        }

        [[nodiscard]] T* get(EntityId entity) noexcept {
            if (!has(entity)) {
                return nullptr;
            }
            return &dense_data[sparse[entity.index]];
        }

        [[nodiscard]] const T* get(EntityId entity) const noexcept {
            if (!has(entity)) {
                return nullptr;
            }
            return &dense_data[sparse[entity.index]];
        }

        bool remove(EntityId entity) noexcept {
            if (!has(entity)) {
                return false;
            }

            const auto dense_idx = sparse[entity.index];
            const auto last_idx  = static_cast<uint32_t>(dense_entities.size() - 1u);
            if (dense_idx != last_idx) {
                const auto moved_entity   = dense_entities[last_idx];
                dense_entities[dense_idx] = moved_entity;
                dense_data[dense_idx]     = std::move(dense_data[last_idx]);
                sparse[moved_entity.index] = dense_idx;
            }

            dense_entities.pop_back();
            dense_data.pop_back();
            sparse[entity.index] = aru::base::invalid_index;
            return true;
        }

        void clear() noexcept {
            sparse.clear();
            dense_entities.clear();
            dense_data.clear();
        }

        void swap(ComponentPool& other) noexcept {
            sparse.swap(other.sparse);
            dense_entities.swap(other.dense_entities);
            dense_data.swap(other.dense_data);
        }

        [[nodiscard]] size_t                    size() const noexcept { return dense_data.size(); }
        [[nodiscard]] bool                      empty() const noexcept { return dense_data.empty(); }
        [[nodiscard]] std::span<const EntityId> entities() const noexcept { return dense_entities; }
        [[nodiscard]] std::span<T>              data() noexcept { return dense_data; }
        [[nodiscard]] std::span<const T>        data() const noexcept { return dense_data; }
    };

    struct NameComponent {
        std::string name{};
    };

    struct TransformComponent {
        aru::math::Vec3 position{0.0f, 0.0f, 0.0f};
        aru::math::Vec3 rotation_euler{0.0f, 0.0f, 0.0f};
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
        PrimitiveMeshKind mesh_kind{PrimitiveMeshKind::Cube};
        aru::math::Vec4   color{1.0f, 1.0f, 1.0f, 1.0f};
        aru::math::Vec4   rim_color{0.40f, 0.72f, 1.0f, 0.45f};
        float             rim_power{3.0f};
        bool              visible{true};
        float             spin_speed{0.0f};
    };

    struct SpriteRendererComponent {
        aru::math::Vec2 size{128.0f, 128.0f};
        aru::math::Vec2 origin{0.5f, 0.5f};
        aru::math::Vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
        float           sort_layer{0.0f};
        bool            use_icon_texture{false};
        bool            visible{true};
    };

    struct CameraComponent {
        float fov_y_radians{0.78539816f};
        float near_plane{0.1f};
        float far_plane{200.0f};
        bool  primary{true};
    };

    struct LightComponent {
        aru::math::Vec3 direction{-0.45f, -0.82f, -0.35f};
        float           intensity{1.15f};
        aru::math::Vec4 sky_color{0.34f, 0.44f, 0.62f, 1.0f};
        aru::math::Vec4 ground_color{0.11f, 0.10f, 0.14f, 1.0f};
        bool            enabled{true};
    };

    class Scene {
        struct EntitySlot {
            uint32_t generation{1u};
            bool     alive{false};
            uint64_t uid{0u};
        };

        struct ErasedComponentPool {
            void* ptr{nullptr};
            void  (*remove_fn)(void*, EntityId) noexcept{nullptr};
            void  (*clear_fn)(void*) noexcept{nullptr};
            void  (*destroy_fn)(void*) noexcept{nullptr};

            ErasedComponentPool() = default;
            ErasedComponentPool(
                void* in_ptr,
                void  (*in_remove_fn)(void*, EntityId) noexcept,
                void  (*in_clear_fn)(void*) noexcept,
                void  (*in_destroy_fn)(void*) noexcept
            ) noexcept
                : ptr(in_ptr)
                , remove_fn(in_remove_fn)
                , clear_fn(in_clear_fn)
                , destroy_fn(in_destroy_fn) {}

            ErasedComponentPool(const ErasedComponentPool&)            = delete;
            ErasedComponentPool& operator=(const ErasedComponentPool&) = delete;

            ErasedComponentPool(ErasedComponentPool&& other) noexcept
                : ptr(std::exchange(other.ptr, nullptr))
                , remove_fn(std::exchange(other.remove_fn, nullptr))
                , clear_fn(std::exchange(other.clear_fn, nullptr))
                , destroy_fn(std::exchange(other.destroy_fn, nullptr)) {}

            ErasedComponentPool& operator=(ErasedComponentPool&& other) noexcept {
                if (this != &other) {
                    reset();
                    ptr        = std::exchange(other.ptr, nullptr);
                    remove_fn  = std::exchange(other.remove_fn, nullptr);
                    clear_fn   = std::exchange(other.clear_fn, nullptr);
                    destroy_fn = std::exchange(other.destroy_fn, nullptr);
                }
                return *this;
            }

            ~ErasedComponentPool() noexcept {
                reset();
            }

            void reset() noexcept {
                if (ptr != nullptr && destroy_fn != nullptr) {
                    destroy_fn(ptr);
                }
                ptr        = nullptr;
                remove_fn  = nullptr;
                clear_fn   = nullptr;
                destroy_fn = nullptr;
            }
        };

        [[nodiscard]] static uint32_t nextCustomComponentTypeId() noexcept;

        template <typename T>
        [[nodiscard]] static uint32_t customComponentTypeId() noexcept {
            static const auto id = nextCustomComponentTypeId();
            return id;
        }

        template <typename T, typename... Rest>
        [[nodiscard]] static constexpr bool allTypesDistinctImpl() noexcept {
            if constexpr (sizeof...(Rest) == 0u) {
                return true;
            }
            else {
                return ((!std::same_as<T, Rest>) && ...) && allTypesDistinctImpl<Rest...>();
            }
        }

        std::vector<EntitySlot>                slots{};
        std::vector<uint32_t>                  free_indices{};
        std::vector<EntityId>                  alive_order{};
        uint64_t                               next_uid{1u};
        ComponentPool<NameComponent>           name_pool{};
        ComponentPool<TransformComponent>      transform_pool{};
        ComponentPool<MeshRendererComponent>   mesh_pool{};
        ComponentPool<SpriteRendererComponent> sprite_pool{};
        ComponentPool<CameraComponent>         camera_pool{};
        ComponentPool<LightComponent>          light_pool{};
        std::vector<ErasedComponentPool>       custom_pools{};
        BehaviorGraph                          behavior{};
        SceneEnvironment                       scene_environment{};

        public:
        Scene()                            = default;
        Scene(const Scene&)                = delete;
        Scene& operator=(const Scene&)     = delete;
        Scene(Scene&&) noexcept            = default;
        Scene& operator=(Scene&&) noexcept = default;
        ~Scene() noexcept                  = default;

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

        [[nodiscard]] size_t customPoolCount() const noexcept;

        template <typename T>
        [[nodiscard]] ComponentPool<T>& pool() {
            static_assert(!std::is_reference_v<T> && !std::is_const_v<T> && !std::is_volatile_v<T>, "Component type must be a plain unqualified type.");
            if constexpr (std::same_as<T, NameComponent>) {
                return name_pool;
            }
            else if constexpr (std::same_as<T, TransformComponent>) {
                return transform_pool;
            }
            else if constexpr (std::same_as<T, MeshRendererComponent>) {
                return mesh_pool;
            }
            else if constexpr (std::same_as<T, SpriteRendererComponent>) {
                return sprite_pool;
            }
            else if constexpr (std::same_as<T, CameraComponent>) {
                return camera_pool;
            }
            else if constexpr (std::same_as<T, LightComponent>) {
                return light_pool;
            }
            else {
                const auto id = customComponentTypeId<T>();
                if (id >= custom_pools.size()) {
                    custom_pools.resize(static_cast<size_t>(id) + 1u);
                }
                auto& entry = custom_pools[id];
                if (entry.ptr == nullptr) {
                    entry = ErasedComponentPool{
                        new ComponentPool<T>{},
                        [](void* pool_ptr, EntityId entity) noexcept {
                            static_cast<ComponentPool<T>*>(pool_ptr)->remove(entity);
                        },
                        [](void* pool_ptr) noexcept {
                            static_cast<ComponentPool<T>*>(pool_ptr)->clear();
                        },
                        [](void* pool_ptr) noexcept {
                            delete static_cast<ComponentPool<T>*>(pool_ptr);
                        }
                    };
                }
                return *static_cast<ComponentPool<T>*>(entry.ptr);
            }
        }

        template <typename T>
        [[nodiscard]] ComponentPool<T>* tryPool() noexcept {
            static_assert(!std::is_reference_v<T> && !std::is_const_v<T> && !std::is_volatile_v<T>, "Component type must be a plain unqualified type.");
            if constexpr (std::same_as<T, NameComponent>) {
                return &name_pool;
            }
            else if constexpr (std::same_as<T, TransformComponent>) {
                return &transform_pool;
            }
            else if constexpr (std::same_as<T, MeshRendererComponent>) {
                return &mesh_pool;
            }
            else if constexpr (std::same_as<T, SpriteRendererComponent>) {
                return &sprite_pool;
            }
            else if constexpr (std::same_as<T, CameraComponent>) {
                return &camera_pool;
            }
            else if constexpr (std::same_as<T, LightComponent>) {
                return &light_pool;
            }
            else {
                const auto id = customComponentTypeId<T>();
                if (id >= custom_pools.size() || custom_pools[id].ptr == nullptr) {
                    return nullptr;
                }
                return static_cast<ComponentPool<T>*>(custom_pools[id].ptr);
            }
        }

        template <typename T>
        [[nodiscard]] const ComponentPool<T>* tryPool() const noexcept {
            static_assert(!std::is_reference_v<T> && !std::is_const_v<T> && !std::is_volatile_v<T>, "Component type must be a plain unqualified type.");
            if constexpr (std::same_as<T, NameComponent>) {
                return &name_pool;
            }
            else if constexpr (std::same_as<T, TransformComponent>) {
                return &transform_pool;
            }
            else if constexpr (std::same_as<T, MeshRendererComponent>) {
                return &mesh_pool;
            }
            else if constexpr (std::same_as<T, SpriteRendererComponent>) {
                return &sprite_pool;
            }
            else if constexpr (std::same_as<T, CameraComponent>) {
                return &camera_pool;
            }
            else if constexpr (std::same_as<T, LightComponent>) {
                return &light_pool;
            }
            else {
                const auto id = customComponentTypeId<T>();
                if (id >= custom_pools.size() || custom_pools[id].ptr == nullptr) {
                    return nullptr;
                }
                return static_cast<const ComponentPool<T>*>(custom_pools[id].ptr);
            }
        }

        template <typename T>
        T* emplace(EntityId entity, T value) {
            if (!isAlive(entity)) {
                return nullptr;
            }
            return pool<T>().emplace(entity, std::move(value));
        }

        template <typename T, typename... Args>
            requires (sizeof...(Args) != 1u || !(std::same_as<std::remove_cvref_t<Args>, T> && ...))
        T* emplace(EntityId entity, Args&&... args) {
            if (!isAlive(entity)) {
                return nullptr;
            }
            return pool<T>().emplace(entity, T{std::forward<Args>(args)...});
        }

        template <typename T>
        [[nodiscard]] bool has(EntityId entity) const noexcept {
            if (!isAlive(entity)) {
                return false;
            }
            const auto* target_pool = tryPool<T>();
            return target_pool != nullptr && target_pool->has(entity);
        }

        template <typename T>
        [[nodiscard]] T* get(EntityId entity) noexcept {
            if (!isAlive(entity)) {
                return nullptr;
            }
            auto* target_pool = tryPool<T>();
            return (target_pool != nullptr) ? target_pool->get(entity) : nullptr;
        }

        template <typename T>
        [[nodiscard]] const T* get(EntityId entity) const noexcept {
            if (!isAlive(entity)) {
                return nullptr;
            }
            const auto* target_pool = tryPool<T>();
            return (target_pool != nullptr) ? target_pool->get(entity) : nullptr;
        }

        template <typename T>
        bool remove(EntityId entity) noexcept {
            if (!isAlive(entity)) {
                return false;
            }
            auto* target_pool = tryPool<T>();
            return target_pool != nullptr && target_pool->remove(entity);
        }

        template <typename... Ts, typename Func>
        void forEach(Func&& fn) {
            static_assert(sizeof...(Ts) >= 1u, "forEach requires at least one component type.");
            static_assert(allTypesDistinctImpl<Ts...>(), "forEach component types must be distinct.");

            const auto pools     = std::tuple<ComponentPool<Ts>*...>{tryPool<Ts>()...};
            const auto all_valid = std::apply([](const auto*... ptrs) noexcept {
                return ((ptrs != nullptr) && ...);
            }, pools);
            if (!all_valid) {
                return;
            }

            auto driver_entities = std::span<const EntityId>{};
            auto min_size        = std::numeric_limits<size_t>::max();
            std::apply([&](const auto*... ptrs) noexcept {
                const auto consider = [&](const auto* p) noexcept {
                    if (p->size() < min_size) {
                        min_size        = p->size();
                        driver_entities = p->entities();
                    }
                };
                (consider(ptrs), ...);
            }, pools);

            if (driver_entities.empty()) {
                return;
            }

            for (const auto entity : driver_entities) {
                const auto has_all = std::apply([entity](const auto*... ptrs) noexcept {
                    return (ptrs->has(entity) && ...);
                }, pools);
                if (!has_all) {
                    continue;
                }
                std::apply([&](auto*... ptrs) {
                    fn(entity, *ptrs->get(entity)...);
                }, pools);
            }
        }

        template <typename... Ts, typename Func>
        void forEach(Func&& fn) const {
            static_assert(sizeof...(Ts) >= 1u, "forEach requires at least one component type.");
            static_assert(allTypesDistinctImpl<Ts...>(), "forEach component types must be distinct.");

            const auto pools     = std::tuple<const ComponentPool<Ts>*...>{tryPool<Ts>()...};
            const auto all_valid = std::apply([](const auto*... ptrs) noexcept {
                return ((ptrs != nullptr) && ...);
            }, pools);
            if (!all_valid) {
                return;
            }

            auto driver_entities = std::span<const EntityId>{};
            auto min_size        = std::numeric_limits<size_t>::max();
            std::apply([&](const auto*... ptrs) noexcept {
                const auto consider = [&](const auto* p) noexcept {
                    if (p->size() < min_size) {
                        min_size        = p->size();
                        driver_entities = p->entities();
                    }
                };
                (consider(ptrs), ...);
            }, pools);

            if (driver_entities.empty()) {
                return;
            }

            for (const auto entity : driver_entities) {
                const auto has_all = std::apply([entity](const auto*... ptrs) noexcept {
                    return (ptrs->has(entity) && ...);
                }, pools);
                if (!has_all) {
                    continue;
                }
                std::apply([&](const auto*... ptrs) {
                    fn(entity, *ptrs->get(entity)...);
                }, pools);
            }
        }

        template <typename... Ts>
        [[nodiscard]] size_t count() const noexcept {
            static_assert(sizeof...(Ts) >= 1u, "count requires at least one component type.");
            static_assert(allTypesDistinctImpl<Ts...>(), "count component types must be distinct.");

            const auto pools     = std::tuple<const ComponentPool<Ts>*...>{tryPool<Ts>()...};
            const auto all_valid = std::apply([](const auto*... ptrs) noexcept {
                return ((ptrs != nullptr) && ...);
            }, pools);
            if (!all_valid) {
                return 0u;
            }

            auto driver_entities = std::span<const EntityId>{};
            auto min_size        = std::numeric_limits<size_t>::max();
            std::apply([&](const auto*... ptrs) noexcept {
                const auto consider = [&](const auto* p) noexcept {
                    if (p->size() < min_size) {
                        min_size        = p->size();
                        driver_entities = p->entities();
                    }
                };
                (consider(ptrs), ...);
            }, pools);

            if (driver_entities.empty()) {
                return 0u;
            }

            auto matched = size_t{0u};
            for (const auto entity : driver_entities) {
                const auto has_all = std::apply([entity](const auto*... ptrs) noexcept {
                    return (ptrs->has(entity) && ...);
                }, pools);
                if (has_all) {
                    ++matched;
                }
            }
            return matched;
        }

        [[nodiscard]] BehaviorGraph&          behaviorGraph() noexcept;
        [[nodiscard]] const BehaviorGraph&    behaviorGraph() const noexcept;
        [[nodiscard]] SceneEnvironment&       environment() noexcept;
        [[nodiscard]] const SceneEnvironment& environment() const noexcept;
    };

    uint32_t evaluateBehaviorStep(
        Scene&                    scene,
        const BehaviorInputState& input,
        float                     fixed_delta_seconds,
        float                     elapsed_seconds,
        bool                      just_entered_play
    ) noexcept;

    uint32_t evaluateBehaviorStep(
        Scene&                      scene,
        const BehaviorInputState&   input,
        float                       fixed_delta_seconds,
        float                       elapsed_seconds,
        bool                        just_entered_play,
        const BehaviorRuntimeHooks* hooks
    ) noexcept;

    [[nodiscard]] size_t countDanglingBehaviorTargets(const Scene& scene) noexcept;
    size_t               clearDanglingBehaviorTargets(Scene& scene) noexcept;

    void seedDefaultShowcaseScene(Scene& scene);
}
