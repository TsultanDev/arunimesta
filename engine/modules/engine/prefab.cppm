module;
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

export module aru.engine:Prefab;

import aru.core;
import :Scene;

export namespace aru::engine {
    struct Prefab {
        std::string name{};
        std::string source_arucsn{};

        [[nodiscard]] bool empty() const noexcept {
            return source_arucsn.empty();
        }
    };

    struct PrefabInstantiateDesc {
        aru::math::Vec3  position_offset{0.0f, 0.0f, 0.0f};
        aru::math::Vec3  rotation_offset{0.0f, 0.0f, 0.0f};
        aru::math::Vec3  scale_multiplier{1.0f, 1.0f, 1.0f};
        EntityId         parent_entity{};
        std::string_view name_prefix{};
        bool             include_behavior{true};
    };

    struct PrefabInstance {
        EntityId              root_entity{};
        std::vector<EntityId> spawned_entities{};
        std::vector<uint32_t> spawned_behavior_nodes{};

        [[nodiscard]] bool isValid() const noexcept {
            return root_entity.isValid() && !spawned_entities.empty();
        }
    };

    [[nodiscard]] aru::base::Result<Prefab>         makePrefabFromText(std::string_view arucsn_text, std::string_view fallback_name = "Prefab");
    [[nodiscard]] aru::base::Result<Prefab>         loadPrefabFile(std::string_view file_path);
    [[nodiscard]] aru::base::Result<void>           savePrefabFile(const Prefab& prefab, std::string_view file_path);
    [[nodiscard]] aru::base::Result<Prefab>         captureSubtreeAsPrefab(const Scene& source_scene, EntityId root_entity, std::string_view prefab_name = {});
    [[nodiscard]] aru::base::Result<PrefabInstance> instantiatePrefab(Scene& target_scene, const Prefab& prefab, const PrefabInstantiateDesc& desc = {});
}
