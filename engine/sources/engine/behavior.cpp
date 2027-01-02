module;
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>
#include <vector>

module aru.engine;

import aru.core;
import :Behavior;
import :Components;
import :Scene;
import :Prefab;

namespace {
    [[nodiscard]] bool containsNodeId(std::span<const uint32_t> ids, uint32_t id) noexcept {
        return std::find(ids.begin(), ids.end(), id) != ids.end();
    }

    [[nodiscard]] bool wouldCreateCycle(
        std::span<const aru::engine::BehaviorEdge> edges,
        uint32_t                                   from_node_id,
        uint32_t                                   to_node_id
    ) {
        auto queue   = std::vector<uint32_t>{};
        auto visited = std::vector<uint32_t>{};
        queue.push_back(to_node_id);
        visited.push_back(to_node_id);

        for (auto head = size_t{0u}; head < queue.size(); ++head) {
            const auto current = queue[head];
            for (const auto& edge : edges) {
                if (edge.from_node_id != current) {
                    continue;
                }
                if (edge.to_node_id == from_node_id) {
                    return true;
                }
                if (!containsNodeId(visited, edge.to_node_id)) {
                    visited.push_back(edge.to_node_id);
                    queue.push_back(edge.to_node_id);
                }
            }
        }
        return false;
    }

    [[nodiscard]] bool evaluateOnTimerTrigger(
        const aru::engine::BehaviorNode& trigger,
        float                            safe_dt,
        float                            safe_elapsed
    ) noexcept {
        if (safe_dt <= 0.0f || !std::isfinite(trigger.scalar_a) || trigger.scalar_a <= 0.0f) {
            return false;
        }
        const auto interval = static_cast<double>(trigger.scalar_a);
        const auto delay    = (std::isfinite(trigger.scalar_b) && trigger.scalar_b > 0.0f)
                                  ? static_cast<double>(trigger.scalar_b)
                                  : 0.0;
        const auto curr     = static_cast<double>(safe_elapsed);
        const auto prev     = curr - static_cast<double>(safe_dt);
        const auto eps      = std::min(1e-5 * std::max(1.0, interval), static_cast<double>(safe_dt) * 0.125);

        if (curr + eps < delay) {
            return false;
        }
        if (delay > 0.0) {
            if (prev + eps < delay) {
                return true;
            }
            const auto curr_bucket = std::floor(((curr - delay) + eps) / interval);
            const auto prev_bucket = std::floor(((prev - delay) + eps) / interval);
            return curr_bucket > prev_bucket;
        }

        const auto clamped_prev = std::max(0.0, prev);
        if (curr <= 0.0) {
            return false;
        }
        const auto curr_bucket = std::floor((curr + eps) / interval);
        const auto prev_bucket = std::floor((clamped_prev + eps) / interval);
        return curr_bucket > prev_bucket;
    }

