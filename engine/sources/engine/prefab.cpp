module;
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module aru.engine;

import aru.core;
import :Behavior;
import :Components;
import :Scene;
import :Collision;
import :Serializer;
import :Prefab;

namespace {
    [[nodiscard]] constexpr bool isFiniteVec3(const aru::math::Vec3& v) noexcept {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    }

    [[nodiscard]] uint64_t findMappedUid(
        const std::vector<std::pair<uint64_t, uint64_t>>& map,
        uint64_t                                          key
    ) noexcept {
        for (const auto& [src, dst] : map) {
            if (src == key) {
                return dst;
            }
        }
        return 0u;
    }

    [[nodiscard]] aru::engine::EntityId findMappedEntity(
        const std::vector<std::pair<uint64_t, aru::engine::EntityId>>& map,
        uint64_t                                                       key
    ) noexcept {
        for (const auto& [src, dst] : map) {
            if (src == key) {
                return dst;
            }
        }
        return {};
    }

    [[nodiscard]] uint32_t findMappedNodeId(
        const std::vector<std::pair<uint32_t, uint32_t>>& map,
        uint32_t                                          key
    ) noexcept {
        for (const auto& [src, dst] : map) {
            if (src == key) {
                return dst;
            }
        }
        return 0u;
    }

    [[nodiscard]] bool containsEntity(const std::vector<aru::engine::EntityId>& list, aru::engine::EntityId entity) noexcept {
        return std::find(list.begin(), list.end(), entity) != list.end();
    }

    [[nodiscard]] bool containsNodeId(const std::vector<uint32_t>& list, uint32_t node_id) noexcept {
        return std::find(list.begin(), list.end(), node_id) != list.end();
    }
}

namespace aru::engine {
    aru::base::Result<Prefab> makePrefabFromText(std::string_view arucsn_text, std::string_view fallback_name) {
        if (arucsn_text.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Prefab ARUCSN text is empty.");
        }

        auto temp_scene = Scene{};
        auto parsed_name = std::string{};
        const auto res   = deserializeSceneFromArucsn(arucsn_text, temp_scene, &parsed_name);
        if (!res.has_value()) {
            return std::unexpected(res.error());
        }
        if (temp_scene.entityCount() == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Prefab ARUCSN text contains no entities.");
        }

        auto final_name = !parsed_name.empty() ? std::move(parsed_name) : std::string{fallback_name};
        return Prefab{
            .name          = std::move(final_name),
            .source_arucsn = std::string{arucsn_text}
        };
    }

    aru::base::Result<Prefab> loadPrefabFile(std::string_view file_path) {
        if (file_path.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Prefab file path is empty.");
        }

        auto file = std::ifstream{std::string{file_path}, std::ios::binary};
        if (!file.is_open()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Failed to open prefab file.");
        }

        auto buffer = std::ostringstream{};
        buffer << file.rdbuf();
        if (!file.good() && !file.eof()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to read prefab file.");
        }

        return makePrefabFromText(buffer.str(), file_path);
    }

    aru::base::Result<void> savePrefabFile(const Prefab& prefab, std::string_view file_path) {
        if (prefab.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Cannot save an empty prefab.");
        }
        if (file_path.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Prefab destination path is empty.");
        }

        auto file = std::ofstream{std::string{file_path}, std::ios::binary | std::ios::trunc};
        if (!file.is_open()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to open prefab file for writing.");
        }
        file.write(prefab.source_arucsn.data(), static_cast<std::streamsize>(prefab.source_arucsn.size()));
        if (!file.good()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to write prefab file.");
        }
        return {};
    }

