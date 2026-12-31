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
import :Serializer;

namespace {
    inline constexpr std::string_view arucsnHeader = "ARUCSN 1";

    enum class SectionKind : uint32_t {
        None         = 0,
        Scene        = 1,
        Entity       = 2,
        BehaviorNode = 3,
        BehaviorEdge = 4
    };

    struct PendingBehaviorEdgeData {
        bool     active{false};
        bool     hasFrom{false};
        bool     hasTo{false};
        uint32_t fromNodeId{0u};
        uint32_t toNodeId{0u};
    };

    struct PendingBehaviorNodeData {
        bool                      active{false};
        aru::engine::BehaviorNode node{};
    };

    struct PendingParentLink {
        aru::engine::EntityId child{};
        uint64_t              parentUid{0u};
    };

    struct PendingEntityData {
        aru::engine::EntityId                               id{};
        bool                                                hasMesh{false};
        bool                                                hasSprite{false};
        bool                                                hasCamera{false};
        bool                                                hasLight{false};
        aru::engine::MeshRendererComponent                  mesh{};
        aru::engine::SpriteRendererComponent                sprite{};
        aru::engine::CameraComponent                        camera{};
        aru::engine::LightComponent                         light{};
        uint64_t                                            parentUid{0u};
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
        std::string out{};
        out.reserve(sv.size());
        for (const char ch : sv) {
            if (ch != '\r' && ch != '\n') {
                out.push_back(ch);
            }
        }
        return out;
    }

    void appendFloat(std::string& out, float value) {
        const float safe = std::isfinite(value) ? value : 0.0f;
        std::array<char, 32> buf{};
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
        const std::string_view token = trimView(raw);
        if (token.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN integer value is empty.");
        }
        uint64_t    value = 0u;
        const char* begin = token.data();
        const char* end   = token.data() + token.size();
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
        const std::string_view token = trimView(raw);
        if (token.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN float value is empty.");
        }
        float       value = 0.0f;
        const char* begin = token.data();
        const char* end   = token.data() + token.size();
        const auto [ptr, ec] = std::from_chars(begin, end, value);
        if (ec != std::errc{} || ptr != end || !std::isfinite(value)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN float value is invalid or non-finite.");
        }
        return value;
    }

    [[nodiscard]] aru::base::Result<bool> parseBool(std::string_view raw) {
        const std::string_view token = trimView(raw);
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
        std::array<float, N> result{};
        std::string_view     remaining = raw;
        for (size_t i = 0u; i < N; ++i) {
            const size_t commaPos = remaining.find(',');
            if (i + 1u < N && commaPos == std::string_view::npos) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN vector has too few components.");
            }
            if (i + 1u == N && commaPos != std::string_view::npos) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN vector has too many components.");
            }

            const std::string_view part = (commaPos == std::string_view::npos) ? remaining : remaining.substr(0u, commaPos);
            auto parsed                 = parseFloat(part);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            result[i] = *parsed;

