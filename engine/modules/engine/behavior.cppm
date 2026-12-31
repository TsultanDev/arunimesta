module;
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

export module aru.engine:Behavior;

import aru.core;

export namespace aru::engine {
    enum class BehaviorNodeKind : uint32_t {
        OnPlay        = 0,
        OnTick        = 1,
        OnKeyHeld     = 2,
        OnKeyPressed  = 3,
        RotateEntity  = 4,
        MoveEntity    = 5,
        OrbitAround   = 6,
        PulseScale    = 7,
        SetColor      = 8,
        ToggleVisible = 9
    };

    [[nodiscard]] constexpr bool isBehaviorTrigger(BehaviorNodeKind kind) noexcept {
        switch (kind) {
            case BehaviorNodeKind::OnPlay:
            case BehaviorNodeKind::OnTick:
            case BehaviorNodeKind::OnKeyHeld:
            case BehaviorNodeKind::OnKeyPressed:
                return true;
            case BehaviorNodeKind::RotateEntity:
            case BehaviorNodeKind::MoveEntity:
            case BehaviorNodeKind::OrbitAround:
            case BehaviorNodeKind::PulseScale:
            case BehaviorNodeKind::SetColor:
            case BehaviorNodeKind::ToggleVisible:
            default:
                return false;
        }
    }

    [[nodiscard]] constexpr std::string_view behaviorNodeKindName(BehaviorNodeKind kind) noexcept {
        switch (kind) {
            case BehaviorNodeKind::OnPlay:
                return "OnPlay";
            case BehaviorNodeKind::OnTick:
                return "OnTick";
            case BehaviorNodeKind::OnKeyHeld:
                return "OnKeyHeld";
            case BehaviorNodeKind::OnKeyPressed:
                return "OnKeyPressed";
            case BehaviorNodeKind::RotateEntity:
                return "RotateEntity";
            case BehaviorNodeKind::MoveEntity:
                return "MoveEntity";
            case BehaviorNodeKind::OrbitAround:
                return "OrbitAround";
            case BehaviorNodeKind::PulseScale:
                return "PulseScale";
            case BehaviorNodeKind::SetColor:
                return "SetColor";
            case BehaviorNodeKind::ToggleVisible:
                return "ToggleVisible";
            default:
                return "OnTick";
        }
    }

    [[nodiscard]] constexpr bool tryParseBehaviorNodeKind(std::string_view name, BehaviorNodeKind& outKind) noexcept {
        if (name == "OnPlay") {
            outKind = BehaviorNodeKind::OnPlay;
            return true;
        }
        if (name == "OnTick") {
            outKind = BehaviorNodeKind::OnTick;
            return true;
        }
        if (name == "OnKeyHeld") {
            outKind = BehaviorNodeKind::OnKeyHeld;
            return true;
        }
        if (name == "OnKeyPressed") {
            outKind = BehaviorNodeKind::OnKeyPressed;
            return true;
        }
        if (name == "RotateEntity") {
            outKind = BehaviorNodeKind::RotateEntity;
            return true;
        }
        if (name == "MoveEntity") {
            outKind = BehaviorNodeKind::MoveEntity;
            return true;
        }
        if (name == "OrbitAround") {
            outKind = BehaviorNodeKind::OrbitAround;
            return true;
        }
        if (name == "PulseScale") {
            outKind = BehaviorNodeKind::PulseScale;
            return true;
        }
        if (name == "SetColor") {
            outKind = BehaviorNodeKind::SetColor;
            return true;
        }
        if (name == "ToggleVisible") {
            outKind = BehaviorNodeKind::ToggleVisible;
            return true;
        }
        return false;
    }

    [[nodiscard]] constexpr BehaviorNodeKind parseBehaviorNodeKind(std::string_view name) noexcept {
        BehaviorNodeKind kind = BehaviorNodeKind::OnTick;
        static_cast<void>(tryParseBehaviorNodeKind(name, kind));
        return kind;
    }

    [[nodiscard]] constexpr std::string_view behaviorKeyName(aru::windowing::KeyCode key) noexcept {
        switch (key) {
            case aru::windowing::KeyCode::Space:
                return "Space";
            case aru::windowing::KeyCode::W:
                return "W";
            case aru::windowing::KeyCode::A:
                return "A";
            case aru::windowing::KeyCode::S:
                return "S";
            case aru::windowing::KeyCode::D:
                return "D";
            case aru::windowing::KeyCode::Q:
                return "Q";
            case aru::windowing::KeyCode::E:
                return "E";
            case aru::windowing::KeyCode::Up:
                return "Up";
            case aru::windowing::KeyCode::Down:
                return "Down";
            case aru::windowing::KeyCode::Left:
                return "Left";
            case aru::windowing::KeyCode::Right:
                return "Right";
            case aru::windowing::KeyCode::Enter:
                return "Enter";
            case aru::windowing::KeyCode::Escape:
                return "Escape";
            case aru::windowing::KeyCode::Num1:
                return "Num1";
            case aru::windowing::KeyCode::Num2:
                return "Num2";
            case aru::windowing::KeyCode::Num3:
                return "Num3";
            case aru::windowing::KeyCode::Num4:
                return "Num4";
            default:
                return "Space";
        }
    }

