module;
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <ios>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

module aru.engine;

import aru.core;
import :Behavior;
import :Scene;
import :Collision;
import :Serializer;

namespace {
    inline constexpr auto arucsn_header = std::string_view{"ARUCSN 1"};

    enum class SectionKind : uint32_t {
        None         = 0,
        Scene        = 1,
        Entity       = 2,
        BehaviorNode = 3,
        BehaviorEdge = 4
    };

    struct PendingBehaviorEdgeData {
        bool     active{false};
        bool     has_from{false};
        bool     has_to{false};
        uint32_t from_node_id{0u};
        uint32_t to_node_id{0u};
    };

    struct PendingBehaviorNodeData {
        bool                      active{false};
        aru::engine::BehaviorNode node{};
    };

    struct PendingParentLink {
        aru::engine::EntityId child{};
        uint64_t              parent_uid{0u};
    };

    struct PendingEntityData {
        aru::engine::EntityId                id{};
        bool                                 has_mesh{false};
        bool                                 has_sprite{false};
        bool                                 has_camera{false};
        bool                                 has_light{false};
        bool                                 has_collider{false};
        aru::engine::MeshRendererComponent   mesh{};
        aru::engine::SpriteRendererComponent sprite{};
        aru::engine::CameraComponent         camera{};
        aru::engine::LightComponent          light{};
        aru::engine::ColliderComponent       collider{};
        uint64_t                             parent_uid{0u};
    };

    [[nodiscard]] constexpr bool isWhitespace(char ch) noexcept {
        return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
    }

    [[nodiscard]] std::string_view trimView(std::string_view sv) noexcept {
        while (!sv.empty() && isWhitespace(sv.front())) {
            sv.remove_prefix(1u);
        }
        while (!sv.empty() && isWhitespace(sv.back())) {
            sv.remove_suffix(1u);
        }
        return sv;
    }

    [[nodiscard]] std::string sanitizeSingleLine(std::string_view sv) {
        auto out = std::string{};
        out.reserve(sv.size());
        for (const auto ch : sv) {
            if (ch != '\r' && ch != '\n') {
                out.push_back(ch);
            }
        }
        return out;
    }

    void appendFloat(std::string& out, float value) {
        const auto safe      = std::isfinite(value) ? value : 0.0f;
        auto       buf       = std::array<char, 32>{};
        const auto [ptr, ec] = std::to_chars(buf.data(), buf.data() + buf.size(), safe);
        if (ec == std::errc{}) {
            out.append(buf.data(), static_cast<size_t>(ptr - buf.data()));
        }
        else {
            out.push_back('0');
        }
    }

    void appendVec2(std::string& out, const aru::math::Vec2& v) {
        appendFloat(out, v.x);
        out.append(", ");
        appendFloat(out, v.y);
    }

    void appendVec3(std::string& out, const aru::math::Vec3& v) {
        appendFloat(out, v.x);
        out.append(", ");
        appendFloat(out, v.y);
        out.append(", ");
        appendFloat(out, v.z);
    }

    void appendVec4(std::string& out, const aru::math::Vec4& v) {
        appendFloat(out, v.x);
        out.append(", ");
        appendFloat(out, v.y);
        out.append(", ");
        appendFloat(out, v.z);
        out.append(", ");
        appendFloat(out, v.w);
    }

    void appendBool(std::string& out, bool value) {
        out.append(value ? "true" : "false");
    }