    [[nodiscard]] bool executeBehaviorAction(
        aru::engine::Scene&                      scene,
        const aru::engine::BehaviorNode&         action,
        float                                    fixed_delta_seconds,
        float                                    elapsed_seconds,
        const aru::engine::BehaviorRuntimeHooks* hooks
    ) noexcept {
        // Phase 12C actions may operate without an entity target (e.g. CameraShake, SpawnPrefab by path, PlayAudio by clip path).
        switch (action.kind) {
            case aru::engine::BehaviorNodeKind::PlayAudio: {
                if (hooks != nullptr && hooks->on_play_audio != nullptr) {
                    return hooks->on_play_audio(hooks->user_data, scene, action);
                }
                const auto target = scene.findEntityByUid(action.target_entity_uid);
                return (target.isValid() && scene.has<aru::engine::AudioSourceComponent>(target)) || !action.string_param.empty();
            }
            case aru::engine::BehaviorNodeKind::EmitParticles: {
                if (hooks != nullptr && hooks->on_emit_particles != nullptr) {
                    return hooks->on_emit_particles(hooks->user_data, scene, action);
                }
                const auto target = scene.findEntityByUid(action.target_entity_uid);
                return target.isValid() && scene.has<aru::engine::ParticleEmitterComponent>(target);
            }
            case aru::engine::BehaviorNodeKind::SetAnimation: {
                const auto target = scene.findEntityByUid(action.target_entity_uid);
                if (!target.isValid()) {
                    return false;
                }
                auto applied = false;
                if (auto* sprite_anim = scene.get<aru::engine::SpriteAnimComponent>(target)) {
                    const auto start_val  = std::isfinite(action.scalar_a) ? std::max(0.0f, std::round(action.scalar_a)) : 0.0f;
                    sprite_anim->start_frame = static_cast<uint32_t>(start_val);
                    if (std::isfinite(action.scalar_b) && action.scalar_b > 0.0f) {
                        sprite_anim->speed = action.scalar_b;
                    }
                    sprite_anim->playing = (action.vec_param.x >= 0.0f);
                    if (std::isfinite(action.vec_param.y) && action.vec_param.y >= 1.0f) {
                        sprite_anim->frame_count = static_cast<uint32_t>(std::round(action.vec_param.y));
                    }
                    applied = true;
                }
                if (auto* model = scene.get<aru::engine::ModelComponent>(target)) {
                    const auto clip_val         = std::isfinite(action.scalar_a) ? std::max(0.0f, std::round(action.scalar_a)) : 0.0f;
                    model->animation_clip_index = static_cast<uint32_t>(clip_val);
                    if (std::isfinite(action.scalar_b) && action.scalar_b > 0.0f) {
                        model->animation_speed = action.scalar_b;
                    }
                    model->animation_playing = (action.vec_param.x >= 0.0f);
                    applied                  = true;
                }
                if (!applied) {
                    return false;
                }
                if (hooks != nullptr && hooks->on_set_animation != nullptr) {
                    return hooks->on_set_animation(hooks->user_data, scene, action);
                }
                return true;
            }
            case aru::engine::BehaviorNodeKind::CameraShake: {
                const auto trauma = (std::isfinite(action.scalar_a) && action.scalar_a > 0.0f)
                                        ? std::clamp(action.scalar_a, 0.0f, 1.0f)
                                        : 0.45f;
                if (hooks != nullptr && hooks->on_camera_shake != nullptr) {
                    return hooks->on_camera_shake(hooks->user_data, scene, action);
                }
                return trauma > 0.0f;
            }
            case aru::engine::BehaviorNodeKind::SpawnPrefab: {
                if (hooks != nullptr && hooks->on_spawn_prefab != nullptr) {
                    return hooks->on_spawn_prefab(hooks->user_data, scene, action);
                }
                // Safety invariant: always pass include_behavior = false so graph.nodes()/edges() spans remain valid during traversal.
                if (!action.string_param.empty()) {
                    const auto prefab_res = aru::engine::loadPrefabFile(action.string_param);
                    if (!prefab_res.has_value()) {
                        return false;
                    }
                    const auto inst_res = aru::engine::instantiatePrefab(scene, *prefab_res, aru::engine::PrefabInstantiateDesc{
                        .position_offset  = action.vec_param,
                        .include_behavior = false
                    });
                    return inst_res.has_value();
                }
                const auto target = scene.findEntityByUid(action.target_entity_uid);
                if (!target.isValid()) {
                    return false;
                }
                const auto prefab_res = aru::engine::captureSubtreeAsPrefab(scene, target);
                if (!prefab_res.has_value()) {
                    return false;
                }
                const auto inst_res = aru::engine::instantiatePrefab(scene, *prefab_res, aru::engine::PrefabInstantiateDesc{
                    .position_offset  = action.vec_param,
                    .include_behavior = false
                });
                return inst_res.has_value();
            }
            default:
                break;
        }

        const auto target = scene.findEntityByUid(action.target_entity_uid);
        if (!target.isValid()) {
            return false;
        }

        switch (action.kind) {
            case aru::engine::BehaviorNodeKind::RotateEntity: {
                auto* tr = scene.transforms().get(target);
                if (tr == nullptr) {
                    return false;
                }
                tr->rotation_euler += action.vec_param * (action.scalar_a * fixed_delta_seconds);
                return true;
            }
            case aru::engine::BehaviorNodeKind::MoveEntity: {
                auto* tr = scene.transforms().get(target);
                if (tr == nullptr) {
                    return false;
                }
                tr->position += action.vec_param * (action.scalar_a * fixed_delta_seconds);
                return true;
            }
            case aru::engine::BehaviorNodeKind::OrbitAround: {
                auto* tr = scene.transforms().get(target);
                if (tr == nullptr) {
                    return false;
                }
                const auto angle  = elapsed_seconds * action.scalar_b;
                const auto radius = action.scalar_a;
                tr->position      = {
                    action.vec_param.x + std::cos(angle) * radius,
                    action.vec_param.y + 0.35f * std::sin(elapsed_seconds * 1.6f),
                    action.vec_param.z + std::sin(angle) * radius
                };
                return true;
            }
            case aru::engine::BehaviorNodeKind::PulseScale: {
                auto* tr = scene.transforms().get(target);
                if (tr == nullptr) {
                    return false;
                }
                const auto s = std::max(0.1f, action.scalar_a + action.scalar_b * std::sin(elapsed_seconds * 4.0f));
                tr->scale    = {s, s, s};
                return true;
            }
            case aru::engine::BehaviorNodeKind::SetColor: {
                auto applied = false;
                if (auto* mesh = scene.meshRenderers().get(target)) {
                    mesh->color = action.color_param;
                    applied     = true;
                }
                if (auto* sprite = scene.spriteRenderers().get(target)) {
                    sprite->color = action.color_param;
                    applied       = true;
                }
                return applied;
            }
            case aru::engine::BehaviorNodeKind::ToggleVisible: {
                auto applied = false;
                if (auto* mesh = scene.meshRenderers().get(target)) {
                    mesh->visible = !mesh->visible;
                    applied       = true;
                }
                if (auto* sprite = scene.spriteRenderers().get(target)) {
                    sprite->visible = !sprite->visible;
                    applied         = true;
                }
                return applied;
            }
            case aru::engine::BehaviorNodeKind::SetPosition: {
                auto* tr = scene.transforms().get(target);
                if (tr == nullptr) {
                    return false;
                }
                tr->position = action.vec_param;
                return true;
            }
            case aru::engine::BehaviorNodeKind::SetRotation: {
                auto* tr = scene.transforms().get(target);
                if (tr == nullptr) {
                    return false;
                }
                tr->rotation_euler = action.vec_param;
                return true;
            }
            case aru::engine::BehaviorNodeKind::SetScale: {
                auto* tr = scene.transforms().get(target);
                if (tr == nullptr) {
                    return false;
                }
                tr->scale = {
                    std::max(0.001f, action.vec_param.x),
                    std::max(0.001f, action.vec_param.y),
                    std::max(0.001f, action.vec_param.z)
                };
                return true;
            }
            case aru::engine::BehaviorNodeKind::SetVisible: {
                const auto next_visible = action.scalar_a >= 0.5f;
                auto       applied      = false;
                if (auto* mesh = scene.meshRenderers().get(target)) {
                    mesh->visible = next_visible;
                    applied       = true;
                }
                if (auto* sprite = scene.spriteRenderers().get(target)) {
                    sprite->visible = next_visible;
                    applied         = true;
                }
                return applied;
            }
            case aru::engine::BehaviorNodeKind::SetLightIntensity: {
                auto* light = scene.lights().get(target);
                if (light == nullptr) {
                    return false;
                }
                light->intensity = std::max(0.0f, action.scalar_a);
                return true;
            }
            case aru::engine::BehaviorNodeKind::OnPlay:
            case aru::engine::BehaviorNodeKind::OnTick:
            case aru::engine::BehaviorNodeKind::OnKeyHeld:
            case aru::engine::BehaviorNodeKind::OnKeyPressed:
            case aru::engine::BehaviorNodeKind::OnTimer:
            default:
                return false;
        }
    }
}