    [[nodiscard]] constexpr bool tryParseBehaviorKey(std::string_view name, aru::windowing::KeyCode& outKey) noexcept {
        if (name == "Space") {
            outKey = aru::windowing::KeyCode::Space;
            return true;
        }
        if (name == "W") {
            outKey = aru::windowing::KeyCode::W;
            return true;
        }
        if (name == "A") {
            outKey = aru::windowing::KeyCode::A;
            return true;
        }
        if (name == "S") {
            outKey = aru::windowing::KeyCode::S;
            return true;
        }
        if (name == "D") {
            outKey = aru::windowing::KeyCode::D;
            return true;
        }
        if (name == "Q") {
            outKey = aru::windowing::KeyCode::Q;
            return true;
        }
        if (name == "E") {
            outKey = aru::windowing::KeyCode::E;
            return true;
        }
        if (name == "Up") {
            outKey = aru::windowing::KeyCode::Up;
            return true;
        }
        if (name == "Down") {
            outKey = aru::windowing::KeyCode::Down;
            return true;
        }
        if (name == "Left") {
            outKey = aru::windowing::KeyCode::Left;
            return true;
        }
        if (name == "Right") {
            outKey = aru::windowing::KeyCode::Right;
            return true;
        }
        if (name == "Enter") {
            outKey = aru::windowing::KeyCode::Enter;
            return true;
        }
        if (name == "Escape") {
            outKey = aru::windowing::KeyCode::Escape;
            return true;
        }
        if (name == "Num1") {
            outKey = aru::windowing::KeyCode::Num1;
            return true;
        }
        if (name == "Num2") {
            outKey = aru::windowing::KeyCode::Num2;
            return true;
        }
        if (name == "Num3") {
            outKey = aru::windowing::KeyCode::Num3;
            return true;
        }
        if (name == "Num4") {
            outKey = aru::windowing::KeyCode::Num4;
            return true;
        }
        return false;
    }

    struct BehaviorNode {
        uint32_t                  id{0u};
        BehaviorNodeKind          kind{BehaviorNodeKind::OnTick};
        uint64_t                  targetEntityUid{0u};
        aru::windowing::KeyCode   key{aru::windowing::KeyCode::Space};
        aru::math::Vec3           vecParam{0.0f, 1.0f, 0.0f};
        aru::math::Vec4           colorParam{1.0f, 0.55f, 0.20f, 1.0f};
        float                     scalarA{1.0f};
        float                     scalarB{0.25f};
        aru::math::Vec2           editorPosition{24.0f, 24.0f};
        bool                      enabled{true};
    };

    struct BehaviorEdge {
        uint32_t fromNodeId{0u};
        uint32_t toNodeId{0u};

        [[nodiscard]] constexpr bool operator==(const BehaviorEdge&) const noexcept = default;
    };

    struct BehaviorInputState {
        std::array<bool, static_cast<size_t>(aru::windowing::KeyCode::Count)> keysDown{};
        std::array<bool, static_cast<size_t>(aru::windowing::KeyCode::Count)> keysPressed{};

        void                                    setKeyDown(aru::windowing::KeyCode key, bool down) noexcept;
        void                                    setKeyPressed(aru::windowing::KeyCode key, bool pressed) noexcept;
        [[nodiscard]] bool                      isKeyDown(aru::windowing::KeyCode key) const noexcept;
        [[nodiscard]] bool                      isKeyPressed(aru::windowing::KeyCode key) const noexcept;
        void                                    clear() noexcept;
        void                                    latchFromInputState(const aru::windowing::InputState& input) noexcept;
        void                                    clearPressed() noexcept;
        [[nodiscard]] static BehaviorInputState fromInputState(const aru::windowing::InputState& input) noexcept;
    };

    class BehaviorGraph {
        std::vector<BehaviorNode> nodeList{};
        std::vector<BehaviorEdge> edgeList{};
        uint32_t                  nextNodeId{1u};

        public:
        BehaviorGraph() = default;

        uint32_t addNode(BehaviorNode node);
        uint32_t addNodeWithId(uint32_t id, BehaviorNode node);
        bool     removeNode(uint32_t nodeId) noexcept;
        bool     connect(uint32_t fromNodeId, uint32_t toNodeId);
        bool     disconnect(uint32_t fromNodeId, uint32_t toNodeId) noexcept;

        [[nodiscard]] BehaviorNode*                 findNode(uint32_t nodeId) noexcept;
        [[nodiscard]] const BehaviorNode*           findNode(uint32_t nodeId) const noexcept;
        [[nodiscard]] std::span<const BehaviorNode> nodes() const noexcept;
        [[nodiscard]] std::span<const BehaviorEdge> edges() const noexcept;
        [[nodiscard]] size_t                        nodeCount() const noexcept;
        [[nodiscard]] size_t                        edgeCount() const noexcept;

        void clear() noexcept;
        void swap(BehaviorGraph& other) noexcept;
    };
}