    [[nodiscard]] aru::base::Result<uint64_t> parseUint64(std::string_view raw) {
        const auto token = trimView(raw);
        if (token.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN integer value is empty.");
        }
        auto       value     = uint64_t{0u};
        const auto begin     = token.data();
        const auto end       = token.data() + token.size();
        const auto [ptr, ec] = std::from_chars(begin, end, value);
        if (ec != std::errc{} || ptr != end) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN integer value is invalid.");
        }
        return value;
    }

    [[nodiscard]] aru::base::Result<uint32_t> parseUint32(std::string_view raw) {
        auto parsed = parseUint64(raw);
        if (!parsed) {
            return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
        }
        if (*parsed > std::numeric_limits<uint32_t>::max()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN uint32 value is out of range.");
        }
        return static_cast<uint32_t>(*parsed);
    }

    [[nodiscard]] aru::base::Result<float> parseFloat(std::string_view raw) {
        const auto token = trimView(raw);
        if (token.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN float value is empty.");
        }
        auto       value     = 0.0f;
        const auto begin     = token.data();
        const auto end       = token.data() + token.size();
        const auto [ptr, ec] = std::from_chars(begin, end, value);
        if (ec != std::errc{} || ptr != end || !std::isfinite(value)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN float value is invalid or non-finite.");
        }
        return value;
    }

    [[nodiscard]] aru::base::Result<bool> parseBool(std::string_view raw) {
        const auto token = trimView(raw);
        if (token == "true" || token == "1") {
            return true;
        }
        if (token == "false" || token == "0") {
            return false;
        }
        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN boolean value is invalid.");
    }

    template <size_t N>
    [[nodiscard]] aru::base::Result<std::array<float, N>> parseFloatTuple(std::string_view raw) {
        auto result    = std::array<float, N>{};
        auto remaining = raw;
        for (auto i = size_t{0u}; i < N; ++i) {
            const auto comma_pos = remaining.find(',');
            if (i + 1u < N && comma_pos == std::string_view::npos) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN vector has too few components.");
            }
            if (i + 1u == N && comma_pos != std::string_view::npos) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN vector has too many components.");
            }

            const auto part   = (comma_pos == std::string_view::npos) ? remaining : remaining.substr(0u, comma_pos);
            auto       parsed = parseFloat(part);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            result[i] = *parsed;

            if (comma_pos != std::string_view::npos) {
                remaining.remove_prefix(comma_pos + 1u);
            }
        }
        return result;
    }

    [[nodiscard]] aru::base::Result<aru::engine::PrimitiveMeshKind> parseMeshKindStrict(std::string_view raw) {
        const auto token = trimView(raw);
        if (token == "None") {
            return aru::engine::PrimitiveMeshKind::None;
        }
        if (token == "Pyramid") {
            return aru::engine::PrimitiveMeshKind::Pyramid;
        }
        if (token == "Cube") {
            return aru::engine::PrimitiveMeshKind::Cube;
        }
        if (token == "Sphere") {
            return aru::engine::PrimitiveMeshKind::Sphere;
        }
        if (token == "Plane") {
            return aru::engine::PrimitiveMeshKind::Plane;
        }
        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN mesh.kind value is unknown.");
    }

    void commitPendingEntity(
        aru::engine::Scene&             scene,
        PendingEntityData&              pending,
        std::vector<PendingParentLink>& parent_links
    ) {
        if (!pending.id.isValid()) {
            return;
        }
        if (pending.has_mesh) {
            static_cast<void>(scene.addMeshRenderer(pending.id, pending.mesh));
        }
        if (pending.has_sprite) {
            static_cast<void>(scene.addSpriteRenderer(pending.id, pending.sprite));
        }
        if (pending.has_camera) {
            static_cast<void>(scene.addCamera(pending.id, pending.camera));
        }
        if (pending.has_light) {
            static_cast<void>(scene.addLight(pending.id, pending.light));
        }
        if (pending.has_collider) {
            static_cast<void>(scene.emplace<aru::engine::ColliderComponent>(pending.id, pending.collider));
        }
        if (pending.parent_uid != 0u) {
            parent_links.push_back(PendingParentLink{
                .child      = pending.id,
                .parent_uid = pending.parent_uid
            });
        }
        pending = PendingEntityData{};
    }

    [[nodiscard]] aru::base::Result<void> applyEntityProperty(
        aru::engine::Scene& scene,
        PendingEntityData&  pending,
        std::string_view    key,
        std::string_view    value
    ) {
        if (key == "name") {
            static_cast<void>(scene.setName(pending.id, sanitizeSingleLine(value)));
            return {};
        }
        if (key == "parent") {
            auto parsed = parseUint64(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.parent_uid = *parsed;
            return {};
        }
        if (key == "transform.pos") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            if (auto* tr = scene.transforms().get(pending.id)) {
                tr->position = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            }
            return {};
        }
        if (key == "transform.rot") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            if (auto* tr = scene.transforms().get(pending.id)) {
                tr->rotation_euler = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            }
            return {};
        }
        if (key == "transform.scale") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            if (auto* tr = scene.transforms().get(pending.id)) {
                tr->scale = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            }
            return {};
        }
        if (key == "mesh.kind") {
            auto parsed = parseMeshKindStrict(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_mesh       = true;
            pending.mesh.mesh_kind = *parsed;
            return {};
        }
        if (key == "mesh.color") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_mesh   = true;
            pending.mesh.color = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "mesh.rimColor") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_mesh       = true;
            pending.mesh.rim_color = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "mesh.rimPower") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_mesh       = true;
            pending.mesh.rim_power = *parsed;
            return {};
        }
        if (key == "mesh.visible") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_mesh     = true;
            pending.mesh.visible = *parsed;
            return {};
        }
        if (key == "mesh.spinSpeed") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_mesh        = true;
            pending.mesh.spin_speed = *parsed;
            return {};
        }
        if (key == "sprite.size") {
            auto parsed = parseFloatTuple<2>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite  = true;
            pending.sprite.size = {(*parsed)[0], (*parsed)[1]};
            return {};
        }
        if (key == "sprite.origin") {
            auto parsed = parseFloatTuple<2>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite    = true;
            pending.sprite.origin = {(*parsed)[0], (*parsed)[1]};
            return {};
        }
        if (key == "sprite.color") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite   = true;
            pending.sprite.color = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "sprite.sortLayer") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite        = true;
            pending.sprite.sort_layer = *parsed;
            return {};
        }
        if (key == "sprite.useIcon") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite              = true;
            pending.sprite.use_icon_texture = *parsed;
            return {};
        }
        if (key == "sprite.visible") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite     = true;
            pending.sprite.visible = *parsed;
            return {};
        }
        if (key == "camera.fovY") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera           = true;
            pending.camera.fov_y_radians = *parsed;
            return {};
        }
        if (key == "camera.near") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera        = true;
            pending.camera.near_plane = *parsed;
            return {};
        }
        if (key == "camera.far") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera       = true;
            pending.camera.far_plane = *parsed;
            return {};
        }
        if (key == "camera.primary") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera     = true;
            pending.camera.primary = *parsed;
            return {};
        }
        if (key == "light.dir") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_light       = true;
            pending.light.direction = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            return {};
        }
        if (key == "light.intensity") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_light       = true;
            pending.light.intensity = *parsed;
            return {};
        }
        if (key == "light.sky") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_light       = true;
            pending.light.sky_color = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "light.ground") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_light          = true;
            pending.light.ground_color = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "light.enabled") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_light     = true;
            pending.light.enabled = *parsed;
            return {};
        }
        if (key == "collider.shape") {
            auto shape = aru::engine::ColliderShape::Aabb3D;
            if (!aru::engine::tryParseColliderShape(trimView(value), shape)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN collider.shape value is unknown.");
            }
            pending.has_collider   = true;
            pending.collider.shape = shape;
            return {};
        }
        if (key == "collider.offset") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_collider    = true;
            pending.collider.offset = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            return {};
        }
        if (key == "collider.extents") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_collider          = true;
            pending.collider.half_extents = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            return {};
        }
        if (key == "collider.radius") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_collider    = true;
            pending.collider.radius = *parsed;
            return {};
        }
        if (key == "collider.layer") {
            auto parsed = parseUint64(value);
            if (!parsed || *parsed > static_cast<uint64_t>(std::numeric_limits<uint32_t>::max())) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN collider.layer must fit in uint32_t.");
            }
            pending.has_collider        = true;
            pending.collider.layer_mask = static_cast<uint32_t>(*parsed);
            return {};
        }
        if (key == "collider.mask") {
            auto parsed = parseUint64(value);
            if (!parsed || *parsed > static_cast<uint64_t>(std::numeric_limits<uint32_t>::max())) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN collider.mask must fit in uint32_t.");
            }
            pending.has_collider          = true;
            pending.collider.collide_mask = static_cast<uint32_t>(*parsed);
            return {};
        }
        if (key == "collider.trigger") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_collider        = true;
            pending.collider.is_trigger = *parsed;
            return {};
        }
        if (key == "collider.enabled") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_collider     = true;
            pending.collider.enabled = *parsed;
            return {};
        }

        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unknown ARUCSN entity property key.");
    }

    [[nodiscard]] aru::base::Result<void> commitPendingBehaviorNode(
        aru::engine::Scene&      scene,
        PendingBehaviorNodeData& pending
    ) {
        if (!pending.active) {
            return {};
        }
        if (pending.node.id == 0u || scene.behaviorGraph().findNode(pending.node.id) != nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN behavior node ID is invalid or duplicate.");
        }
        static_cast<void>(scene.behaviorGraph().addNodeWithId(pending.node.id, pending.node));
        pending = PendingBehaviorNodeData{};
        return {};
    }

    [[nodiscard]] aru::base::Result<void> commitPendingBehaviorEdge(
        PendingBehaviorEdgeData&                pending,
        std::vector<aru::engine::BehaviorEdge>& pending_edges
    ) {
        if (!pending.active) {
            return {};
        }
        if (!pending.has_from || !pending.has_to || pending.from_node_id == 0u || pending.to_node_id == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN [behavior_edge] requires positive 'from' and 'to' node IDs.");
        }
        pending_edges.push_back(aru::engine::BehaviorEdge{
            .from_node_id = pending.from_node_id,
            .to_node_id   = pending.to_node_id
        });
        pending = PendingBehaviorEdgeData{};
        return {};
    }

    [[nodiscard]] aru::base::Result<void> applyBehaviorNodeProperty(
        PendingBehaviorNodeData& pending,
        std::string_view         key,
        std::string_view         value
    ) {
        if (key == "kind") {
            auto kind = aru::engine::BehaviorNodeKind::OnTick;
            if (!aru::engine::tryParseBehaviorNodeKind(trimView(value), kind)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN behavior node kind is unknown.");
            }
            pending.node.kind = kind;
            return {};
        }
        if (key == "target") {
            auto parsed = parseUint64(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.node.target_entity_uid = *parsed;
            return {};
        }
        if (key == "key") {
            auto parsed_key = aru::windowing::KeyCode::Space;
            if (!aru::engine::tryParseBehaviorKey(trimView(value), parsed_key)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN behavior node key is unknown.");
            }
            pending.node.key = parsed_key;
            return {};
        }
        if (key == "vec") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.node.vec_param = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            return {};
        }
        if (key == "color") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.node.color_param = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "scalarA") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.node.scalar_a = *parsed;
            return {};
        }
        if (key == "scalarB") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.node.scalar_b = *parsed;
            return {};
        }
        if (key == "pos") {
            auto parsed = parseFloatTuple<2>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.node.editor_position = {(*parsed)[0], (*parsed)[1]};
            return {};
        }
        if (key == "enabled") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.node.enabled = *parsed;
            return {};
        }
        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unknown ARUCSN behavior node property key.");
    }

    [[nodiscard]] aru::base::Result<void> applyBehaviorEdgeProperty(
        PendingBehaviorEdgeData& pending,
        std::string_view         key,
        std::string_view         value
    ) {
        if (key == "from") {
            auto parsed = parseUint32(value);
            if (!parsed || *parsed == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN behavior edge 'from' must be a positive integer.");
            }
            pending.from_node_id = *parsed;
            pending.has_from     = true;
            return {};
        }
        if (key == "to") {
            auto parsed = parseUint32(value);
            if (!parsed || *parsed == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN behavior edge 'to' must be a positive integer.");
            }
            pending.to_node_id = *parsed;
            pending.has_to     = true;
            return {};
        }
        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unknown ARUCSN behavior edge property key.");
    }
}