            if (commaPos != std::string_view::npos) {
                remaining.remove_prefix(commaPos + 1u);
            }
        }
        return result;
    }

    [[nodiscard]] aru::base::Result<aru::engine::PrimitiveMeshKind> parseMeshKindStrict(std::string_view raw) {
        const std::string_view token = trimView(raw);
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
        std::vector<PendingParentLink>& parentLinks
    ) {
        if (!pending.id.isValid()) {
            return;
        }
        if (pending.hasMesh) {
            static_cast<void>(scene.addMeshRenderer(pending.id, pending.mesh));
        }
        if (pending.hasSprite) {
            static_cast<void>(scene.addSpriteRenderer(pending.id, pending.sprite));
        }
        if (pending.hasCamera) {
            static_cast<void>(scene.addCamera(pending.id, pending.camera));
        }
        if (pending.hasLight) {
            static_cast<void>(scene.addLight(pending.id, pending.light));
        }
        if (pending.parentUid != 0u) {
            parentLinks.push_back(PendingParentLink{
                .child     = pending.id,
                .parentUid = pending.parentUid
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
            pending.parentUid = *parsed;
            return {};
        }
        if (key == "transform.pos") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            if (aru::engine::TransformComponent* tr = scene.transforms().get(pending.id)) {
                tr->position = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            }
            return {};
        }
        if (key == "transform.rot") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            if (aru::engine::TransformComponent* tr = scene.transforms().get(pending.id)) {
                tr->rotationEuler = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            }
            return {};
        }
        if (key == "transform.scale") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            if (aru::engine::TransformComponent* tr = scene.transforms().get(pending.id)) {
                tr->scale = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            }
            return {};
        }
        if (key == "mesh.kind") {
            auto parsed = parseMeshKindStrict(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasMesh       = true;
            pending.mesh.meshKind = *parsed;
            return {};
        }
        if (key == "mesh.color") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasMesh    = true;
            pending.mesh.color = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "mesh.rimColor") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasMesh       = true;
            pending.mesh.rimColor = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "mesh.rimPower") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasMesh       = true;
            pending.mesh.rimPower = *parsed;
            return {};
        }
        if (key == "mesh.visible") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasMesh      = true;
            pending.mesh.visible = *parsed;
            return {};
        }
        if (key == "mesh.spinSpeed") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasMesh        = true;
            pending.mesh.spinSpeed = *parsed;
            return {};
        }
        if (key == "sprite.size") {
            auto parsed = parseFloatTuple<2>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasSprite   = true;
            pending.sprite.size = {(*parsed)[0], (*parsed)[1]};
            return {};
        }
        if (key == "sprite.origin") {
            auto parsed = parseFloatTuple<2>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasSprite     = true;
            pending.sprite.origin = {(*parsed)[0], (*parsed)[1]};
            return {};
        }
        if (key == "sprite.color") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasSprite    = true;
            pending.sprite.color = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "sprite.sortLayer") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasSprite        = true;
            pending.sprite.sortLayer = *parsed;
            return {};
        }
        if (key == "sprite.useIcon") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasSprite             = true;
            pending.sprite.useIconTexture = *parsed;
            return {};
        }
        if (key == "sprite.visible") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasSprite      = true;
            pending.sprite.visible = *parsed;
            return {};
        }
        if (key == "camera.fovY") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasCamera          = true;
            pending.camera.fovYRadians = *parsed;
            return {};
        }
        if (key == "camera.near") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasCamera        = true;
            pending.camera.nearPlane = *parsed;
            return {};
        }
        if (key == "camera.far") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasCamera       = true;
            pending.camera.farPlane = *parsed;
            return {};
        }
        if (key == "camera.primary") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasCamera      = true;
            pending.camera.primary = *parsed;
            return {};
        }
        if (key == "light.dir") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasLight        = true;
            pending.light.direction = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            return {};
        }
        if (key == "light.intensity") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasLight        = true;
            pending.light.intensity = *parsed;
            return {};
        }
        if (key == "light.sky") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasLight       = true;
            pending.light.skyColor = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "light.ground") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasLight          = true;
            pending.light.groundColor = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "light.enabled") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.hasLight      = true;
            pending.light.enabled = *parsed;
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
        PendingBehaviorEdgeData&                  pending,
        std::vector<aru::engine::BehaviorEdge>&   pendingEdges
    ) {
        if (!pending.active) {
            return {};
        }
        if (!pending.hasFrom || !pending.hasTo || pending.fromNodeId == 0u || pending.toNodeId == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN [behavior_edge] requires positive 'from' and 'to' node IDs.");
        }
        pendingEdges.push_back(aru::engine::BehaviorEdge{
            .fromNodeId = pending.fromNodeId,
            .toNodeId   = pending.toNodeId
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
            aru::engine::BehaviorNodeKind kind = aru::engine::BehaviorNodeKind::OnTick;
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
            pending.node.targetEntityUid = *parsed;
            return {};
        }
        if (key == "key") {
            aru::windowing::KeyCode parsedKey = aru::windowing::KeyCode::Space;
            if (!aru::engine::tryParseBehaviorKey(trimView(value), parsedKey)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN behavior node key is unknown.");
            }
            pending.node.key = parsedKey;
            return {};
        }
        if (key == "vec") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.node.vecParam = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            return {};
        }
        if (key == "color") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.node.colorParam = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "scalarA") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.node.scalarA = *parsed;
            return {};
        }
        if (key == "scalarB") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.node.scalarB = *parsed;
            return {};
        }
        if (key == "pos") {
            auto parsed = parseFloatTuple<2>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.node.editorPosition = {(*parsed)[0], (*parsed)[1]};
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
            pending.fromNodeId = *parsed;
            pending.hasFrom    = true;
            return {};
        }
        if (key == "to") {
            auto parsed = parseUint32(value);
            if (!parsed || *parsed == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN behavior edge 'to' must be a positive integer.");
            }
            pending.toNodeId = *parsed;
            pending.hasTo    = true;
            return {};
        }
        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unknown ARUCSN behavior edge property key.");
    }
}

