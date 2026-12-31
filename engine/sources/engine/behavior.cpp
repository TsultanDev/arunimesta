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
        uint32_t                                   fromNodeId,
        uint32_t                                   toNodeId
    ) {
        std::vector<uint32_t> queue{};
        std::vector<uint32_t> visited{};
        queue.push_back(toNodeId);
        visited.push_back(toNodeId);

        for (size_t head = 0u; head < queue.size(); ++head) {
            const uint32_t current = queue[head];
            for (const aru::engine::BehaviorEdge& edge : edges) {
                if (edge.fromNodeId != current) {
                    continue;
                }
                if (edge.toNodeId == fromNodeId) {
                    return true;
                }
                if (!containsNodeId(visited, edge.toNodeId)) {
                    visited.push_back(edge.toNodeId);
                    queue.push_back(edge.toNodeId);
                }
            }
        }
        return false;
    }

    [[nodiscard]] bool executeBehaviorAction(
        aru::engine::Scene&              scene,
        const aru::engine::BehaviorNode& action,
        float                            fixedDeltaSeconds,
        float                            elapsedSeconds
    ) noexcept {
        const aru::engine::EntityId target = scene.findEntityByUid(action.targetEntityUid);
        if (!target.isValid()) {
            return false;
        }

        switch (action.kind) {
            case aru::engine::BehaviorNodeKind::RotateEntity: {
                aru::engine::TransformComponent* tr = scene.transforms().get(target);
                if (tr == nullptr) {
                    return false;
                }
                tr->rotationEuler += action.vecParam * (action.scalarA * fixedDeltaSeconds);
                return true;
            }
            case aru::engine::BehaviorNodeKind::MoveEntity: {
                aru::engine::TransformComponent* tr = scene.transforms().get(target);
                if (tr == nullptr) {
                    return false;
                }
                tr->position += action.vecParam * (action.scalarA * fixedDeltaSeconds);
                return true;
            }
            case aru::engine::BehaviorNodeKind::OrbitAround: {
                aru::engine::TransformComponent* tr = scene.transforms().get(target);
                if (tr == nullptr) {
                    return false;
                }
                const float angle  = elapsedSeconds * action.scalarB;
                const float radius = action.scalarA;
                tr->position       = {
                    action.vecParam.x + std::cos(angle) * radius,
                    action.vecParam.y + 0.35f * std::sin(elapsedSeconds * 1.6f),
                    action.vecParam.z + std::sin(angle) * radius
                };
                return true;
            }
            case aru::engine::BehaviorNodeKind::PulseScale: {
                aru::engine::TransformComponent* tr = scene.transforms().get(target);
                if (tr == nullptr) {
                    return false;
                }
                const float s = std::max(0.1f, action.scalarA + action.scalarB * std::sin(elapsedSeconds * 4.0f));
                tr->scale     = {s, s, s};
                return true;
            }
            case aru::engine::BehaviorNodeKind::SetColor: {
                bool applied = false;
                if (aru::engine::MeshRendererComponent* mesh = scene.meshRenderers().get(target)) {
                    mesh->color = action.colorParam;
                    applied     = true;
                }
                if (aru::engine::SpriteRendererComponent* sprite = scene.spriteRenderers().get(target)) {
                    sprite->color = action.colorParam;
                    applied       = true;
                }
                return applied;
            }
            case aru::engine::BehaviorNodeKind::ToggleVisible: {
                bool applied = false;
                if (aru::engine::MeshRendererComponent* mesh = scene.meshRenderers().get(target)) {
                    mesh->visible = !mesh->visible;
                    applied       = true;
                }
                if (aru::engine::SpriteRendererComponent* sprite = scene.spriteRenderers().get(target)) {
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
        if (idx < keysDown.size()) {
            keysDown[idx] = down;
        }
    }

    void BehaviorInputState::setKeyPressed(aru::windowing::KeyCode key, bool pressed) noexcept {
        const auto idx = static_cast<size_t>(key);
        if (idx < keysPressed.size()) {
            keysPressed[idx] = pressed;
        }
    }

    bool BehaviorInputState::isKeyDown(aru::windowing::KeyCode key) const noexcept {
        const auto idx = static_cast<size_t>(key);
        return (idx < keysDown.size()) ? keysDown[idx] : false;
    }

    bool BehaviorInputState::isKeyPressed(aru::windowing::KeyCode key) const noexcept {
        const auto idx = static_cast<size_t>(key);
        return (idx < keysPressed.size()) ? keysPressed[idx] : false;
    }

    void BehaviorInputState::clear() noexcept {
        keysDown.fill(false);
        keysPressed.fill(false);
    }

    void BehaviorInputState::latchFromInputState(const aru::windowing::InputState& input) noexcept {
        constexpr size_t count = static_cast<size_t>(aru::windowing::KeyCode::Count);
        for (size_t i = 0u; i < count; ++i) {
            const auto key = static_cast<aru::windowing::KeyCode>(i);
            keysDown[i]    = input.isKeyDown(key);
            if (input.isKeyPressed(key)) {
                keysPressed[i] = true;
            }
        }
    }

    void BehaviorInputState::clearPressed() noexcept {
        keysPressed.fill(false);
    }

    BehaviorInputState BehaviorInputState::fromInputState(const aru::windowing::InputState& input) noexcept {
        BehaviorInputState state{};
        constexpr size_t   count = static_cast<size_t>(aru::windowing::KeyCode::Count);
        for (size_t i = 0u; i < count; ++i) {
            const auto key       = static_cast<aru::windowing::KeyCode>(i);
            state.keysDown[i]    = input.isKeyDown(key);
            state.keysPressed[i] = input.isKeyPressed(key);
        }
        return state;
    }

    uint32_t BehaviorGraph::addNode(BehaviorNode node) {
        return addNodeWithId(node.id, node);
    }

    uint32_t BehaviorGraph::addNodeWithId(uint32_t id, BehaviorNode node) {
        uint32_t assignedId = id;
        if (assignedId == 0u || findNode(assignedId) != nullptr) {
            do {
                assignedId = nextNodeId;
                if (nextNodeId < std::numeric_limits<uint32_t>::max()) {
                    ++nextNodeId;
                }
                else {
                    nextNodeId = 1u;
                }
            } while (assignedId == 0u || findNode(assignedId) != nullptr);
        }
        else if (assignedId >= nextNodeId && assignedId < std::numeric_limits<uint32_t>::max()) {
            nextNodeId = assignedId + 1u;
        }

        node.id = assignedId;
        nodeList.push_back(node);
        return assignedId;
    }

    bool BehaviorGraph::removeNode(uint32_t nodeId) noexcept {
        const auto nodeIt = std::find_if(nodeList.begin(), nodeList.end(), [nodeId](const BehaviorNode& node) noexcept {
            return node.id == nodeId;
        });
        if (nodeIt == nodeList.end()) {
            return false;
        }

        nodeList.erase(nodeIt);
        const auto edgeRemoveIt = std::remove_if(edgeList.begin(), edgeList.end(), [nodeId](const BehaviorEdge& edge) noexcept {
            return edge.fromNodeId == nodeId || edge.toNodeId == nodeId;
        });
        edgeList.erase(edgeRemoveIt, edgeList.end());
        return true;
    }

    bool BehaviorGraph::connect(uint32_t fromNodeId, uint32_t toNodeId) {
        if (fromNodeId == 0u || toNodeId == 0u || fromNodeId == toNodeId) {
            return false;
        }
        if (findNode(fromNodeId) == nullptr || findNode(toNodeId) == nullptr) {
            return false;
        }
        const BehaviorEdge newEdge{.fromNodeId = fromNodeId, .toNodeId = toNodeId};
        if (std::find(edgeList.begin(), edgeList.end(), newEdge) != edgeList.end()) {
            return false;
        }
        if (wouldCreateCycle(edgeList, fromNodeId, toNodeId)) {
            return false;
        }
        edgeList.push_back(newEdge);
        return true;
    }

    bool BehaviorGraph::disconnect(uint32_t fromNodeId, uint32_t toNodeId) noexcept {
        const BehaviorEdge target{.fromNodeId = fromNodeId, .toNodeId = toNodeId};
        const auto         it = std::find(edgeList.begin(), edgeList.end(), target);
        if (it == edgeList.end()) {
            return false;
        }
        edgeList.erase(it);
        return true;
    }

    BehaviorNode* BehaviorGraph::findNode(uint32_t nodeId) noexcept {
        for (BehaviorNode& node : nodeList) {
            if (node.id == nodeId) {
                return &node;
            }
        }
        return nullptr;
    }

    const BehaviorNode* BehaviorGraph::findNode(uint32_t nodeId) const noexcept {
        for (const BehaviorNode& node : nodeList) {
            if (node.id == nodeId) {
                return &node;
            }
        }
        return nullptr;
    }

    std::span<const BehaviorNode> BehaviorGraph::nodes() const noexcept {
        return nodeList;
    }

    std::span<const BehaviorEdge> BehaviorGraph::edges() const noexcept {
        return edgeList;
    }

    size_t BehaviorGraph::nodeCount() const noexcept {
        return nodeList.size();
    }

    size_t BehaviorGraph::edgeCount() const noexcept {
        return edgeList.size();
    }

    void BehaviorGraph::clear() noexcept {
        nodeList.clear();
        edgeList.clear();
        nextNodeId = 1u;
    }

    void BehaviorGraph::swap(BehaviorGraph& other) noexcept {
        nodeList.swap(other.nodeList);
        edgeList.swap(other.edgeList);
        std::swap(nextNodeId, other.nextNodeId);
    }

    uint32_t evaluateBehaviorStep(
        Scene&                    scene,
        const BehaviorInputState& input,
        float                     fixedDeltaSeconds,
        float                     elapsedSeconds,
        bool                      justEnteredPlay
    ) noexcept {
        const float safeDt      = std::isfinite(fixedDeltaSeconds) ? fixedDeltaSeconds : 0.0f;
        const float safeElapsed = std::isfinite(elapsedSeconds) ? elapsedSeconds : 0.0f;

        const BehaviorGraph&          graph = scene.behaviorGraph();
        std::span<const BehaviorNode> nodes = graph.nodes();
        std::span<const BehaviorEdge> edges = graph.edges();

        if (nodes.empty() || edges.empty()) {
            return 0u;
        }

        uint32_t              executedCount = 0u;
        std::vector<uint32_t> queue{};
        std::vector<uint32_t> visited{};

        for (const BehaviorNode& trigger : nodes) {
            if (!trigger.enabled || !isBehaviorTrigger(trigger.kind)) {
                continue;
            }

            bool fired = false;
            switch (trigger.kind) {
                case BehaviorNodeKind::OnPlay:
                    fired = justEnteredPlay;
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

            for (size_t head = 0u; head < queue.size(); ++head) {
                const uint32_t currentId = queue[head];
                for (const BehaviorEdge& edge : edges) {
                    if (edge.fromNodeId != currentId) {
                        continue;
                    }
                    if (containsNodeId(visited, edge.toNodeId)) {
                        continue;
                    }

                    const BehaviorNode* nextNode = graph.findNode(edge.toNodeId);
                    if (nextNode == nullptr || !nextNode->enabled || isBehaviorTrigger(nextNode->kind)) {
                        continue;
                    }

                    visited.push_back(nextNode->id);
                    queue.push_back(nextNode->id);
                    if (executeBehaviorAction(scene, *nextNode, safeDt, safeElapsed)) {
                        ++executedCount;
                    }
                }
            }
        }

        return executedCount;
    }
}