namespace aru::engine {
    std::string serializeSceneToArucsn(const Scene& scene, std::string_view scene_name) {
        auto out = std::string{};
        out.reserve(512u + scene.entityCount() * 256u);

        out.append(arucsn_header);
        out.push_back('\n');
        out.append("[scene]\n");
        out.append("name = ");
        out.append(sanitizeSingleLine(scene_name));
        out.push_back('\n');

        for (const auto id : scene.entities()) {
            const auto uid = scene.entityUid(id);
            if (uid == 0u) {
                continue;
            }

            out.append("\n[entity ");
            out.append(std::to_string(uid));
            out.append("]\n");

            const auto* name_comp = scene.names().get(id);
            out.append("name = ");
            out.append(sanitizeSingleLine((name_comp != nullptr) ? name_comp->name : std::string_view{"Entity"}));
            out.push_back('\n');

            if (const auto* tr = scene.transforms().get(id)) {
                const auto parent_uid = scene.entityUid(tr->parent);
                out.append("parent = ");
                out.append(std::to_string(parent_uid));
                out.push_back('\n');

                out.append("transform.pos = ");
                appendVec3(out, tr->position);
                out.push_back('\n');

                out.append("transform.rot = ");
                appendVec3(out, tr->rotation_euler);
                out.push_back('\n');

                out.append("transform.scale = ");
                appendVec3(out, tr->scale);
                out.push_back('\n');
            }

            if (const auto* mesh = scene.meshRenderers().get(id)) {
                out.append("mesh.kind = ");
                out.append(primitiveMeshKindName(mesh->mesh_kind));
                out.push_back('\n');

                out.append("mesh.color = ");
                appendVec4(out, mesh->color);
                out.push_back('\n');

                out.append("mesh.rimColor = ");
                appendVec4(out, mesh->rim_color);
                out.push_back('\n');

                out.append("mesh.rimPower = ");
                appendFloat(out, mesh->rim_power);
                out.push_back('\n');

                out.append("mesh.visible = ");
                appendBool(out, mesh->visible);
                out.push_back('\n');

                out.append("mesh.spinSpeed = ");
                appendFloat(out, mesh->spin_speed);
                out.push_back('\n');
            }

            if (const auto* sprite = scene.spriteRenderers().get(id)) {
                out.append("sprite.size = ");
                appendVec2(out, sprite->size);
                out.push_back('\n');

                out.append("sprite.origin = ");
                appendVec2(out, sprite->origin);
                out.push_back('\n');

                out.append("sprite.color = ");
                appendVec4(out, sprite->color);
                out.push_back('\n');

                out.append("sprite.sortLayer = ");
                appendFloat(out, sprite->sort_layer);
                out.push_back('\n');

                out.append("sprite.useIcon = ");
                appendBool(out, sprite->use_icon_texture);
                out.push_back('\n');

                out.append("sprite.visible = ");
                appendBool(out, sprite->visible);
                out.push_back('\n');
            }

            if (const auto* camera = scene.cameras().get(id)) {
                out.append("camera.fovY = ");
                appendFloat(out, camera->fov_y_radians);
                out.push_back('\n');

                out.append("camera.near = ");
                appendFloat(out, camera->near_plane);
                out.push_back('\n');

                out.append("camera.far = ");
                appendFloat(out, camera->far_plane);
                out.push_back('\n');

                out.append("camera.primary = ");
                appendBool(out, camera->primary);
                out.push_back('\n');
            }

            if (const auto* light = scene.lights().get(id)) {
                out.append("light.dir = ");
                appendVec3(out, light->direction);
                out.push_back('\n');

                out.append("light.intensity = ");
                appendFloat(out, light->intensity);
                out.push_back('\n');

                out.append("light.sky = ");
                appendVec4(out, light->sky_color);
                out.push_back('\n');

                out.append("light.ground = ");
                appendVec4(out, light->ground_color);
                out.push_back('\n');

                out.append("light.enabled = ");
                appendBool(out, light->enabled);
                out.push_back('\n');
            }

            if (const auto* col = scene.get<ColliderComponent>(id)) {
                out.append("collider.shape = ");
                out.append(colliderShapeName(col->shape));
                out.push_back('\n');

                out.append("collider.offset = ");
                appendVec3(out, col->offset);
                out.push_back('\n');

                out.append("collider.extents = ");
                appendVec3(out, col->half_extents);
                out.push_back('\n');

                out.append("collider.radius = ");
                appendFloat(out, col->radius);
                out.push_back('\n');

                out.append("collider.layer = ");
                out.append(std::to_string(col->layer_mask));
                out.push_back('\n');

                out.append("collider.mask = ");
                out.append(std::to_string(col->collide_mask));
                out.push_back('\n');

                out.append("collider.trigger = ");
                appendBool(out, col->is_trigger);
                out.push_back('\n');

                out.append("collider.enabled = ");
                appendBool(out, col->enabled);
                out.push_back('\n');
            }
        }

        const auto& behavior = scene.behaviorGraph();
        for (const auto& node : behavior.nodes()) {
            if (node.id == 0u) {
                continue;
            }
            out.append("\n[behavior_node ");
            out.append(std::to_string(node.id));
            out.append("]\n");

            out.append("kind = ");
            out.append(behaviorNodeKindName(node.kind));
            out.push_back('\n');

            out.append("target = ");
            out.append(std::to_string(node.target_entity_uid));
            out.push_back('\n');

            out.append("key = ");
            out.append(behaviorKeyName(node.key));
            out.push_back('\n');

            out.append("vec = ");
            appendVec3(out, node.vec_param);
            out.push_back('\n');

            out.append("color = ");
            appendVec4(out, node.color_param);
            out.push_back('\n');

            out.append("scalarA = ");
            appendFloat(out, node.scalar_a);
            out.push_back('\n');

            out.append("scalarB = ");
            appendFloat(out, node.scalar_b);
            out.push_back('\n');

            out.append("pos = ");
            appendVec2(out, node.editor_position);
            out.push_back('\n');

            out.append("enabled = ");
            appendBool(out, node.enabled);
            out.push_back('\n');
        }

        for (const auto& edge : behavior.edges()) {
            out.append("\n[behavior_edge]\n");
            out.append("from = ");
            out.append(std::to_string(edge.from_node_id));
            out.push_back('\n');

            out.append("to = ");
            out.append(std::to_string(edge.to_node_id));
            out.push_back('\n');
        }

        return out;
    }

