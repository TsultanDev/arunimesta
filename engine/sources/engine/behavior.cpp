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
import :Scene;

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

    [[nodiscard]] bool executeBehaviorAction(
        aru::engine::Scene&              scene,
        const aru::engine::BehaviorNode& action,
        float                            fixed_delta_seconds,
        float                            elapsed_seconds
    ) noexcept {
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
            case aru::engine::BehaviorNodeKind::OnPlay:
            case aru::engine::BehaviorNodeKind::OnTick:
            case aru::engine::BehaviorNodeKind::OnKeyHeld:
            case aru::engine::BehaviorNodeKind::OnKeyPressed:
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
                default:
                    fired = false;
                    break;
            }

            if (!fired) {
                continue;
            }

            queue.clear();
            visited.clear();
            queue.push_back(trigger.id);
            visited.push_back(trigger.id);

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
                    queue.push_back(next_node->id);
                    if (executeBehaviorAction(scene, *next_node, safe_dt, safe_elapsed)) {
                        ++executed_count;
                    }
                }
            }
        }

        return executed_count;
    }
}