namespace aru::engine {
    void BehaviorInputState::setKeyDown(aru::windowing::KeyCode key, bool down) noexcept {
        const auto idx = static_cast<size_t>(key);
        if (idx < keys_down.size()) {
            keys_down[idx] = down;
        }
    }

    void BehaviorInputState::setKeyPressed(aru::windowing::KeyCode key, bool pressed) noexcept {
        const auto idx = static_cast<size_t>(key);
        if (idx < keys_pressed.size()) {
            keys_pressed[idx] = pressed;
        }
    }

    bool BehaviorInputState::isKeyDown(aru::windowing::KeyCode key) const noexcept {
        const auto idx = static_cast<size_t>(key);
        return (idx < keys_down.size()) ? keys_down[idx] : false;
    }

    bool BehaviorInputState::isKeyPressed(aru::windowing::KeyCode key) const noexcept {
        const auto idx = static_cast<size_t>(key);
        return (idx < keys_pressed.size()) ? keys_pressed[idx] : false;
    }

    void BehaviorInputState::clear() noexcept {
        keys_down.fill(false);
        keys_pressed.fill(false);
    }

    void BehaviorInputState::latchFromInputState(const aru::windowing::InputState& input) noexcept {
        constexpr auto count = static_cast<size_t>(aru::windowing::KeyCode::Count);
        for (auto i = size_t{0u}; i < count; ++i) {
            const auto key = static_cast<aru::windowing::KeyCode>(i);
            keys_down[i]   = input.isKeyDown(key);
            if (input.isKeyPressed(key)) {
                keys_pressed[i] = true;
            }
        }
    }

