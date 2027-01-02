module;
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

export module aru.engine:Behavior;

import aru.core;

export namespace aru::engine {
    enum class BehaviorNodeKind : uint32_t {
        OnPlay            = 0,
        OnTick            = 1,
        OnKeyHeld         = 2,
        OnKeyPressed      = 3,
        RotateEntity      = 4,
        MoveEntity        = 5,
        OrbitAround       = 6,
        PulseScale        = 7,
        SetColor          = 8,
        ToggleVisible     = 9,
        OnTimer           = 10,
        SetPosition       = 11,
        SetRotation       = 12,
        SetScale          = 13,
        SetVisible        = 14,
        SetLightIntensity = 15,
        PlayAudio         = 16,
        EmitParticles     = 17,
        SetAnimation      = 18,
        CameraShake       = 19,
        SpawnPrefab       = 20
    };

    [[nodiscard]] constexpr bool isBehaviorTrigger(BehaviorNodeKind kind) noexcept {
        switch (kind) {
            case BehaviorNodeKind::OnPlay:
            case BehaviorNodeKind::OnTick:
            case BehaviorNodeKind::OnKeyHeld:
            case BehaviorNodeKind::OnKeyPressed:
            case BehaviorNodeKind::OnTimer:
                return true;
            case BehaviorNodeKind::RotateEntity:
            case BehaviorNodeKind::MoveEntity:
            case BehaviorNodeKind::OrbitAround:
            case BehaviorNodeKind::PulseScale:
            case BehaviorNodeKind::SetColor:
            case BehaviorNodeKind::ToggleVisible:
            case BehaviorNodeKind::SetPosition:
            case BehaviorNodeKind::SetRotation:
            case BehaviorNodeKind::SetScale:
            case BehaviorNodeKind::SetVisible:
            case BehaviorNodeKind::SetLightIntensity:
            case BehaviorNodeKind::PlayAudio:
            case BehaviorNodeKind::EmitParticles:
            case BehaviorNodeKind::SetAnimation:
            case BehaviorNodeKind::CameraShake:
            case BehaviorNodeKind::SpawnPrefab:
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
            case BehaviorNodeKind::OnTimer:
                return "OnTimer";
            case BehaviorNodeKind::SetPosition:
                return "SetPosition";
            case BehaviorNodeKind::SetRotation:
                return "SetRotation";
            case BehaviorNodeKind::SetScale:
                return "SetScale";
            case BehaviorNodeKind::SetVisible:
                return "SetVisible";
            case BehaviorNodeKind::SetLightIntensity:
                return "SetLightIntensity";
            case BehaviorNodeKind::PlayAudio:
                return "PlayAudio";
            case BehaviorNodeKind::EmitParticles:
                return "EmitParticles";
            case BehaviorNodeKind::SetAnimation:
                return "SetAnimation";
            case BehaviorNodeKind::CameraShake:
                return "CameraShake";
            case BehaviorNodeKind::SpawnPrefab:
                return "SpawnPrefab";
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
        if (name == "OnTimer") {
            out_kind = BehaviorNodeKind::OnTimer;
            return true;
        }
        if (name == "SetPosition") {
            out_kind = BehaviorNodeKind::SetPosition;
            return true;
        }
        if (name == "SetRotation") {
            out_kind = BehaviorNodeKind::SetRotation;
            return true;
        }
        if (name == "SetScale") {
            out_kind = BehaviorNodeKind::SetScale;
            return true;
        }
        if (name == "SetVisible") {
            out_kind = BehaviorNodeKind::SetVisible;
            return true;
        }
        if (name == "SetLightIntensity") {
            out_kind = BehaviorNodeKind::SetLightIntensity;
            return true;
        }
        if (name == "PlayAudio") {
            out_kind = BehaviorNodeKind::PlayAudio;
            return true;
        }
        if (name == "EmitParticles") {
            out_kind = BehaviorNodeKind::EmitParticles;
            return true;
        }
        if (name == "SetAnimation") {
            out_kind = BehaviorNodeKind::SetAnimation;
            return true;
        }
        if (name == "CameraShake") {
            out_kind = BehaviorNodeKind::CameraShake;
            return true;
        }
        if (name == "SpawnPrefab") {
            out_kind = BehaviorNodeKind::SpawnPrefab;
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
            case aru::windowing::KeyCode::Escape:
                return "Escape";
            case aru::windowing::KeyCode::Enter:
                return "Enter";
            case aru::windowing::KeyCode::Space:
                return "Space";
            case aru::windowing::KeyCode::Tab:
                return "Tab";
            case aru::windowing::KeyCode::Backspace:
                return "Backspace";
            case aru::windowing::KeyCode::Left:
                return "Left";
            case aru::windowing::KeyCode::Right:
                return "Right";
            case aru::windowing::KeyCode::Up:
                return "Up";
            case aru::windowing::KeyCode::Down:
                return "Down";
            case aru::windowing::KeyCode::A:
                return "A";
            case aru::windowing::KeyCode::B:
                return "B";
            case aru::windowing::KeyCode::C:
                return "C";
            case aru::windowing::KeyCode::D:
                return "D";
            case aru::windowing::KeyCode::E:
                return "E";
            case aru::windowing::KeyCode::F:
                return "F";
            case aru::windowing::KeyCode::G:
                return "G";
            case aru::windowing::KeyCode::H:
                return "H";
            case aru::windowing::KeyCode::I:
                return "I";
            case aru::windowing::KeyCode::J:
                return "J";
            case aru::windowing::KeyCode::K:
                return "K";
            case aru::windowing::KeyCode::L:
                return "L";
            case aru::windowing::KeyCode::M:
                return "M";
            case aru::windowing::KeyCode::N:
                return "N";
            case aru::windowing::KeyCode::O:
                return "O";
            case aru::windowing::KeyCode::P:
                return "P";
            case aru::windowing::KeyCode::Q:
                return "Q";
            case aru::windowing::KeyCode::R:
                return "R";
            case aru::windowing::KeyCode::S:
                return "S";
            case aru::windowing::KeyCode::T:
                return "T";
            case aru::windowing::KeyCode::U:
                return "U";
            case aru::windowing::KeyCode::V:
                return "V";
            case aru::windowing::KeyCode::W:
                return "W";
            case aru::windowing::KeyCode::X:
                return "X";
            case aru::windowing::KeyCode::Y:
                return "Y";
            case aru::windowing::KeyCode::Z:
                return "Z";
            case aru::windowing::KeyCode::Num0:
                return "Num0";
            case aru::windowing::KeyCode::Num1:
                return "Num1";
            case aru::windowing::KeyCode::Num2:
                return "Num2";
            case aru::windowing::KeyCode::Num3:
                return "Num3";
            case aru::windowing::KeyCode::Num4:
                return "Num4";
            case aru::windowing::KeyCode::Num5:
                return "Num5";
            case aru::windowing::KeyCode::Num6:
                return "Num6";
            case aru::windowing::KeyCode::Num7:
                return "Num7";
            case aru::windowing::KeyCode::Num8:
                return "Num8";
            case aru::windowing::KeyCode::Num9:
                return "Num9";
            case aru::windowing::KeyCode::F1:
                return "F1";
            case aru::windowing::KeyCode::F2:
                return "F2";
            case aru::windowing::KeyCode::F3:
                return "F3";
            case aru::windowing::KeyCode::F4:
                return "F4";
            case aru::windowing::KeyCode::F5:
                return "F5";
            case aru::windowing::KeyCode::F6:
                return "F6";
            case aru::windowing::KeyCode::F7:
                return "F7";
            case aru::windowing::KeyCode::F8:
                return "F8";
            case aru::windowing::KeyCode::F9:
                return "F9";
            case aru::windowing::KeyCode::F10:
                return "F10";
            case aru::windowing::KeyCode::F11:
                return "F11";
            case aru::windowing::KeyCode::F12:
                return "F12";
            case aru::windowing::KeyCode::LeftShift:
                return "LeftShift";
            case aru::windowing::KeyCode::RightShift:
                return "RightShift";
            case aru::windowing::KeyCode::LeftControl:
                return "LeftControl";
            case aru::windowing::KeyCode::RightControl:
                return "RightControl";
            case aru::windowing::KeyCode::LeftAlt:
                return "LeftAlt";
            case aru::windowing::KeyCode::RightAlt:
                return "RightAlt";
            case aru::windowing::KeyCode::Delete:
                return "Delete";
            default:
                return "Space";
        }
    }

    [[nodiscard]] constexpr bool tryParseBehaviorKey(std::string_view name, aru::windowing::KeyCode& out_key) noexcept {
        if (name == "Escape") {
            out_key = aru::windowing::KeyCode::Escape;
            return true;
        }
        if (name == "Enter") {
            out_key = aru::windowing::KeyCode::Enter;
            return true;
        }
        if (name == "Space") {
            out_key = aru::windowing::KeyCode::Space;
            return true;
        }
        if (name == "Tab") {
            out_key = aru::windowing::KeyCode::Tab;
            return true;
        }
        if (name == "Backspace") {
            out_key = aru::windowing::KeyCode::Backspace;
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
        if (name == "Up") {
            out_key = aru::windowing::KeyCode::Up;
            return true;
        }
        if (name == "Down") {
            out_key = aru::windowing::KeyCode::Down;
            return true;
        }
        if (name == "A") {
            out_key = aru::windowing::KeyCode::A;
            return true;
        }
        if (name == "B") {
            out_key = aru::windowing::KeyCode::B;
            return true;
        }
        if (name == "C") {
            out_key = aru::windowing::KeyCode::C;
            return true;
        }
        if (name == "D") {
            out_key = aru::windowing::KeyCode::D;
            return true;
        }
        if (name == "E") {
            out_key = aru::windowing::KeyCode::E;
            return true;
        }
        if (name == "F") {
            out_key = aru::windowing::KeyCode::F;
            return true;
        }
        if (name == "G") {
            out_key = aru::windowing::KeyCode::G;
            return true;
        }
        if (name == "H") {
            out_key = aru::windowing::KeyCode::H;
            return true;
        }
        if (name == "I") {
            out_key = aru::windowing::KeyCode::I;
            return true;
        }
        if (name == "J") {
            out_key = aru::windowing::KeyCode::J;
            return true;
        }
        if (name == "K") {
            out_key = aru::windowing::KeyCode::K;
            return true;
        }
        if (name == "L") {
            out_key = aru::windowing::KeyCode::L;
            return true;
        }
        if (name == "M") {
            out_key = aru::windowing::KeyCode::M;
            return true;
        }
        if (name == "N") {
            out_key = aru::windowing::KeyCode::N;
            return true;
        }
        if (name == "O") {
            out_key = aru::windowing::KeyCode::O;
            return true;
        }
        if (name == "P") {
            out_key = aru::windowing::KeyCode::P;
            return true;
        }
        if (name == "Q") {
            out_key = aru::windowing::KeyCode::Q;
            return true;
        }
        if (name == "R") {
            out_key = aru::windowing::KeyCode::R;
            return true;
        }
        if (name == "S") {
            out_key = aru::windowing::KeyCode::S;
            return true;
        }
        if (name == "T") {
            out_key = aru::windowing::KeyCode::T;
            return true;
        }
        if (name == "U") {
            out_key = aru::windowing::KeyCode::U;
            return true;
        }
        if (name == "V") {
            out_key = aru::windowing::KeyCode::V;
            return true;
        }
        if (name == "W") {
            out_key = aru::windowing::KeyCode::W;
            return true;
        }
        if (name == "X") {
            out_key = aru::windowing::KeyCode::X;
            return true;
        }
        if (name == "Y") {
            out_key = aru::windowing::KeyCode::Y;
            return true;
        }
        if (name == "Z") {
            out_key = aru::windowing::KeyCode::Z;
            return true;
        }
        if (name == "Num0") {
            out_key = aru::windowing::KeyCode::Num0;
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
        if (name == "Num5") {
            out_key = aru::windowing::KeyCode::Num5;
            return true;
        }
        if (name == "Num6") {
            out_key = aru::windowing::KeyCode::Num6;
            return true;
        }
        if (name == "Num7") {
            out_key = aru::windowing::KeyCode::Num7;
            return true;
        }
        if (name == "Num8") {
            out_key = aru::windowing::KeyCode::Num8;
            return true;
        }
        if (name == "Num9") {
            out_key = aru::windowing::KeyCode::Num9;
            return true;
        }
        if (name == "F1") {
            out_key = aru::windowing::KeyCode::F1;
            return true;
        }
        if (name == "F2") {
            out_key = aru::windowing::KeyCode::F2;
            return true;
        }
        if (name == "F3") {
            out_key = aru::windowing::KeyCode::F3;
            return true;
        }
        if (name == "F4") {
            out_key = aru::windowing::KeyCode::F4;
            return true;
        }
        if (name == "F5") {
            out_key = aru::windowing::KeyCode::F5;
            return true;
        }
        if (name == "F6") {
            out_key = aru::windowing::KeyCode::F6;
            return true;
        }
        if (name == "F7") {
            out_key = aru::windowing::KeyCode::F7;
            return true;
        }
        if (name == "F8") {
            out_key = aru::windowing::KeyCode::F8;
            return true;
        }
        if (name == "F9") {
            out_key = aru::windowing::KeyCode::F9;
            return true;
        }
        if (name == "F10") {
            out_key = aru::windowing::KeyCode::F10;
            return true;
        }
        if (name == "F11") {
            out_key = aru::windowing::KeyCode::F11;
            return true;
        }
        if (name == "F12") {
            out_key = aru::windowing::KeyCode::F12;
            return true;
        }
        if (name == "LeftShift") {
            out_key = aru::windowing::KeyCode::LeftShift;
            return true;
        }
        if (name == "RightShift") {
            out_key = aru::windowing::KeyCode::RightShift;
            return true;
        }
        if (name == "LeftControl") {
            out_key = aru::windowing::KeyCode::LeftControl;
            return true;
        }
        if (name == "RightControl") {
            out_key = aru::windowing::KeyCode::RightControl;
            return true;
        }
        if (name == "LeftAlt") {
            out_key = aru::windowing::KeyCode::LeftAlt;
            return true;
        }
        if (name == "RightAlt") {
            out_key = aru::windowing::KeyCode::RightAlt;
            return true;
        }
        if (name == "Delete") {
            out_key = aru::windowing::KeyCode::Delete;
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
        std::string             string_param{};
    };

    class Scene;

    struct BehaviorRuntimeHooks {
        void* user_data{nullptr};
        bool  (*on_play_audio)(void* user_data, Scene& scene, const BehaviorNode& node) noexcept{nullptr};
        bool  (*on_emit_particles)(void* user_data, Scene& scene, const BehaviorNode& node) noexcept{nullptr};
        bool  (*on_set_animation)(void* user_data, Scene& scene, const BehaviorNode& node) noexcept{nullptr};
        bool  (*on_camera_shake)(void* user_data, Scene& scene, const BehaviorNode& node) noexcept{nullptr};
        bool  (*on_spawn_prefab)(void* user_data, Scene& scene, const BehaviorNode& node) noexcept{nullptr};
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
        std::vector<uint32_t>     eval_queue{};
        std::vector<uint32_t>     eval_visited{};
        uint32_t                  next_node_id{1u};

        friend uint32_t evaluateBehaviorStep(
            Scene&                      scene,
            const BehaviorInputState&   input,
            float                       fixed_delta_seconds,
            float                       elapsed_seconds,
            bool                        just_entered_play,
            const BehaviorRuntimeHooks* hooks
        ) noexcept;
        friend size_t clearDanglingBehaviorTargets(Scene& scene) noexcept;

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