    aru::base::Result<void> deserializeSceneFromArucsn(
        std::string_view text,
        Scene&           out_scene,
        std::string*     out_scene_name
    ) {
        auto temp_scene            = Scene{};
        auto parsed_scene_name     = std::string{"Untitled"};
        auto parent_links          = std::vector<PendingParentLink>{};
        auto pending_edges         = std::vector<BehaviorEdge>{};
        auto pending_entity        = PendingEntityData{};
        auto pending_behavior_node = PendingBehaviorNodeData{};
        auto pending_behavior_edge = PendingBehaviorEdgeData{};
        auto section               = SectionKind::None;
        auto saw_header            = false;
        auto cursor                = size_t{0u};

        const auto commit_pending_section = [&]() -> aru::base::Result<void> {
            commitPendingEntity(temp_scene, pending_entity, parent_links);
            auto node_res = commitPendingBehaviorNode(temp_scene, pending_behavior_node);
            if (!node_res) {
                return node_res;
            }
            return commitPendingBehaviorEdge(pending_behavior_edge, pending_edges);
        };

        while (cursor < text.size()) {
            const auto line_end = text.find('\n', cursor);
            const auto raw_line = (line_end == std::string_view::npos)
                ? text.substr(cursor)
                : text.substr(cursor, line_end - cursor);
            cursor = (line_end == std::string_view::npos) ? text.size() : (line_end + 1u);

            const auto line = trimView(raw_line);
            if (line.empty() || line.front() == '#') {
                continue;
            }

            if (!saw_header) {
                if (line != arucsn_header) {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid or missing ARUCSN 1 header.");
                }
                saw_header = true;
                continue;
            }

            if (line.front() == '[') {
                if (line.back() != ']') {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Malformed ARUCSN section header.");
                }
                auto commit_res = commit_pending_section();
                if (!commit_res) {
                    return commit_res;
                }

                const auto header = trimView(line.substr(1u, line.size() - 2u));
                if (header == "scene") {
                    section = SectionKind::Scene;
                    continue;
                }

                constexpr auto entity_prefix = std::string_view{"entity "};
                if (header.starts_with(entity_prefix)) {
                    auto uid_result = parseUint64(header.substr(entity_prefix.size()));
                    if (!uid_result || *uid_result == 0u) {
                        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN entity UID must be a positive integer.");
                    }
                    if (temp_scene.findEntityByUid(*uid_result).isValid()) {
                        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN contains duplicate entity UID.");
                    }
                    pending_entity    = PendingEntityData{};
                    pending_entity.id = temp_scene.createEntityWithUid(*uid_result, "Entity");
                    section           = SectionKind::Entity;
                    continue;
                }

                constexpr auto behavior_node_prefix = std::string_view{"behavior_node "};
                if (header.starts_with(behavior_node_prefix)) {
                    auto node_id_result = parseUint32(header.substr(behavior_node_prefix.size()));
                    if (!node_id_result || *node_id_result == 0u) {
                        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN behavior node ID must be a positive integer.");
                    }
                    if (temp_scene.behaviorGraph().findNode(*node_id_result) != nullptr) {
                        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN contains duplicate behavior node ID.");
                    }
                    pending_behavior_node         = PendingBehaviorNodeData{};
                    pending_behavior_node.active  = true;
                    pending_behavior_node.node.id = *node_id_result;
                    section                       = SectionKind::BehaviorNode;
                    continue;
                }

                if (header == "behavior_edge") {
                    pending_behavior_edge        = PendingBehaviorEdgeData{};
                    pending_behavior_edge.active = true;
                    section                      = SectionKind::BehaviorEdge;
                    continue;
                }

                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unknown ARUCSN section name.");
            }

            const auto eq_pos = line.find('=');
            if (eq_pos == std::string_view::npos) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Malformed ARUCSN key-value line.");
            }
            const auto key   = trimView(line.substr(0u, eq_pos));
            const auto value = trimView(line.substr(eq_pos + 1u));

            if (section == SectionKind::Scene) {
                if (key == "name") {
                    parsed_scene_name = sanitizeSingleLine(value);
                }
                else {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unknown ARUCSN [scene] property key.");
                }
            }
            else if (section == SectionKind::Entity) {
                auto apply_result = applyEntityProperty(temp_scene, pending_entity, key, value);
                if (!apply_result) {
                    return apply_result;
                }
            }
            else if (section == SectionKind::BehaviorNode) {
                auto apply_result = applyBehaviorNodeProperty(pending_behavior_node, key, value);
                if (!apply_result) {
                    return apply_result;
                }
            }
            else if (section == SectionKind::BehaviorEdge) {
                auto apply_result = applyBehaviorEdgeProperty(pending_behavior_edge, key, value);
                if (!apply_result) {
                    return apply_result;
                }
            }
            else {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN property appeared outside any section.");
            }
        }