    void BehaviorInputState::clearPressed() noexcept {
        keys_pressed.fill(false);
    }

    BehaviorInputState BehaviorInputState::fromInputState(const aru::windowing::InputState& input) noexcept {
        auto           state = BehaviorInputState{};
        constexpr auto count = static_cast<size_t>(aru::windowing::KeyCode::Count);
        for (auto i = size_t{0u}; i < count; ++i) {
            const auto key        = static_cast<aru::windowing::KeyCode>(i);
            state.keys_down[i]    = input.isKeyDown(key);
            state.keys_pressed[i] = input.isKeyPressed(key);
        }
        return state;
    }

    uint32_t BehaviorGraph::addNode(BehaviorNode node) {
        return addNodeWithId(node.id, node);
    }

    uint32_t BehaviorGraph::addNodeWithId(uint32_t id, BehaviorNode node) {
        auto assigned_id = id;
        if (assigned_id == 0u || findNode(assigned_id) != nullptr) {
            do {
                assigned_id = next_node_id;
                if (next_node_id < std::numeric_limits<uint32_t>::max()) {
                    ++next_node_id;
                }
                else {
                    next_node_id = 1u;
                }
            } while (assigned_id == 0u || findNode(assigned_id) != nullptr);
        }
        else if (assigned_id >= next_node_id && assigned_id < std::numeric_limits<uint32_t>::max()) {
            next_node_id = assigned_id + 1u;
        }

        node.id = assigned_id;
        node_list.push_back(node);
        if (eval_queue.capacity() < node_list.size()) {
            eval_queue.reserve(node_list.size());
        }
        if (eval_visited.capacity() < node_list.size()) {
            eval_visited.reserve(node_list.size());
        }
        return assigned_id;
    }

    bool BehaviorGraph::removeNode(uint32_t node_id) noexcept {
        const auto node_it = std::find_if(node_list.begin(), node_list.end(), [node_id](const BehaviorNode& node) noexcept {
            return node.id == node_id;
        });
        if (node_it == node_list.end()) {
            return false;
        }

        node_list.erase(node_it);
        const auto edge_remove_it = std::remove_if(edge_list.begin(), edge_list.end(), [node_id](const BehaviorEdge& edge) noexcept {
            return edge.from_node_id == node_id || edge.to_node_id == node_id;
        });
        edge_list.erase(edge_remove_it, edge_list.end());
        return true;
    }

    bool BehaviorGraph::connect(uint32_t from_node_id, uint32_t to_node_id) {
        if (from_node_id == 0u || to_node_id == 0u || from_node_id == to_node_id) {
            return false;
        }
        if (findNode(from_node_id) == nullptr || findNode(to_node_id) == nullptr) {
            return false;
        }
        const auto new_edge = BehaviorEdge{.from_node_id = from_node_id, .to_node_id = to_node_id};
        if (std::find(edge_list.begin(), edge_list.end(), new_edge) != edge_list.end()) {
            return false;
        }
        if (wouldCreateCycle(edge_list, from_node_id, to_node_id)) {
            return false;
        }
        edge_list.push_back(new_edge);
        return true;
    }

    bool BehaviorGraph::disconnect(uint32_t from_node_id, uint32_t to_node_id) noexcept {
        const auto target = BehaviorEdge{.from_node_id = from_node_id, .to_node_id = to_node_id};
        const auto it     = std::find(edge_list.begin(), edge_list.end(), target);
        if (it == edge_list.end()) {
            return false;
        }
        edge_list.erase(it);
        return true;
    }

    BehaviorNode* BehaviorGraph::findNode(uint32_t node_id) noexcept {
        for (auto& node : node_list) {
            if (node.id == node_id) {
                return &node;
            }
        }
        return nullptr;
    }

    const BehaviorNode* BehaviorGraph::findNode(uint32_t node_id) const noexcept {
        for (const auto& node : node_list) {
            if (node.id == node_id) {
                return &node;
            }
        }
        return nullptr;
    }

    std::span<const BehaviorNode> BehaviorGraph::nodes() const noexcept {
        return node_list;
    }

    std::span<const BehaviorEdge> BehaviorGraph::edges() const noexcept {
        return edge_list;
    }

    size_t BehaviorGraph::nodeCount() const noexcept {
        return node_list.size();
    }