namespace aru::engine {
    std::string serializeSceneToArucsn(const Scene& scene, std::string_view sceneName) {
        std::string out{};
        out.reserve(512u + scene.entityCount() * 256u);

        out.append(arucsnHeader);
        out.push_back('\n');
        out.append("[scene]\n");
        out.append("name = ");
        out.append(sanitizeSingleLine(sceneName));
        out.push_back('\n');

        for (const EntityId id : scene.entities()) {
            const uint64_t uid = scene.entityUid(id);
            if (uid == 0u) {
                continue;
            }

            out.append("\n[entity ");
            out.append(std::to_string(uid));
            out.append("]\n");

            const NameComponent* nameComp = scene.names().get(id);
            out.append("name = ");
            out.append(sanitizeSingleLine((nameComp != nullptr) ? nameComp->name : std::string_view{"Entity"}));
            out.push_back('\n');

            if (const TransformComponent* tr = scene.transforms().get(id)) {
                const uint64_t parentUid = scene.entityUid(tr->parent);
                out.append("parent = ");
                out.append(std::to_string(parentUid));
                out.push_back('\n');

                out.append("transform.pos = ");
                appendVec3(out, tr->position);
                out.push_back('\n');

                out.append("transform.rot = ");
                appendVec3(out, tr->rotationEuler);
                out.push_back('\n');

                out.append("transform.scale = ");
                appendVec3(out, tr->scale);
                out.push_back('\n');
            }

            if (const MeshRendererComponent* mesh = scene.meshRenderers().get(id)) {
                out.append("mesh.kind = ");
                out.append(primitiveMeshKindName(mesh->meshKind));
                out.push_back('\n');

                out.append("mesh.color = ");
                appendVec4(out, mesh->color);
                out.push_back('\n');

                out.append("mesh.rimColor = ");
                appendVec4(out, mesh->rimColor);
                out.push_back('\n');

                out.append("mesh.rimPower = ");
                appendFloat(out, mesh->rimPower);
                out.push_back('\n');

                out.append("mesh.visible = ");
                appendBool(out, mesh->visible);
                out.push_back('\n');

                out.append("mesh.spinSpeed = ");
                appendFloat(out, mesh->spinSpeed);
                out.push_back('\n');
            }

            if (const SpriteRendererComponent* sprite = scene.spriteRenderers().get(id)) {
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
                appendFloat(out, sprite->sortLayer);
                out.push_back('\n');

                out.append("sprite.useIcon = ");
                appendBool(out, sprite->useIconTexture);
                out.push_back('\n');

                out.append("sprite.visible = ");
                appendBool(out, sprite->visible);
                out.push_back('\n');
            }

            if (const CameraComponent* camera = scene.cameras().get(id)) {
                out.append("camera.fovY = ");
                appendFloat(out, camera->fovYRadians);
                out.push_back('\n');

                out.append("camera.near = ");
                appendFloat(out, camera->nearPlane);
                out.push_back('\n');

                out.append("camera.far = ");
                appendFloat(out, camera->farPlane);
                out.push_back('\n');

                out.append("camera.primary = ");
                appendBool(out, camera->primary);
                out.push_back('\n');
            }

            if (const LightComponent* light = scene.lights().get(id)) {
                out.append("light.dir = ");
                appendVec3(out, light->direction);
                out.push_back('\n');

                out.append("light.intensity = ");
                appendFloat(out, light->intensity);
                out.push_back('\n');

                out.append("light.sky = ");
                appendVec4(out, light->skyColor);
                out.push_back('\n');

                out.append("light.ground = ");
                appendVec4(out, light->groundColor);
                out.push_back('\n');

                out.append("light.enabled = ");
                appendBool(out, light->enabled);
                out.push_back('\n');
            }
        }

        const BehaviorGraph& behavior = scene.behaviorGraph();
        for (const BehaviorNode& node : behavior.nodes()) {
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
            out.append(std::to_string(node.targetEntityUid));
            out.push_back('\n');

            out.append("key = ");
            out.append(behaviorKeyName(node.key));
            out.push_back('\n');

            out.append("vec = ");
            appendVec3(out, node.vecParam);
            out.push_back('\n');

            out.append("color = ");
            appendVec4(out, node.colorParam);
            out.push_back('\n');

            out.append("scalarA = ");
            appendFloat(out, node.scalarA);
            out.push_back('\n');

            out.append("scalarB = ");
            appendFloat(out, node.scalarB);
            out.push_back('\n');

            out.append("pos = ");
            appendVec2(out, node.editorPosition);
            out.push_back('\n');

            out.append("enabled = ");
            appendBool(out, node.enabled);
            out.push_back('\n');
        }

        for (const BehaviorEdge& edge : behavior.edges()) {
            out.append("\n[behavior_edge]\n");
            out.append("from = ");
            out.append(std::to_string(edge.fromNodeId));
            out.push_back('\n');

            out.append("to = ");
            out.append(std::to_string(edge.toNodeId));
            out.push_back('\n');
        }

        return out;
    }

