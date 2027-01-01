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

    [[nodiscard]] constexpr bool tryParseBehaviorNodeKind(std::string_view name, BehaviorNodeKind& out_kind) noexcept {
        if (name == "OnPlay") {
            out_kind = BehaviorNodeKind::OnPlay;
            return true;
        }
        if (name == "OnTick") {
            out_kind = BehaviorNodeKind::OnTick;
            return true;
        }
        if (name == "OnKeyHeld") {
            out_kind = BehaviorNodeKind::OnKeyHeld;
            return true;
        }
        if (name == "OnKeyPressed") {
            out_kind = BehaviorNodeKind::OnKeyPressed;
            return true;
        }
        if (name == "RotateEntity") {
            out_kind = BehaviorNodeKind::RotateEntity;
            return true;
        }
        if (name == "MoveEntity") {
            out_kind = BehaviorNodeKind::MoveEntity;
            return true;
        }
        if (name == "OrbitAround") {
            out_kind = BehaviorNodeKind::OrbitAround;
            return true;
        }
        if (name == "PulseScale") {
            out_kind = BehaviorNodeKind::PulseScale;
            return true;
        }
        if (name == "SetColor") {
            out_kind = BehaviorNodeKind::SetColor;
            return true;
        }
        if (name == "ToggleVisible") {
            out_kind = BehaviorNodeKind::ToggleVisible;
            return true;
        }
        return false;
    }

    [[nodiscard]] constexpr BehaviorNodeKind parseBehaviorNodeKind(std::string_view name) noexcept {
        auto kind = BehaviorNodeKind::OnTick;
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

    [[nodiscard]] constexpr bool tryParseBehaviorKey(std::string_view name, aru::windowing::KeyCode& out_key) noexcept {
        if (name == "Space") {
            out_key = aru::windowing::KeyCode::Space;
            return true;
        }
        if (name == "W") {
            out_key = aru::windowing::KeyCode::W;
            return true;
        }
        if (name == "A") {
            out_key = aru::windowing::KeyCode::A;
            return true;
        }
        if (name == "S") {
            out_key = aru::windowing::KeyCode::S;
            return true;
        }
        if (name == "D") {
            out_key = aru::windowing::KeyCode::D;
            return true;
        }
        if (name == "Q") {
            out_key = aru::windowing::KeyCode::Q;
            return true;
        }
        if (name == "E") {
            out_key = aru::windowing::KeyCode::E;
            return true;
        }
        if (name == "Up") {
            out_key = aru::windowing::KeyCode::Up;
            return true;
        }
        if (name == "Down") {
            out_key = aru::windowing::KeyCode::Down;
            return true;
        }
        if (name == "Left") {
            out_key = aru::windowing::KeyCode::Left;
            return true;
        }
        if (name == "Right") {
            out_key = aru::windowing::KeyCode::Right;
            return true;
        }
        if (name == "Enter") {
            out_key = aru::windowing::KeyCode::Enter;
            return true;
        }
        if (name == "Escape") {
            out_key = aru::windowing::KeyCode::Escape;
            return true;
        }
        if (name == "Num1") {
            out_key = aru::windowing::KeyCode::Num1;
            return true;
        }
        if (name == "Num2") {
            out_key = aru::windowing::KeyCode::Num2;
            return true;
        }
        if (name == "Num3") {
            out_key = aru::windowing::KeyCode::Num3;
            return true;
        }
        if (name == "Num4") {
            out_key = aru::windowing::KeyCode::Num4;
            return true;
        }
        return false;
    }

    struct BehaviorNode {
        uint32_t                id{0u};
        BehaviorNodeKind        kind{BehaviorNodeKind::OnTick};
        uint64_t                target_entity_uid{0u};
        aru::windowing::KeyCode key{aru::windowing::KeyCode::Space};
        aru::math::Vec3         vec_param{0.0f, 1.0f, 0.0f};
        aru::math::Vec4         color_param{1.0f, 0.55f, 0.20f, 1.0f};
        float                   scalar_a{1.0f};
        float                   scalar_b{0.25f};
        aru::math::Vec2         editor_position{24.0f, 24.0f};
        bool                    enabled{true};
    };

    struct BehaviorEdge {
        uint32_t from_node_id{0u};
        uint32_t to_node_id{0u};

        [[nodiscard]] constexpr bool operator==(const BehaviorEdge&) const noexcept = default;
    };

    struct BehaviorInputState {
        std::array<bool, static_cast<size_t>(aru::windowing::KeyCode::Count)> keys_down{};
        std::array<bool, static_cast<size_t>(aru::windowing::KeyCode::Count)> keys_pressed{};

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
        std::vector<BehaviorNode> node_list{};
        std::vector<BehaviorEdge> edge_list{};
        uint32_t                  next_node_id{1u};

        public:
        BehaviorGraph() = default;

        uint32_t addNode(BehaviorNode node);
        uint32_t addNodeWithId(uint32_t id, BehaviorNode node);
        bool     removeNode(uint32_t node_id) noexcept;
        bool     connect(uint32_t from_node_id, uint32_t to_node_id);
        bool     disconnect(uint32_t from_node_id, uint32_t to_node_id) noexcept;

        [[nodiscard]] BehaviorNode*                 findNode(uint32_t node_id) noexcept;
        [[nodiscard]] const BehaviorNode*           findNode(uint32_t node_id) const noexcept;
        [[nodiscard]] std::span<const BehaviorNode> nodes() const noexcept;
        [[nodiscard]] std::span<const BehaviorEdge> edges() const noexcept;
        [[nodiscard]] size_t                        nodeCount() const noexcept;
        [[nodiscard]] size_t                        edgeCount() const noexcept;

        void clear() noexcept;
        void swap(BehaviorGraph& other) noexcept;
    };
}