        if (!saw_header) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN content is empty.");
        }

        auto final_commit_res = commit_pending_section();
        if (!final_commit_res) {
            return final_commit_res;
        }

        for (const auto& link : parent_links) {
            const auto parent_id = temp_scene.findEntityByUid(link.parent_uid);
            if (!parent_id.isValid()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN references a missing parent entity UID.");
            }
            if (!temp_scene.setParent(link.child, parent_id)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN parent hierarchy is invalid or cyclic.");
            }
        }

        for (const auto& edge : pending_edges) {
            if (!temp_scene.behaviorGraph().connect(edge.from_node_id, edge.to_node_id)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN behavior edge is invalid, duplicate, or cyclic.");
            }
        }

        out_scene.swap(temp_scene);
        if (out_scene_name != nullptr) {
            *out_scene_name = std::move(parsed_scene_name);
        }
        return {};
    }

    aru::base::Result<void> saveSceneFile(
        const Scene&     scene,
        std::string_view file_path,
        std::string_view scene_name
    ) {
        if (file_path.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Scene file path must not be empty.");
        }

        const auto path_str = std::string{file_path};
        auto       out      = std::ofstream{path_str, std::ios::binary | std::ios::trunc};
        if (!out.is_open()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to open scene file for writing.");
        }

        const auto serialized = serializeSceneToArucsn(scene, scene_name);
        out.write(serialized.data(), static_cast<std::streamsize>(serialized.size()));
        out.flush();
        if (!out.good()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to write complete scene file.");
        }
        return {};
    }

    aru::base::Result<void> loadSceneFile(
        std::string_view file_path,
        Scene&           out_scene,
        std::string*     out_scene_name
    ) {
        if (file_path.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Scene file path must not be empty.");
        }

        const auto path_str = std::string{file_path};
        auto       in       = std::ifstream{path_str, std::ios::binary | std::ios::ate};
        if (!in.is_open()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to open scene file for reading.");
        }

        const auto end_pos = in.tellg();
        if (end_pos < 0) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to determine scene file size.");
        }

        const auto file_size = static_cast<size_t>(end_pos);
        in.seekg(0, std::ios::beg);
        if (!in.good()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to rewind scene file stream.");
        }

        auto content = std::string(file_size, '\0');
        if (file_size > 0u) {
            in.read(content.data(), static_cast<std::streamsize>(file_size));
            if (in.bad() || static_cast<size_t>(in.gcount()) != file_size) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to read complete scene file.");
            }
        }

        return deserializeSceneFromArucsn(content, out_scene, out_scene_name);
    }
}