    aru::base::Result<Prefab> captureSubtreeAsPrefab(const Scene& source_scene, EntityId root_entity, std::string_view prefab_name) {
        if (!source_scene.isAlive(root_entity)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Root entity for prefab capture is not alive.");
        }

        // Collect root and all descendants via bounded BFS (max depth 64).
        auto collected = std::vector<EntityId>{root_entity};
        auto frontier  = std::vector<EntityId>{root_entity};
        const auto all_entities = source_scene.entities();

        for (auto depth = uint32_t{0u}; depth < 64u && !frontier.empty(); ++depth) {
            auto next_frontier = std::vector<EntityId>{};
            for (const auto e : all_entities) {
                const auto* tr = source_scene.transforms().get(e);
                if (tr != nullptr && containsEntity(frontier, tr->parent) && !containsEntity(collected, e)) {
                    collected.push_back(e);
                    next_frontier.push_back(e);
                }
            }
            frontier.swap(next_frontier);
        }

        auto temp_scene = Scene{};
        auto uid_map    = std::vector<std::pair<uint64_t, uint64_t>>{};
        auto ent_map    = std::vector<std::pair<uint64_t, EntityId>>{};
        uid_map.reserve(collected.size());
        ent_map.reserve(collected.size());

        auto next_uid = uint64_t{1u};
        for (const auto src_e : collected) {
            const auto src_uid   = source_scene.entityUid(src_e);
            const auto* src_name = source_scene.names().get(src_e);
            const auto dst_name  = (src_name != nullptr) ? std::string_view{src_name->name} : std::string_view{"Entity"};
            const auto dst_uid   = next_uid++;
            const auto dst_e     = temp_scene.createEntityWithUid(dst_uid, dst_name);

            uid_map.emplace_back(src_uid, dst_uid);
            ent_map.emplace_back(src_uid, dst_e);

            if (const auto* src_tr = source_scene.transforms().get(src_e)) {
                auto* dst_tr          = temp_scene.transforms().get(dst_e);
                dst_tr->position      = src_tr->position;
                dst_tr->rotation_euler = src_tr->rotation_euler;
                dst_tr->scale         = src_tr->scale;
                dst_tr->parent        = {};
            }
            if (const auto* src_mesh = source_scene.meshRenderers().get(src_e)) {
                static_cast<void>(temp_scene.addMeshRenderer(dst_e, *src_mesh));
            }
            if (const auto* src_sp = source_scene.spriteRenderers().get(src_e)) {
                static_cast<void>(temp_scene.addSpriteRenderer(dst_e, *src_sp));
            }
            if (const auto* src_cam = source_scene.cameras().get(src_e)) {
                static_cast<void>(temp_scene.addCamera(dst_e, *src_cam));
            }
            if (const auto* src_light = source_scene.lights().get(src_e)) {
                static_cast<void>(temp_scene.addLight(dst_e, *src_light));
            }
            if (const auto* src_col = source_scene.get<ColliderComponent>(src_e)) {
                static_cast<void>(temp_scene.emplace<ColliderComponent>(dst_e, *src_col));
            }
            if (const auto* src_pl = source_scene.get<PointLightComponent>(src_e)) {
                static_cast<void>(temp_scene.emplace<PointLightComponent>(dst_e, *src_pl));
            }
            if (const auto* src_mat = source_scene.get<MeshMaterialComponent>(src_e)) {
                static_cast<void>(temp_scene.emplace<MeshMaterialComponent>(dst_e, *src_mat));
            }
            if (const auto* src_mdl = source_scene.get<ModelComponent>(src_e)) {
                static_cast<void>(temp_scene.emplace<ModelComponent>(dst_e, *src_mdl));
            }
            if (const auto* src_anim = source_scene.get<SpriteAnimComponent>(src_e)) {
                static_cast<void>(temp_scene.emplace<SpriteAnimComponent>(dst_e, *src_anim));
            }
            if (const auto* src_tm = source_scene.get<TilemapComponent>(src_e)) {
                static_cast<void>(temp_scene.emplace<TilemapComponent>(dst_e, *src_tm));
            }
            if (const auto* src_pe = source_scene.get<ParticleEmitterComponent>(src_e)) {
                static_cast<void>(temp_scene.emplace<ParticleEmitterComponent>(dst_e, *src_pe));
            }
            if (const auto* src_au = source_scene.get<AudioSourceComponent>(src_e)) {
                static_cast<void>(temp_scene.emplace<AudioSourceComponent>(dst_e, *src_au));
            }
            if (const auto* src_rig = source_scene.get<CameraRigComponent>(src_e)) {
                static_cast<void>(temp_scene.emplace<CameraRigComponent>(dst_e, *src_rig));
            }
        }

        // Remap CameraRigComponent::target_entity_uid to subtree UIDs (or clear if outside subtree).
        for (const auto dst_e : temp_scene.entities()) {
            if (auto* dst_rig = temp_scene.get<CameraRigComponent>(dst_e)) {
                if (dst_rig->target_entity_uid != 0u) {
                    dst_rig->target_entity_uid = findMappedUid(uid_map, dst_rig->target_entity_uid);
                }
            }
        }

        // Reconnect internal hierarchy inside temp_scene (root stays parentless).
        for (const auto src_e : collected) {
            if (src_e == root_entity) {
                continue;
            }
            const auto* src_tr = source_scene.transforms().get(src_e);
            if (src_tr == nullptr || !src_tr->parent.isValid()) {
                continue;
            }
            const auto dst_e      = findMappedEntity(ent_map, source_scene.entityUid(src_e));
            const auto dst_parent = findMappedEntity(ent_map, source_scene.entityUid(src_tr->parent));
            if (dst_e.isValid() && dst_parent.isValid()) {
                static_cast<void>(temp_scene.setParent(dst_e, dst_parent));
            }
        }

        // Capture relevant behavior nodes (targeting subtree entities + upstream trigger/chain ancestors).
        const auto& src_graph = source_scene.behaviorGraph();
        if (src_graph.nodeCount() > 0u) {
            auto kept_nodes = std::vector<uint32_t>{};
            for (const auto& node : src_graph.nodes()) {
                if (node.target_entity_uid != 0u && findMappedUid(uid_map, node.target_entity_uid) != 0u) {
                    kept_nodes.push_back(node.id);
                }
            }

            // Walk backward along edges to pull in triggers & upstream nodes feeding kept nodes.
            auto expanded = true;
            while (expanded) {
                expanded = false;
                for (const auto& edge : src_graph.edges()) {
                    if (containsNodeId(kept_nodes, edge.to_node_id) && !containsNodeId(kept_nodes, edge.from_node_id)) {
                        kept_nodes.push_back(edge.from_node_id);
                        expanded = true;
                    }
                }
            }

            auto node_id_map = std::vector<std::pair<uint32_t, uint32_t>>{};
            for (const auto& node : src_graph.nodes()) {
                if (!containsNodeId(kept_nodes, node.id)) {
                    continue;
                }
                auto copy_node = node;
                if (copy_node.target_entity_uid != 0u) {
                    copy_node.target_entity_uid = findMappedUid(uid_map, copy_node.target_entity_uid);
                }
                const auto new_id = temp_scene.behaviorGraph().addNode(copy_node);
                if (new_id != 0u) {
                    node_id_map.emplace_back(node.id, new_id);
                }
            }

            for (const auto& edge : src_graph.edges()) {
                const auto dst_from = findMappedNodeId(node_id_map, edge.from_node_id);
                const auto dst_to   = findMappedNodeId(node_id_map, edge.to_node_id);
                if (dst_from != 0u && dst_to != 0u) {
                    static_cast<void>(temp_scene.behaviorGraph().connect(dst_from, dst_to));
                }
            }
        }

        auto chosen_name = std::string{prefab_name};
        if (chosen_name.empty()) {
            const auto* root_name = source_scene.names().get(root_entity);
            chosen_name           = (root_name != nullptr && !root_name->name.empty()) ? root_name->name : std::string{"Prefab"};
        }

        return Prefab{
            .name          = chosen_name,
            .source_arucsn = serializeSceneToArucsn(temp_scene, chosen_name)
        };
    }