    size_t BehaviorGraph::edgeCount() const noexcept {
        return edge_list.size();
    }

    void BehaviorGraph::clear() noexcept {
        node_list.clear();
        edge_list.clear();
        eval_queue.clear();
        eval_visited.clear();
        next_node_id = 1u;
    }

    void BehaviorGraph::swap(BehaviorGraph& other) noexcept {
        node_list.swap(other.node_list);
        edge_list.swap(other.edge_list);
        eval_queue.swap(other.eval_queue);
        eval_visited.swap(other.eval_visited);
        std::swap(next_node_id, other.next_node_id);
    }

    uint32_t evaluateBehaviorStep(
        Scene&                    scene,
        const BehaviorInputState& input,
        float                     fixed_delta_seconds,
        float                     elapsed_seconds,
        bool                      just_entered_play
    ) noexcept {
        return evaluateBehaviorStep(scene, input, fixed_delta_seconds, elapsed_seconds, just_entered_play, nullptr);
    }

    uint32_t evaluateBehaviorStep(
        Scene&                      scene,
        const BehaviorInputState&   input,
        float                       fixed_delta_seconds,
        float                       elapsed_seconds,
        bool                        just_entered_play,
        const BehaviorRuntimeHooks* hooks
    ) noexcept {
        const auto safe_dt      = std::isfinite(fixed_delta_seconds) ? fixed_delta_seconds : 0.0f;
        const auto safe_elapsed = std::isfinite(elapsed_seconds) ? elapsed_seconds : 0.0f;

        auto&       graph = scene.behaviorGraph();
        const auto  nodes = graph.nodes();
        const auto  edges = graph.edges();

        if (nodes.empty() || edges.empty()) {
            return 0u;
        }

        auto  executed_count = uint32_t{0u};
        auto& queue          = graph.eval_queue;
        auto& visited        = graph.eval_visited;
        visited.clear();

        for (const auto& trigger : nodes) {
            if (!trigger.enabled || !isBehaviorTrigger(trigger.kind)) {
                continue;
            }

            auto fired = false;
            switch (trigger.kind) {
                case BehaviorNodeKind::OnPlay:
                    fired = just_entered_play;
                    break;
                case BehaviorNodeKind::OnTick:
                    fired = true;
                    break;
                case BehaviorNodeKind::OnKeyHeld:
                    fired = input.isKeyDown(trigger.key);
                    break;
                case BehaviorNodeKind::OnKeyPressed:
                    fired = input.isKeyPressed(trigger.key);
                    break;
                case BehaviorNodeKind::OnTimer:
                    fired = evaluateOnTimerTrigger(trigger, safe_dt, safe_elapsed);
                    break;
                default:
                    fired = false;
                    break;
            }

            if (!fired) {
                continue;
            }

            queue.clear();
            queue.push_back(trigger.id);

            for (auto head = size_t{0u}; head < queue.size(); ++head) {
                const auto current_id = queue[head];
                for (const auto& edge : edges) {
                    if (edge.from_node_id != current_id) {
                        continue;
                    }
                    if (containsNodeId(visited, edge.to_node_id)) {
                        continue;
                    }

                    const auto* next_node = graph.findNode(edge.to_node_id);
                    if (next_node == nullptr || !next_node->enabled || isBehaviorTrigger(next_node->kind)) {
                        continue;
                    }

                    visited.push_back(next_node->id);
                    if (executeBehaviorAction(scene, *next_node, safe_dt, safe_elapsed, hooks)) {
                        ++executed_count;
                        queue.push_back(next_node->id);
                    }
                }
            }
        }

        return executed_count;
    }

    size_t countDanglingBehaviorTargets(const Scene& scene) noexcept {
        auto count = size_t{0u};
        for (const auto& node : scene.behaviorGraph().nodes()) {
            if (!isBehaviorTrigger(node.kind) && node.target_entity_uid != 0u && !scene.findEntityByUid(node.target_entity_uid).isValid()) {
                ++count;
            }
        }
        return count;
    }

    size_t clearDanglingBehaviorTargets(Scene& scene) noexcept {
        auto cleared = size_t{0u};
        for (auto& node : scene.behaviorGraph().node_list) {
            if (!isBehaviorTrigger(node.kind) && node.target_entity_uid != 0u && !scene.findEntityByUid(node.target_entity_uid).isValid()) {
                node.target_entity_uid = 0u;
                ++cleared;
            }
        }
        return cleared;
    }
}