    aru::base::Result<void> deserializeSceneFromArucsn(
        std::string_view text,
        Scene&           outScene,
        std::string*     outSceneName
    ) {
        Scene                          tempScene{};
        std::string                    parsedSceneName{"Untitled"};
        std::vector<PendingParentLink> parentLinks{};
        std::vector<BehaviorEdge>      pendingEdges{};
        PendingEntityData              pendingEntity{};
        PendingBehaviorNodeData        pendingBehaviorNode{};
        PendingBehaviorEdgeData        pendingBehaviorEdge{};
        SectionKind                    section    = SectionKind::None;
        bool                           sawHeader  = false;
        size_t                         cursor     = 0u;

        const auto commitPendingSection = [&]() -> aru::base::Result<void> {
            commitPendingEntity(tempScene, pendingEntity, parentLinks);
            auto nodeRes = commitPendingBehaviorNode(tempScene, pendingBehaviorNode);
            if (!nodeRes) {
                return nodeRes;
            }
            return commitPendingBehaviorEdge(pendingBehaviorEdge, pendingEdges);
        };

        while (cursor < text.size()) {
            const size_t           lineEnd = text.find('\n', cursor);
            const std::string_view rawLine = (lineEnd == std::string_view::npos)
                ? text.substr(cursor)
                : text.substr(cursor, lineEnd - cursor);
            cursor = (lineEnd == std::string_view::npos) ? text.size() : (lineEnd + 1u);

            const std::string_view line = trimView(rawLine);
            if (line.empty() || line.front() == '#') {
                continue;
            }

            if (!sawHeader) {
                if (line != arucsnHeader) {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid or missing ARUCSN 1 header.");
                }
                sawHeader = true;
                continue;
            }

            if (line.front() == '[') {
                if (line.back() != ']') {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Malformed ARUCSN section header.");
                }
                auto commitRes = commitPendingSection();
                if (!commitRes) {
                    return commitRes;
                }

                const std::string_view header = trimView(line.substr(1u, line.size() - 2u));
                if (header == "scene") {
                    section = SectionKind::Scene;
                    continue;
                }

                constexpr std::string_view entityPrefix = "entity ";
                if (header.starts_with(entityPrefix)) {
                    auto uidResult = parseUint64(header.substr(entityPrefix.size()));
                    if (!uidResult || *uidResult == 0u) {
                        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN entity UID must be a positive integer.");
                    }
                    if (tempScene.findEntityByUid(*uidResult).isValid()) {
                        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN contains duplicate entity UID.");
                    }
                    pendingEntity    = PendingEntityData{};
                    pendingEntity.id = tempScene.createEntityWithUid(*uidResult, "Entity");
                    section          = SectionKind::Entity;
                    continue;
                }

                constexpr std::string_view behaviorNodePrefix = "behavior_node ";
                if (header.starts_with(behaviorNodePrefix)) {
                    auto nodeIdResult = parseUint32(header.substr(behaviorNodePrefix.size()));
                    if (!nodeIdResult || *nodeIdResult == 0u) {
                        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN behavior node ID must be a positive integer.");
                    }
                    if (tempScene.behaviorGraph().findNode(*nodeIdResult) != nullptr) {
                        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN contains duplicate behavior node ID.");
                    }
                    pendingBehaviorNode         = PendingBehaviorNodeData{};
                    pendingBehaviorNode.active  = true;
                    pendingBehaviorNode.node.id = *nodeIdResult;
                    section                     = SectionKind::BehaviorNode;
                    continue;
                }

                if (header == "behavior_edge") {
                    pendingBehaviorEdge        = PendingBehaviorEdgeData{};
                    pendingBehaviorEdge.active = true;
                    section                    = SectionKind::BehaviorEdge;
                    continue;
                }

                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unknown ARUCSN section name.");
            }

            const size_t eqPos = line.find('=');
            if (eqPos == std::string_view::npos) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Malformed ARUCSN key-value line.");
            }
            const std::string_view key   = trimView(line.substr(0u, eqPos));
            const std::string_view value = trimView(line.substr(eqPos + 1u));

            if (section == SectionKind::Scene) {
                if (key == "name") {
                    parsedSceneName = sanitizeSingleLine(value);
                }
                else {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unknown ARUCSN [scene] property key.");
                }
            }
            else if (section == SectionKind::Entity) {
                auto applyResult = applyEntityProperty(tempScene, pendingEntity, key, value);
                if (!applyResult) {
                    return applyResult;
                }
            }
            else if (section == SectionKind::BehaviorNode) {
                auto applyResult = applyBehaviorNodeProperty(pendingBehaviorNode, key, value);
                if (!applyResult) {
                    return applyResult;
                }
            }
            else if (section == SectionKind::BehaviorEdge) {
                auto applyResult = applyBehaviorEdgeProperty(pendingBehaviorEdge, key, value);
                if (!applyResult) {
                    return applyResult;
                }
            }
            else {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN property appeared outside any section.");
            }
        }