    aru::base::Result<PrefabInstance> instantiatePrefab(Scene& target_scene, const Prefab& prefab, const PrefabInstantiateDesc& desc) {
        if (prefab.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Cannot instantiate an empty prefab.");
        }
        if (!isFiniteVec3(desc.position_offset) || !isFiniteVec3(desc.rotation_offset) || !isFiniteVec3(desc.scale_multiplier)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Prefab transform override contains non-finite values.");
        }
        if (desc.parent_entity.isValid() && !target_scene.isAlive(desc.parent_entity)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Prefab parent entity is not alive.");
        }

        auto temp_scene = Scene{};
        const auto des_res = deserializeSceneFromArucsn(prefab.source_arucsn, temp_scene, nullptr);
        if (!des_res.has_value()) {
            return std::unexpected(des_res.error());
        }
        if (temp_scene.entityCount() == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Prefab contains no entities.");
        }

        auto out     = PrefabInstance{};
        auto uid_map = std::vector<std::pair<uint64_t, uint64_t>>{};
        auto ent_map = std::vector<std::pair<uint64_t, EntityId>>{};
        auto roots   = std::vector<EntityId>{};
        uid_map.reserve(temp_scene.entityCount());
        ent_map.reserve(temp_scene.entityCount());
        out.spawned_entities.reserve(temp_scene.entityCount());

        // Pass 1: spawn entities and copy components.
        for (const auto src_e : temp_scene.entities()) {
            const auto src_uid   = temp_scene.entityUid(src_e);
            const auto* src_name = temp_scene.names().get(src_e);
            auto final_name      = std::string{desc.name_prefix};
            if (src_name != nullptr) {
                final_name.append(src_name->name);
            }
            else {
                final_name.append("Entity");
            }

            const auto dst_e   = target_scene.createEntity(final_name);
            const auto dst_uid = target_scene.entityUid(dst_e);
            uid_map.emplace_back(src_uid, dst_uid);
            ent_map.emplace_back(src_uid, dst_e);
            out.spawned_entities.push_back(dst_e);

            const auto* src_tr  = temp_scene.transforms().get(src_e);
            const auto  is_root = (src_tr == nullptr || !src_tr->parent.isValid());
            if (src_tr != nullptr) {
                auto* dst_tr = target_scene.transforms().get(dst_e);
                if (is_root) {
                    dst_tr->position       = src_tr->position + desc.position_offset;
                    dst_tr->rotation_euler = src_tr->rotation_euler + desc.rotation_offset;
                    dst_tr->scale          = {
                        src_tr->scale.x * desc.scale_multiplier.x,
                        src_tr->scale.y * desc.scale_multiplier.y,
                        src_tr->scale.z * desc.scale_multiplier.z
                    };
                }
                else {
                    dst_tr->position       = src_tr->position;
                    dst_tr->rotation_euler = src_tr->rotation_euler;
                    dst_tr->scale          = src_tr->scale;
                }
            }
            if (is_root) {
                roots.push_back(dst_e);
                if (!out.root_entity.isValid()) {
                    out.root_entity = dst_e;
                }
            }

            if (const auto* src_mesh = temp_scene.meshRenderers().get(src_e)) {
                static_cast<void>(target_scene.addMeshRenderer(dst_e, *src_mesh));
            }
            if (const auto* src_sp = temp_scene.spriteRenderers().get(src_e)) {
                static_cast<void>(target_scene.addSpriteRenderer(dst_e, *src_sp));
            }
            if (const auto* src_cam = temp_scene.cameras().get(src_e)) {
                static_cast<void>(target_scene.addCamera(dst_e, *src_cam));
            }
            if (const auto* src_light = temp_scene.lights().get(src_e)) {
                static_cast<void>(target_scene.addLight(dst_e, *src_light));
            }
            if (const auto* src_col = temp_scene.get<ColliderComponent>(src_e)) {
                static_cast<void>(target_scene.emplace<ColliderComponent>(dst_e, *src_col));
            }
            if (const auto* src_pl = temp_scene.get<PointLightComponent>(src_e)) {
                static_cast<void>(target_scene.emplace<PointLightComponent>(dst_e, *src_pl));
            }
            if (const auto* src_mat = temp_scene.get<MeshMaterialComponent>(src_e)) {
                static_cast<void>(target_scene.emplace<MeshMaterialComponent>(dst_e, *src_mat));
            }
            if (const auto* src_mdl = temp_scene.get<ModelComponent>(src_e)) {
                static_cast<void>(target_scene.emplace<ModelComponent>(dst_e, *src_mdl));
            }
            if (const auto* src_anim = temp_scene.get<SpriteAnimComponent>(src_e)) {
                static_cast<void>(target_scene.emplace<SpriteAnimComponent>(dst_e, *src_anim));
            }
            if (const auto* src_tm = temp_scene.get<TilemapComponent>(src_e)) {
                static_cast<void>(target_scene.emplace<TilemapComponent>(dst_e, *src_tm));
            }
            if (const auto* src_pe = temp_scene.get<ParticleEmitterComponent>(src_e)) {
                static_cast<void>(target_scene.emplace<ParticleEmitterComponent>(dst_e, *src_pe));
            }
            if (const auto* src_au = temp_scene.get<AudioSourceComponent>(src_e)) {
                static_cast<void>(target_scene.emplace<AudioSourceComponent>(dst_e, *src_au));
            }
            if (const auto* src_rig = temp_scene.get<CameraRigComponent>(src_e)) {
                static_cast<void>(target_scene.emplace<CameraRigComponent>(dst_e, *src_rig));
            }
        }

        // Remap CameraRigComponent::target_entity_uid if the target lives inside this prefab.
        for (const auto dst_e : out.spawned_entities) {
            if (auto* dst_rig = target_scene.get<CameraRigComponent>(dst_e)) {
                if (dst_rig->target_entity_uid != 0u) {
                    const auto remapped = findMappedUid(uid_map, dst_rig->target_entity_uid);
                    if (remapped != 0u) {
                        dst_rig->target_entity_uid = remapped;
                    }
                }
            }
        }

        // Pass 2: restore hierarchy links and attach top-level roots to desc.parent_entity if valid.
        for (const auto src_e : temp_scene.entities()) {
            const auto* src_tr = temp_scene.transforms().get(src_e);
            if (src_tr == nullptr || !src_tr->parent.isValid()) {
                continue;
            }
            const auto dst_e      = findMappedEntity(ent_map, temp_scene.entityUid(src_e));
            const auto dst_parent = findMappedEntity(ent_map, temp_scene.entityUid(src_tr->parent));
            if (dst_e.isValid() && dst_parent.isValid()) {
                static_cast<void>(target_scene.setParent(dst_e, dst_parent));
            }
        }
        if (desc.parent_entity.isValid()) {
            for (const auto r : roots) {
                static_cast<void>(target_scene.setParent(r, desc.parent_entity));
            }
        }
        if (!out.root_entity.isValid() && !out.spawned_entities.empty()) {
            out.root_entity = out.spawned_entities.front();
        }

        // Pass 3: instantiate and remap behavior nodes & edges.
        if (desc.include_behavior && temp_scene.behaviorGraph().nodeCount() > 0u) {
            auto node_id_map = std::vector<std::pair<uint32_t, uint32_t>>{};
            const auto& src_graph = temp_scene.behaviorGraph();
            node_id_map.reserve(src_graph.nodeCount());
            out.spawned_behavior_nodes.reserve(src_graph.nodeCount());

            for (const auto& node : src_graph.nodes()) {
                auto copy_node = node;
                if (copy_node.target_entity_uid != 0u) {
                    const auto remapped = findMappedUid(uid_map, copy_node.target_entity_uid);
                    if (remapped != 0u) {
                        copy_node.target_entity_uid = remapped;
                    }
                }
                const auto new_id = target_scene.behaviorGraph().addNode(copy_node);
                if (new_id != 0u) {
                    node_id_map.emplace_back(node.id, new_id);
                    out.spawned_behavior_nodes.push_back(new_id);
                }
            }

            for (const auto& edge : src_graph.edges()) {
                const auto dst_from = findMappedNodeId(node_id_map, edge.from_node_id);
                const auto dst_to   = findMappedNodeId(node_id_map, edge.to_node_id);
                if (dst_from != 0u && dst_to != 0u) {
                    static_cast<void>(target_scene.behaviorGraph().connect(dst_from, dst_to));
                }
            }
        }

        return out;
    }
}
