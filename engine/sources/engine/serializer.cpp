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
import :Components;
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
        aru::engine::EntityId                  id{};
        bool                                   has_mesh{false};
        bool                                   has_sprite{false};
        bool                                   has_camera{false};
        bool                                   has_light{false};
        bool                                   has_collider{false};
        bool                                   has_point_light{false};
        bool                                   has_material{false};
        bool                                   has_model{false};
        bool                                   has_sprite_anim{false};
        bool                                   has_tilemap{false};
        bool                                   has_particle{false};
        bool                                   has_audio{false};
        bool                                   has_camera_rig{false};
        aru::engine::MeshRendererComponent     mesh{};
        aru::engine::SpriteRendererComponent   sprite{};
        aru::engine::CameraComponent           camera{};
        aru::engine::LightComponent            light{};
        aru::engine::ColliderComponent         collider{};
        aru::engine::PointLightComponent       point_light{};
        aru::engine::MeshMaterialComponent     material{};
        aru::engine::ModelComponent            model{};
        aru::engine::SpriteAnimComponent       sprite_anim{};
        aru::engine::TilemapComponent          tilemap{};
        aru::engine::ParticleEmitterComponent  particle{};
        aru::engine::AudioSourceComponent      audio{};
        aru::engine::CameraRigComponent        camera_rig{};
        uint64_t                               parent_uid{0u};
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

    void appendUint32List(std::string& out, const std::vector<uint32_t>& values) {
        for (auto i = size_t{0u}; i < values.size(); ++i) {
            if (i > 0u) {
                out.append(", ");
            }
            out.append(std::to_string(values[i]));
        }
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

    [[nodiscard]] aru::base::Result<std::vector<uint32_t>> parseUint32List(std::string_view raw, size_t max_count) {
        auto       out       = std::vector<uint32_t>{};
        auto       remaining = trimView(raw);
        if (remaining.empty()) {
            return out;
        }
        while (true) {
            const auto comma_pos = remaining.find(',');
            const auto part      = (comma_pos == std::string_view::npos) ? remaining : remaining.substr(0u, comma_pos);
            auto       parsed    = parseUint32(part);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            if (out.size() >= max_count) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN integer list exceeds maximum allowed count.");
            }
            out.push_back(*parsed);
            if (comma_pos == std::string_view::npos) {
                break;
            }
            remaining.remove_prefix(comma_pos + 1u);
        }
        return out;
    }

    [[nodiscard]] aru::base::Result<void> commitPendingEntity(
        aru::engine::Scene&             scene,
        PendingEntityData&              pending,
        std::vector<PendingParentLink>& parent_links
    ) {
        if (!pending.id.isValid()) {
            return {};
        }
        if (pending.has_tilemap) {
            if (pending.tilemap.width > aru::engine::max_tilemap_dimension ||
                pending.tilemap.height > aru::engine::max_tilemap_dimension ||
                static_cast<uint64_t>(pending.tilemap.width) * static_cast<uint64_t>(pending.tilemap.height) > aru::engine::max_tilemap_cells ||
                pending.tilemap.tiles.size() > aru::engine::max_tilemap_cells) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN tilemap dimensions or tile count exceed safety limits.");
            }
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
        if (pending.has_point_light) {
            static_cast<void>(scene.emplace<aru::engine::PointLightComponent>(pending.id, pending.point_light));
        }
        if (pending.has_material) {
            static_cast<void>(scene.emplace<aru::engine::MeshMaterialComponent>(pending.id, std::move(pending.material)));
        }
        if (pending.has_model) {
            static_cast<void>(scene.emplace<aru::engine::ModelComponent>(pending.id, std::move(pending.model)));
        }
        if (pending.has_sprite_anim) {
            static_cast<void>(scene.emplace<aru::engine::SpriteAnimComponent>(pending.id, std::move(pending.sprite_anim)));
        }
        if (pending.has_tilemap) {
            static_cast<void>(scene.emplace<aru::engine::TilemapComponent>(pending.id, std::move(pending.tilemap)));
        }
        if (pending.has_particle) {
            static_cast<void>(scene.emplace<aru::engine::ParticleEmitterComponent>(pending.id, std::move(pending.particle)));
        }
        if (pending.has_audio) {
            static_cast<void>(scene.emplace<aru::engine::AudioSourceComponent>(pending.id, std::move(pending.audio)));
        }
        if (pending.has_camera_rig) {
            static_cast<void>(scene.emplace<aru::engine::CameraRigComponent>(pending.id, pending.camera_rig));
        }
        if (pending.parent_uid != 0u) {
            parent_links.push_back(PendingParentLink{
                .child      = pending.id,
                .parent_uid = pending.parent_uid
            });
        }
        pending = PendingEntityData{};
        return {};
    }

    [[nodiscard]] aru::base::Result<void> applySceneEnvironmentProperty(
        aru::engine::SceneEnvironment& env,
        std::string_view               key,
        std::string_view               value
    ) {
        if (key == "env.clearColor") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.clear_color = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "env.shadowEnabled") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.shadow_enabled = *parsed;
            return {};
        }
        if (key == "env.shadowExtent") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.shadow_ortho_half_extent = *parsed;
            return {};
        }
        if (key == "env.shadowNear") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.shadow_near_plane = *parsed;
            return {};
        }
        if (key == "env.shadowFar") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.shadow_far_plane = *parsed;
            return {};
        }
        if (key == "env.shadowBias") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.shadow_depth_bias = *parsed;
            return {};
        }
        if (key == "env.shadowStrength") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.shadow_strength = *parsed;
            return {};
        }
        if (key == "env.shadowFocus") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.shadow_focus_center = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            return {};
        }
        if (key == "env.postfxEnabled") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.postfx_enabled = *parsed;
            return {};
        }
        if (key == "env.bloomEnabled") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.bloom_enabled = *parsed;
            return {};
        }
        if (key == "env.fxaaEnabled") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.fxaa_enabled = *parsed;
            return {};
        }
        if (key == "env.bloomThreshold") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.bloom_threshold = *parsed;
            return {};
        }
        if (key == "env.bloomKnee") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.bloom_knee = *parsed;
            return {};
        }
        if (key == "env.bloomIntensity") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.bloom_intensity = *parsed;
            return {};
        }
        if (key == "env.exposure") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.exposure = *parsed;
            return {};
        }
        if (key == "env.fxaaSpanMax") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            env.fxaa_span_max = *parsed;
            return {};
        }
        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unknown ARUCSN [scene] property key.");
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

        // PointLightComponent
        if (key == "pointLight.color") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_point_light   = true;
            pending.point_light.color = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            return {};
        }
        if (key == "pointLight.intensity") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_point_light       = true;
            pending.point_light.intensity = *parsed;
            return {};
        }
        if (key == "pointLight.radius") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_point_light    = true;
            pending.point_light.radius = *parsed;
            return {};
        }
        if (key == "pointLight.enabled") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_point_light     = true;
            pending.point_light.enabled = *parsed;
            return {};
        }

        // MeshMaterialComponent
        if (key == "material.albedo") {
            pending.has_material                 = true;
            pending.material.albedo_texture_path = sanitizeSingleLine(value);
            return {};
        }
        if (key == "material.normal") {
            pending.has_material                 = true;
            pending.material.normal_texture_path = sanitizeSingleLine(value);
            return {};
        }
        if (key == "material.roughnessTex") {
            pending.has_material                    = true;
            pending.material.roughness_texture_path = sanitizeSingleLine(value);
            return {};
        }
        if (key == "material.roughness") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_material       = true;
            pending.material.roughness = *parsed;
            return {};
        }
        if (key == "material.metallic") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_material      = true;
            pending.material.metallic = *parsed;
            return {};
        }
        if (key == "material.normalStrength") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_material             = true;
            pending.material.normal_strength = *parsed;
            return {};
        }
        if (key == "material.uvScale") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_material      = true;
            pending.material.uv_scale = *parsed;
            return {};
        }
        if (key == "material.castShadow") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_material         = true;
            pending.material.cast_shadow = *parsed;
            return {};
        }

        // ModelComponent
        if (key == "model.path") {
            pending.has_model        = true;
            pending.model.asset_path = sanitizeSingleLine(value);
            return {};
        }
        if (key == "model.albedo") {
            pending.has_model                 = true;
            pending.model.albedo_texture_path = sanitizeSingleLine(value);
            return {};
        }
        if (key == "model.normal") {
            pending.has_model                 = true;
            pending.model.normal_texture_path = sanitizeSingleLine(value);
            return {};
        }
        if (key == "model.roughnessTex") {
            pending.has_model                    = true;
            pending.model.roughness_texture_path = sanitizeSingleLine(value);
            return {};
        }
        if (key == "model.color") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_model        = true;
            pending.model.base_color = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "model.roughness") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_model       = true;
            pending.model.roughness = *parsed;
            return {};
        }
        if (key == "model.metallic") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_model      = true;
            pending.model.metallic = *parsed;
            return {};
        }
        if (key == "model.normalStrength") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_model             = true;
            pending.model.normal_strength = *parsed;
            return {};
        }
        if (key == "model.uvScale") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_model      = true;
            pending.model.uv_scale = *parsed;
            return {};
        }
        if (key == "model.animClip") {
            auto parsed = parseUint32(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_model                  = true;
            pending.model.animation_clip_index = *parsed;
            return {};
        }
        if (key == "model.animSpeed") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_model             = true;
            pending.model.animation_speed = *parsed;
            return {};
        }
        if (key == "model.animLoop") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_model            = true;
            pending.model.animation_loop = *parsed;
            return {};
        }
        if (key == "model.animPlaying") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_model               = true;
            pending.model.animation_playing = *parsed;
            return {};
        }
        if (key == "model.castShadow") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_model         = true;
            pending.model.cast_shadow = *parsed;
            return {};
        }
        if (key == "model.visible") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_model     = true;
            pending.model.visible = *parsed;
            return {};
        }

        // SpriteAnimComponent
        if (key == "spriteAnim.texture") {
            pending.has_sprite_anim          = true;
            pending.sprite_anim.texture_path = sanitizeSingleLine(value);
            return {};
        }
        if (key == "spriteAnim.columns") {
            auto parsed = parseUint32(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite_anim     = true;
            pending.sprite_anim.columns = *parsed;
            return {};
        }
        if (key == "spriteAnim.rows") {
            auto parsed = parseUint32(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite_anim  = true;
            pending.sprite_anim.rows = *parsed;
            return {};
        }
        if (key == "spriteAnim.insetUv") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite_anim      = true;
            pending.sprite_anim.inset_uv = *parsed;
            return {};
        }
        if (key == "spriteAnim.startFrame") {
            auto parsed = parseUint32(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite_anim         = true;
            pending.sprite_anim.start_frame = *parsed;
            return {};
        }
        if (key == "spriteAnim.frameCount") {
            auto parsed = parseUint32(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite_anim         = true;
            pending.sprite_anim.frame_count = *parsed;
            return {};
        }
        if (key == "spriteAnim.fps") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite_anim = true;
            pending.sprite_anim.fps = *parsed;
            return {};
        }
        if (key == "spriteAnim.playback") {
            auto mode = aru::engine::SpritePlaybackMode::Loop;
            if (!aru::engine::tryParseSpritePlaybackMode(trimView(value), mode)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN spriteAnim.playback value is unknown.");
            }
            pending.has_sprite_anim      = true;
            pending.sprite_anim.playback = mode;
            return {};
        }
        if (key == "spriteAnim.speed") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite_anim   = true;
            pending.sprite_anim.speed = *parsed;
            return {};
        }
        if (key == "spriteAnim.flipX") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite_anim    = true;
            pending.sprite_anim.flip_x = *parsed;
            return {};
        }
        if (key == "spriteAnim.flipY") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite_anim    = true;
            pending.sprite_anim.flip_y = *parsed;
            return {};
        }
        if (key == "spriteAnim.playing") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_sprite_anim     = true;
            pending.sprite_anim.playing = *parsed;
            return {};
        }

        // TilemapComponent
        if (key == "tilemap.texture") {
            pending.has_tilemap          = true;
            pending.tilemap.texture_path = sanitizeSingleLine(value);
            return {};
        }
        if (key == "tilemap.width") {
            auto parsed = parseUint32(value);
            if (!parsed || *parsed > aru::engine::max_tilemap_dimension) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN tilemap.width exceeds limit or is invalid.");
            }
            pending.has_tilemap   = true;
            pending.tilemap.width = *parsed;
            return {};
        }
        if (key == "tilemap.height") {
            auto parsed = parseUint32(value);
            if (!parsed || *parsed > aru::engine::max_tilemap_dimension) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN tilemap.height exceeds limit or is invalid.");
            }
            pending.has_tilemap    = true;
            pending.tilemap.height = *parsed;
            return {};
        }
        if (key == "tilemap.tileSize") {
            auto parsed = parseFloatTuple<2>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_tilemap       = true;
            pending.tilemap.tile_size = {(*parsed)[0], (*parsed)[1]};
            return {};
        }
        if (key == "tilemap.origin") {
            auto parsed = parseFloatTuple<2>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_tilemap    = true;
            pending.tilemap.origin = {(*parsed)[0], (*parsed)[1]};
            return {};
        }
        if (key == "tilemap.atlasCols") {
            auto parsed = parseUint32(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_tilemap           = true;
            pending.tilemap.atlas_columns = *parsed;
            return {};
        }
        if (key == "tilemap.atlasRows") {
            auto parsed = parseUint32(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_tilemap        = true;
            pending.tilemap.atlas_rows = *parsed;
            return {};
        }
        if (key == "tilemap.insetUv") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_tilemap      = true;
            pending.tilemap.inset_uv = *parsed;
            return {};
        }
        if (key == "tilemap.sortLayer") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_tilemap        = true;
            pending.tilemap.sort_layer = *parsed;
            return {};
        }
        if (key == "tilemap.tint") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_tilemap  = true;
            pending.tilemap.tint = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "tilemap.visible") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_tilemap     = true;
            pending.tilemap.visible = *parsed;
            return {};
        }
        if (key == "tilemap.cull") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_tilemap          = true;
            pending.tilemap.frustum_cull = *parsed;
            return {};
        }
        if (key == "tilemap.tiles") {
            auto parsed = parseUint32List(value, aru::engine::max_tilemap_cells);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_tilemap   = true;
            pending.tilemap.tiles = std::move(*parsed);
            return {};
        }

        // ParticleEmitterComponent
        if (key == "particle.texture") {
            pending.has_particle          = true;
            pending.particle.texture_path = sanitizeSingleLine(value);
            return {};
        }
        if (key == "particle.jitter") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle             = true;
            pending.particle.position_jitter = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            return {};
        }
        if (key == "particle.velMin") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle          = true;
            pending.particle.velocity_min = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            return {};
        }
        if (key == "particle.velMax") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle          = true;
            pending.particle.velocity_max = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            return {};
        }
        if (key == "particle.gravity") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle     = true;
            pending.particle.gravity = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            return {};
        }
        if (key == "particle.drag") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle  = true;
            pending.particle.drag = *parsed;
            return {};
        }
        if (key == "particle.colorStart") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle         = true;
            pending.particle.color_start = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "particle.colorEnd") {
            auto parsed = parseFloatTuple<4>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle       = true;
            pending.particle.color_end = {(*parsed)[0], (*parsed)[1], (*parsed)[2], (*parsed)[3]};
            return {};
        }
        if (key == "particle.sizeStart") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle        = true;
            pending.particle.size_start = *parsed;
            return {};
        }
        if (key == "particle.sizeEnd") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle      = true;
            pending.particle.size_end = *parsed;
            return {};
        }
        if (key == "particle.aspect") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle    = true;
            pending.particle.aspect = *parsed;
            return {};
        }
        if (key == "particle.softness") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle      = true;
            pending.particle.softness = *parsed;
            return {};
        }
        if (key == "particle.lifeMin") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle          = true;
            pending.particle.lifetime_min = *parsed;
            return {};
        }
        if (key == "particle.lifeMax") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle          = true;
            pending.particle.lifetime_max = *parsed;
            return {};
        }
        if (key == "particle.rate") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle       = true;
            pending.particle.emit_rate = *parsed;
            return {};
        }
        if (key == "particle.burst") {
            auto parsed = parseUint32(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle         = true;
            pending.particle.burst_count = *parsed;
            return {};
        }
        if (key == "particle.shape") {
            auto shape = aru::engine::ParticleShapeKind::SoftCircle;
            if (!aru::engine::tryParseParticleShapeKind(trimView(value), shape)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN particle.shape value is unknown.");
            }
            pending.has_particle   = true;
            pending.particle.shape = shape;
            return {};
        }
        if (key == "particle.additive") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle      = true;
            pending.particle.additive = *parsed;
            return {};
        }
        if (key == "particle.emitting") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle      = true;
            pending.particle.emitting = *parsed;
            return {};
        }
        if (key == "particle.is2d") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_particle   = true;
            pending.particle.is_2d = *parsed;
            return {};
        }

        // AudioSourceComponent
        if (key == "audio.clip") {
            pending.has_audio       = true;
            pending.audio.clip_path = sanitizeSingleLine(value);
            return {};
        }
        if (key == "audio.volume") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_audio    = true;
            pending.audio.volume = *parsed;
            return {};
        }
        if (key == "audio.pitch") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_audio   = true;
            pending.audio.pitch = *parsed;
            return {};
        }
        if (key == "audio.pan") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_audio = true;
            pending.audio.pan = *parsed;
            return {};
        }
        if (key == "audio.loop") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_audio  = true;
            pending.audio.loop = *parsed;
            return {};
        }
        if (key == "audio.spatial") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_audio     = true;
            pending.audio.spatial = *parsed;
            return {};
        }
        if (key == "audio.playOnStart") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_audio           = true;
            pending.audio.play_on_start = *parsed;
            return {};
        }
        if (key == "audio.bgm") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_audio           = true;
            pending.audio.streaming_bgm = *parsed;
            return {};
        }
        if (key == "audio.minDist") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_audio          = true;
            pending.audio.min_distance = *parsed;
            return {};
        }
        if (key == "audio.maxDist") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_audio          = true;
            pending.audio.max_distance = *parsed;
            return {};
        }
        if (key == "audio.rolloff") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_audio     = true;
            pending.audio.rolloff = *parsed;
            return {};
        }
        if (key == "audio.attenuation") {
            auto model = aru::audio::AttenuationModel::Inverse;
            if (!aru::engine::tryParseAudioAttenuation(trimView(value), model)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN audio.attenuation value is unknown.");
            }
            pending.has_audio         = true;
            pending.audio.attenuation = model;
            return {};
        }

        // CameraRigComponent
        if (key == "cameraRig.mode") {
            auto mode = aru::engine::CameraRigMode::Follow3D;
            if (!aru::engine::tryParseCameraRigMode(trimView(value), mode)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUCSN cameraRig.mode value is unknown.");
            }
            pending.has_camera_rig  = true;
            pending.camera_rig.mode = mode;
            return {};
        }
        if (key == "cameraRig.target") {
            auto parsed = parseUint64(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera_rig               = true;
            pending.camera_rig.target_entity_uid = *parsed;
            return {};
        }
        if (key == "cameraRig.offset") {
            auto parsed = parseFloatTuple<3>(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera_rig           = true;
            pending.camera_rig.target_offset = {(*parsed)[0], (*parsed)[1], (*parsed)[2]};
            return {};
        }
        if (key == "cameraRig.smoothTime") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera_rig         = true;
            pending.camera_rig.smooth_time = *parsed;
            return {};
        }
        if (key == "cameraRig.lookAhead") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera_rig                 = true;
            pending.camera_rig.look_ahead_distance = *parsed;
            return {};
        }
        if (key == "cameraRig.distance") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera_rig            = true;
            pending.camera_rig.orbit_distance = *parsed;
            return {};
        }
        if (key == "cameraRig.yaw") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera_rig       = true;
            pending.camera_rig.orbit_yaw = *parsed;
            return {};
        }
        if (key == "cameraRig.pitch") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera_rig         = true;
            pending.camera_rig.orbit_pitch = *parsed;
            return {};
        }
        if (key == "cameraRig.shakeDecay") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera_rig         = true;
            pending.camera_rig.shake_decay = *parsed;
            return {};
        }
        if (key == "cameraRig.shakeMaxOffset") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera_rig              = true;
            pending.camera_rig.shake_max_offset = *parsed;
            return {};
        }
        if (key == "cameraRig.shakeMaxAngle") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera_rig             = true;
            pending.camera_rig.shake_max_angle = *parsed;
            return {};
        }
        if (key == "cameraRig.shakeFreq") {
            auto parsed = parseFloat(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera_rig             = true;
            pending.camera_rig.shake_frequency = *parsed;
            return {};
        }
        if (key == "cameraRig.enabled") {
            auto parsed = parseBool(value);
            if (!parsed) {
                return aru::base::makeUnexpected(parsed.error().code, parsed.error().message);
            }
            pending.has_camera_rig     = true;
            pending.camera_rig.enabled = *parsed;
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
        if (key == "text") {
            pending.node.string_param = sanitizeSingleLine(value);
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

        const auto& env = scene.environment();
        if (env != SceneEnvironment{}) {
            out.append("env.clearColor = ");
            appendVec4(out, env.clear_color);
            out.push_back('\n');
            out.append("env.shadowEnabled = ");
            appendBool(out, env.shadow_enabled);
            out.push_back('\n');
            out.append("env.shadowExtent = ");
            appendFloat(out, env.shadow_ortho_half_extent);
            out.push_back('\n');
            out.append("env.shadowNear = ");
            appendFloat(out, env.shadow_near_plane);
            out.push_back('\n');
            out.append("env.shadowFar = ");
            appendFloat(out, env.shadow_far_plane);
            out.push_back('\n');
            out.append("env.shadowBias = ");
            appendFloat(out, env.shadow_depth_bias);
            out.push_back('\n');
            out.append("env.shadowStrength = ");
            appendFloat(out, env.shadow_strength);
            out.push_back('\n');
            out.append("env.shadowFocus = ");
            appendVec3(out, env.shadow_focus_center);
            out.push_back('\n');
            out.append("env.postfxEnabled = ");
            appendBool(out, env.postfx_enabled);
            out.push_back('\n');
            out.append("env.bloomEnabled = ");
            appendBool(out, env.bloom_enabled);
            out.push_back('\n');
            out.append("env.fxaaEnabled = ");
            appendBool(out, env.fxaa_enabled);
            out.push_back('\n');
            out.append("env.bloomThreshold = ");
            appendFloat(out, env.bloom_threshold);
            out.push_back('\n');
            out.append("env.bloomKnee = ");
            appendFloat(out, env.bloom_knee);
            out.push_back('\n');
            out.append("env.bloomIntensity = ");
            appendFloat(out, env.bloom_intensity);
            out.push_back('\n');
            out.append("env.exposure = ");
            appendFloat(out, env.exposure);
            out.push_back('\n');
            out.append("env.fxaaSpanMax = ");
            appendFloat(out, env.fxaa_span_max);
            out.push_back('\n');
        }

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

            if (const auto* pl = scene.get<PointLightComponent>(id)) {
                out.append("pointLight.color = ");
                appendVec3(out, pl->color);
                out.push_back('\n');
                out.append("pointLight.intensity = ");
                appendFloat(out, pl->intensity);
                out.push_back('\n');
                out.append("pointLight.radius = ");
                appendFloat(out, pl->radius);
                out.push_back('\n');
                out.append("pointLight.enabled = ");
                appendBool(out, pl->enabled);
                out.push_back('\n');
            }

            if (const auto* mat = scene.get<MeshMaterialComponent>(id)) {
                out.append("material.albedo = ");
                out.append(sanitizeSingleLine(mat->albedo_texture_path));
                out.push_back('\n');
                out.append("material.normal = ");
                out.append(sanitizeSingleLine(mat->normal_texture_path));
                out.push_back('\n');
                out.append("material.roughnessTex = ");
                out.append(sanitizeSingleLine(mat->roughness_texture_path));
                out.push_back('\n');
                out.append("material.roughness = ");
                appendFloat(out, mat->roughness);
                out.push_back('\n');
                out.append("material.metallic = ");
                appendFloat(out, mat->metallic);
                out.push_back('\n');
                out.append("material.normalStrength = ");
                appendFloat(out, mat->normal_strength);
                out.push_back('\n');
                out.append("material.uvScale = ");
                appendFloat(out, mat->uv_scale);
                out.push_back('\n');
                out.append("material.castShadow = ");
                appendBool(out, mat->cast_shadow);
                out.push_back('\n');
            }

            if (const auto* mdl = scene.get<ModelComponent>(id)) {
                out.append("model.path = ");
                out.append(sanitizeSingleLine(mdl->asset_path));
                out.push_back('\n');
                out.append("model.albedo = ");
                out.append(sanitizeSingleLine(mdl->albedo_texture_path));
                out.push_back('\n');
                out.append("model.normal = ");
                out.append(sanitizeSingleLine(mdl->normal_texture_path));
                out.push_back('\n');
                out.append("model.roughnessTex = ");
                out.append(sanitizeSingleLine(mdl->roughness_texture_path));
                out.push_back('\n');
                out.append("model.color = ");
                appendVec4(out, mdl->base_color);
                out.push_back('\n');
                out.append("model.roughness = ");
                appendFloat(out, mdl->roughness);
                out.push_back('\n');
                out.append("model.metallic = ");
                appendFloat(out, mdl->metallic);
                out.push_back('\n');
                out.append("model.normalStrength = ");
                appendFloat(out, mdl->normal_strength);
                out.push_back('\n');
                out.append("model.uvScale = ");
                appendFloat(out, mdl->uv_scale);
                out.push_back('\n');
                out.append("model.animClip = ");
                out.append(std::to_string(mdl->animation_clip_index));
                out.push_back('\n');
                out.append("model.animSpeed = ");
                appendFloat(out, mdl->animation_speed);
                out.push_back('\n');
                out.append("model.animLoop = ");
                appendBool(out, mdl->animation_loop);
                out.push_back('\n');
                out.append("model.animPlaying = ");
                appendBool(out, mdl->animation_playing);
                out.push_back('\n');
                out.append("model.castShadow = ");
                appendBool(out, mdl->cast_shadow);
                out.push_back('\n');
                out.append("model.visible = ");
                appendBool(out, mdl->visible);
                out.push_back('\n');
            }

            if (const auto* anim = scene.get<SpriteAnimComponent>(id)) {
                out.append("spriteAnim.texture = ");
                out.append(sanitizeSingleLine(anim->texture_path));
                out.push_back('\n');
                out.append("spriteAnim.columns = ");
                out.append(std::to_string(anim->columns));
                out.push_back('\n');
                out.append("spriteAnim.rows = ");
                out.append(std::to_string(anim->rows));
                out.push_back('\n');
                out.append("spriteAnim.insetUv = ");
                appendFloat(out, anim->inset_uv);
                out.push_back('\n');
                out.append("spriteAnim.startFrame = ");
                out.append(std::to_string(anim->start_frame));
                out.push_back('\n');
                out.append("spriteAnim.frameCount = ");
                out.append(std::to_string(anim->frame_count));
                out.push_back('\n');
                out.append("spriteAnim.fps = ");
                appendFloat(out, anim->fps);
                out.push_back('\n');
                out.append("spriteAnim.playback = ");
                out.append(spritePlaybackModeName(anim->playback));
                out.push_back('\n');
                out.append("spriteAnim.speed = ");
                appendFloat(out, anim->speed);
                out.push_back('\n');
                out.append("spriteAnim.flipX = ");
                appendBool(out, anim->flip_x);
                out.push_back('\n');
                out.append("spriteAnim.flipY = ");
                appendBool(out, anim->flip_y);
                out.push_back('\n');
                out.append("spriteAnim.playing = ");
                appendBool(out, anim->playing);
                out.push_back('\n');
            }

            if (const auto* tm = scene.get<TilemapComponent>(id)) {
                out.append("tilemap.texture = ");
                out.append(sanitizeSingleLine(tm->texture_path));
                out.push_back('\n');
                out.append("tilemap.width = ");
                out.append(std::to_string(tm->width));
                out.push_back('\n');
                out.append("tilemap.height = ");
                out.append(std::to_string(tm->height));
                out.push_back('\n');
                out.append("tilemap.tileSize = ");
                appendVec2(out, tm->tile_size);
                out.push_back('\n');
                out.append("tilemap.origin = ");
                appendVec2(out, tm->origin);
                out.push_back('\n');
                out.append("tilemap.atlasCols = ");
                out.append(std::to_string(tm->atlas_columns));
                out.push_back('\n');
                out.append("tilemap.atlasRows = ");
                out.append(std::to_string(tm->atlas_rows));
                out.push_back('\n');
                out.append("tilemap.insetUv = ");
                appendFloat(out, tm->inset_uv);
                out.push_back('\n');
                out.append("tilemap.sortLayer = ");
                appendFloat(out, tm->sort_layer);
                out.push_back('\n');
                out.append("tilemap.tint = ");
                appendVec4(out, tm->tint);
                out.push_back('\n');
                out.append("tilemap.visible = ");
                appendBool(out, tm->visible);
                out.push_back('\n');
                out.append("tilemap.cull = ");
                appendBool(out, tm->frustum_cull);
                out.push_back('\n');
                if (!tm->tiles.empty()) {
                    out.append("tilemap.tiles = ");
                    appendUint32List(out, tm->tiles);
                    out.push_back('\n');
                }
            }

            if (const auto* pe = scene.get<ParticleEmitterComponent>(id)) {
                out.append("particle.texture = ");
                out.append(sanitizeSingleLine(pe->texture_path));
                out.push_back('\n');
                out.append("particle.jitter = ");
                appendVec3(out, pe->position_jitter);
                out.push_back('\n');
                out.append("particle.velMin = ");
                appendVec3(out, pe->velocity_min);
                out.push_back('\n');
                out.append("particle.velMax = ");
                appendVec3(out, pe->velocity_max);
                out.push_back('\n');
                out.append("particle.gravity = ");
                appendVec3(out, pe->gravity);
                out.push_back('\n');
                out.append("particle.drag = ");
                appendFloat(out, pe->drag);
                out.push_back('\n');
                out.append("particle.colorStart = ");
                appendVec4(out, pe->color_start);
                out.push_back('\n');
                out.append("particle.colorEnd = ");
                appendVec4(out, pe->color_end);
                out.push_back('\n');
                out.append("particle.sizeStart = ");
                appendFloat(out, pe->size_start);
                out.push_back('\n');
                out.append("particle.sizeEnd = ");
                appendFloat(out, pe->size_end);
                out.push_back('\n');
                out.append("particle.aspect = ");
                appendFloat(out, pe->aspect);
                out.push_back('\n');
                out.append("particle.softness = ");
                appendFloat(out, pe->softness);
                out.push_back('\n');
                out.append("particle.lifeMin = ");
                appendFloat(out, pe->lifetime_min);
                out.push_back('\n');
                out.append("particle.lifeMax = ");
                appendFloat(out, pe->lifetime_max);
                out.push_back('\n');
                out.append("particle.rate = ");
                appendFloat(out, pe->emit_rate);
                out.push_back('\n');
                out.append("particle.burst = ");
                out.append(std::to_string(pe->burst_count));
                out.push_back('\n');
                out.append("particle.shape = ");
                out.append(particleShapeKindName(pe->shape));
                out.push_back('\n');
                out.append("particle.additive = ");
                appendBool(out, pe->additive);
                out.push_back('\n');
                out.append("particle.emitting = ");
                appendBool(out, pe->emitting);
                out.push_back('\n');
                out.append("particle.is2d = ");
                appendBool(out, pe->is_2d);
                out.push_back('\n');
            }

            if (const auto* au = scene.get<AudioSourceComponent>(id)) {
                out.append("audio.clip = ");
                out.append(sanitizeSingleLine(au->clip_path));
                out.push_back('\n');
                out.append("audio.volume = ");
                appendFloat(out, au->volume);
                out.push_back('\n');
                out.append("audio.pitch = ");
                appendFloat(out, au->pitch);
                out.push_back('\n');
                out.append("audio.pan = ");
                appendFloat(out, au->pan);
                out.push_back('\n');
                out.append("audio.loop = ");
                appendBool(out, au->loop);
                out.push_back('\n');
                out.append("audio.spatial = ");
                appendBool(out, au->spatial);
                out.push_back('\n');
                out.append("audio.playOnStart = ");
                appendBool(out, au->play_on_start);
                out.push_back('\n');
                out.append("audio.bgm = ");
                appendBool(out, au->streaming_bgm);
                out.push_back('\n');
                out.append("audio.minDist = ");
                appendFloat(out, au->min_distance);
                out.push_back('\n');
                out.append("audio.maxDist = ");
                appendFloat(out, au->max_distance);
                out.push_back('\n');
                out.append("audio.rolloff = ");
                appendFloat(out, au->rolloff);
                out.push_back('\n');
                out.append("audio.attenuation = ");
                out.append(audioAttenuationName(au->attenuation));
                out.push_back('\n');
            }

            if (const auto* rig = scene.get<CameraRigComponent>(id)) {
                out.append("cameraRig.mode = ");
                out.append(cameraRigModeName(rig->mode));
                out.push_back('\n');
                out.append("cameraRig.target = ");
                out.append(std::to_string(rig->target_entity_uid));
                out.push_back('\n');
                out.append("cameraRig.offset = ");
                appendVec3(out, rig->target_offset);
                out.push_back('\n');
                out.append("cameraRig.smoothTime = ");
                appendFloat(out, rig->smooth_time);
                out.push_back('\n');
                out.append("cameraRig.lookAhead = ");
                appendFloat(out, rig->look_ahead_distance);
                out.push_back('\n');
                out.append("cameraRig.distance = ");
                appendFloat(out, rig->orbit_distance);
                out.push_back('\n');
                out.append("cameraRig.yaw = ");
                appendFloat(out, rig->orbit_yaw);
                out.push_back('\n');
                out.append("cameraRig.pitch = ");
                appendFloat(out, rig->orbit_pitch);
                out.push_back('\n');
                out.append("cameraRig.shakeDecay = ");
                appendFloat(out, rig->shake_decay);
                out.push_back('\n');
                out.append("cameraRig.shakeMaxOffset = ");
                appendFloat(out, rig->shake_max_offset);
                out.push_back('\n');
                out.append("cameraRig.shakeMaxAngle = ");
                appendFloat(out, rig->shake_max_angle);
                out.push_back('\n');
                out.append("cameraRig.shakeFreq = ");
                appendFloat(out, rig->shake_frequency);
                out.push_back('\n');
                out.append("cameraRig.enabled = ");
                appendBool(out, rig->enabled);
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

            if (!node.string_param.empty()) {
                out.append("text = ");
                out.append(sanitizeSingleLine(node.string_param));
                out.push_back('\n');
            }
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
            auto entity_res = commitPendingEntity(temp_scene, pending_entity, parent_links);
            if (!entity_res) {
                return entity_res;
            }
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
                    auto env_res = applySceneEnvironmentProperty(temp_scene.environment(), key, value);
                    if (!env_res) {
                        return env_res;
                    }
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