        if (!sawHeader) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN content is empty.");
        }

        auto finalCommitRes = commitPendingSection();
        if (!finalCommitRes) {
            return finalCommitRes;
        }

        for (const PendingParentLink& link : parentLinks) {
            const EntityId parentId = tempScene.findEntityByUid(link.parentUid);
            if (!parentId.isValid()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN references a missing parent entity UID.");
            }
            if (!tempScene.setParent(link.child, parentId)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN parent hierarchy is invalid or cyclic.");
            }
        }

        for (const BehaviorEdge& edge : pendingEdges) {
            if (!tempScene.behaviorGraph().connect(edge.fromNodeId, edge.toNodeId)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN behavior edge is invalid, duplicate, or cyclic.");
            }
        }

        outScene.swap(tempScene);
        if (outSceneName != nullptr) {
            *outSceneName = std::move(parsedSceneName);
        }
        return {};
    }

    aru::base::Result<void> saveSceneFile(
        const Scene&     scene,
        std::string_view filePath,
        std::string_view sceneName
    ) {
        if (filePath.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Scene file path must not be empty.");
        }

        const std::string pathStr{filePath};
        std::ofstream     out{pathStr, std::ios::binary | std::ios::trunc};
        if (!out.is_open()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to open scene file for writing.");
        }

        const std::string serialized = serializeSceneToArucsn(scene, sceneName);
        out.write(serialized.data(), static_cast<std::streamsize>(serialized.size()));
        out.flush();
        if (!out.good()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to write complete scene file.");
        }
        return {};
    }

    aru::base::Result<void> loadSceneFile(
        std::string_view filePath,
        Scene&           outScene,
        std::string*     outSceneName
    ) {
        if (filePath.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Scene file path must not be empty.");
        }

        const std::string pathStr{filePath};
        std::ifstream     in{pathStr, std::ios::binary | std::ios::ate};
        if (!in.is_open()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to open scene file for reading.");
        }

        const std::streampos endPos = in.tellg();
        if (endPos < 0) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to determine scene file size.");
        }

        const auto fileSize = static_cast<size_t>(endPos);
        in.seekg(0, std::ios::beg);
        if (!in.good()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to rewind scene file stream.");
        }

        std::string content(fileSize, '\0');
        if (fileSize > 0u) {
            in.read(content.data(), static_cast<std::streamsize>(fileSize));
            if (in.bad() || static_cast<size_t>(in.gcount()) != fileSize) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to read complete scene file.");
            }
        }

        return deserializeSceneFromArucsn(content, outScene, outSceneName);
    }
}