module;
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module aru.renderer;

import aru.core;
import :render2d.Texture2D;
import :render3d.Mesh;
import :render3d.Animation;
import :render3d.Gltf;

namespace {
    inline constexpr auto max_json_depth = uint32_t{64u};
    inline constexpr auto max_node_depth = uint32_t{64u};

    inline constexpr auto glb_magic      = uint32_t{0x46546C67u}; // "glTF"
    inline constexpr auto glb_chunk_json = uint32_t{0x4E4F534Au}; // "JSON"
    inline constexpr auto glb_chunk_bin  = uint32_t{0x004E4942u}; // "BIN\0"

    inline constexpr auto comp_u8    = uint32_t{5121u};
    inline constexpr auto comp_u16   = uint32_t{5123u};
    inline constexpr auto comp_u32   = uint32_t{5125u};
    inline constexpr auto comp_float = uint32_t{5126u};

    // -------------------------------------------------------------------------
    // Minimal Zero-Exception JSON DOM Parser
    // -------------------------------------------------------------------------
    enum class JsonType : uint32_t {
        Null   = 0,
        Bool   = 1,
        Number = 2,
        String = 3,
        Array  = 4,
        Object = 5
    };

    struct JsonValue;

    struct JsonMember {
        std::string key{};
        uint32_t    value_index{0u};
    };

    struct JsonValue {
        JsonType                type{JsonType::Null};
        bool                    bool_val{false};
        double                  num_val{0.0};
        std::string             str_val{};
        std::vector<uint32_t>   array_vals{};
        std::vector<JsonMember> object_vals{};
    };

    struct JsonDocument {
        std::vector<JsonValue> nodes{};

        [[nodiscard]] const JsonValue* root() const noexcept {
            return nodes.empty() ? nullptr : &nodes[0];
        }

        [[nodiscard]] const JsonValue* findMember(const JsonValue& obj, std::string_view key) const noexcept {
            if (obj.type != JsonType::Object) {
                return nullptr;
            }
            for (const auto& member : obj.object_vals) {
                if (member.key == key && member.value_index < nodes.size()) {
                    return &nodes[member.value_index];
                }
            }
            return nullptr;
        }

        [[nodiscard]] const JsonValue* at(const JsonValue& arr, size_t idx) const noexcept {
            if (arr.type != JsonType::Array || idx >= arr.array_vals.size()) {
                return nullptr;
            }
            const auto node_idx = arr.array_vals[idx];
            return (node_idx < nodes.size()) ? &nodes[node_idx] : nullptr;
        }

        [[nodiscard]] std::optional<double> memberNumber(const JsonValue& obj, std::string_view key) const noexcept {
            const auto* v = findMember(obj, key);
            return (v != nullptr && v->type == JsonType::Number && std::isfinite(v->num_val))
                       ? std::optional<double>{v->num_val}
                       : std::nullopt;
        }

        [[nodiscard]] std::optional<uint32_t> memberUint(const JsonValue& obj, std::string_view key) const noexcept {
            const auto num = memberNumber(obj, key);
            if (!num.has_value() || *num < 0.0 || *num > static_cast<double>(std::numeric_limits<uint32_t>::max())) {
                return std::nullopt;
            }
            return static_cast<uint32_t>(*num);
        }

        [[nodiscard]] std::optional<std::string_view> memberString(const JsonValue& obj, std::string_view key) const noexcept {
            const auto* v = findMember(obj, key);
            return (v != nullptr && v->type == JsonType::String)
                       ? std::optional<std::string_view>{v->str_val}
                       : std::nullopt;
        }
    };

    class JsonParser {
        std::string_view text{};
        size_t           pos{0u};
        JsonDocument&    doc;

        void skipWs() noexcept {
            while (pos < text.size()) {
                const auto ch = text[pos];
                if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
                    ++pos;
                }
                else {
                    break;
                }
            }
        }

        [[nodiscard]] bool parseHex4(uint32_t& out_val) noexcept {
            if (pos + 4u > text.size()) {
                return false;
            }
            out_val = 0u;
            for (auto i = size_t{0u}; i < 4u; ++i) {
                const auto ch = text[pos++];
                auto       d  = uint32_t{0u};
                if (ch >= '0' && ch <= '9') {
                    d = static_cast<uint32_t>(ch - '0');
                }
                else if (ch >= 'a' && ch <= 'f') {
                    d = static_cast<uint32_t>(10 + (ch - 'a'));
                }
                else if (ch >= 'A' && ch <= 'F') {
                    d = static_cast<uint32_t>(10 + (ch - 'A'));
                }
                else {
                    return false;
                }
                out_val = (out_val << 4u) | d;
            }
            return true;
        }

        [[nodiscard]] bool parseStringRaw(std::string& out_str) {
            if (pos >= text.size() || text[pos] != '"') {
                return false;
            }
            ++pos;
            out_str.clear();
            while (pos < text.size()) {
                const auto ch = text[pos++];
                if (ch == '"') {
                    return true;
                }
                if (ch == '\\') {
                    if (pos >= text.size()) {
                        return false;
                    }
                    const auto esc = text[pos++];
                    switch (esc) {
                        case '"':
                        case '\\':
                        case '/':
                            out_str.push_back(esc);
                            break;
                        case 'b':
                            out_str.push_back('\b');
                            break;
                        case 'f':
                            out_str.push_back('\f');
                            break;
                        case 'n':
                            out_str.push_back('\n');
                            break;
                        case 'r':
                            out_str.push_back('\r');
                            break;
                        case 't':
                            out_str.push_back('\t');
                            break;
                        case 'u': {
                            auto cp = uint32_t{0u};
                            if (!parseHex4(cp)) {
                                return false;
                            }
                            if (cp < 0x80u) {
                                out_str.push_back(static_cast<char>(cp));
                            }
                            else if (cp < 0x800u) {
                                out_str.push_back(static_cast<char>(0xC0u | (cp >> 6u)));
                                out_str.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
                            }
                            else {
                                out_str.push_back(static_cast<char>(0xE0u | (cp >> 12u)));
                                out_str.push_back(static_cast<char>(0x80u | ((cp >> 6u) & 0x3Fu)));
                                out_str.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
                            }
                            break;
                        }
                        default:
                            return false;
                    }
                }
                else {
                    out_str.push_back(ch);
                }
            }
            return false;
        }

        [[nodiscard]] bool parseNumber(double& out_val) noexcept {
            const auto start = pos;
            if (pos < text.size() && text[pos] == '-') {
                ++pos;
            }
            if (pos >= text.size() || !(text[pos] >= '0' && text[pos] <= '9')) {
                return false;
            }
            while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') {
                ++pos;
            }
            if (pos < text.size() && text[pos] == '.') {
                ++pos;
                if (pos >= text.size() || !(text[pos] >= '0' && text[pos] <= '9')) {
                    return false;
                }
                while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') {
                    ++pos;
                }
            }
            if (pos < text.size() && (text[pos] == 'e' || text[pos] == 'E')) {
                ++pos;
                if (pos < text.size() && (text[pos] == '+' || text[pos] == '-')) {
                    ++pos;
                }
                if (pos >= text.size() || !(text[pos] >= '0' && text[pos] <= '9')) {
                    return false;
                }
                while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') {
                    ++pos;
                }
            }
            const auto slice     = text.substr(start, pos - start);
            auto       parsed    = 0.0;
            const auto [ptr, ec] = std::from_chars(slice.data(), slice.data() + slice.size(), parsed);
            if (ec != std::errc{} || ptr != slice.data() + slice.size() || !std::isfinite(parsed)) {
                return false;
            }
            out_val = parsed;
            return true;
        }

        [[nodiscard]] std::optional<uint32_t> parseValue(uint32_t depth) {
            if (depth > max_json_depth) {
                return std::nullopt;
            }
            skipWs();
            if (pos >= text.size()) {
                return std::nullopt;
            }

            const auto node_idx = static_cast<uint32_t>(doc.nodes.size());
            doc.nodes.push_back(JsonValue{});
            const auto ch = text[pos];

            if (ch == 'n') {
                if (text.substr(pos, 4u) != "null") {
                    return std::nullopt;
                }
                pos += 4u;
                doc.nodes[node_idx].type = JsonType::Null;
                return node_idx;
            }
            if (ch == 't') {
                if (text.substr(pos, 4u) != "true") {
                    return std::nullopt;
                }
                pos += 4u;
                doc.nodes[node_idx].type     = JsonType::Bool;
                doc.nodes[node_idx].bool_val = true;
                return node_idx;
            }
            if (ch == 'f') {
                if (text.substr(pos, 5u) != "false") {
                    return std::nullopt;
                }
                pos += 5u;
                doc.nodes[node_idx].type     = JsonType::Bool;
                doc.nodes[node_idx].bool_val = false;
                return node_idx;
            }
            if (ch == '"') {
                auto s = std::string{};
                if (!parseStringRaw(s)) {
                    return std::nullopt;
                }
                doc.nodes[node_idx].type    = JsonType::String;
                doc.nodes[node_idx].str_val = std::move(s);
                return node_idx;
            }
            if (ch == '[') {
                ++pos;
                doc.nodes[node_idx].type = JsonType::Array;
                skipWs();
                if (pos < text.size() && text[pos] == ']') {
                    ++pos;
                    return node_idx;
                }
                auto elems = std::vector<uint32_t>{};
                while (pos < text.size()) {
                    const auto elem = parseValue(depth + 1u);
                    if (!elem.has_value()) {
                        return std::nullopt;
                    }
                    elems.push_back(*elem);
                    skipWs();
                    if (pos < text.size() && text[pos] == ',') {
                        ++pos;
                        continue;
                    }
                    if (pos < text.size() && text[pos] == ']') {
                        ++pos;
                        doc.nodes[node_idx].array_vals = std::move(elems);
                        return node_idx;
                    }
                    return std::nullopt;
                }
                return std::nullopt;
            }
            if (ch == '{') {
                ++pos;
                doc.nodes[node_idx].type = JsonType::Object;
                skipWs();
                if (pos < text.size() && text[pos] == '}') {
                    ++pos;
                    return node_idx;
                }
                auto members = std::vector<JsonMember>{};
                while (pos < text.size()) {
                    skipWs();
                    auto key = std::string{};
                    if (!parseStringRaw(key)) {
                        return std::nullopt;
                    }
                    skipWs();
                    if (pos >= text.size() || text[pos] != ':') {
                        return std::nullopt;
                    }
                    ++pos;
                    const auto val = parseValue(depth + 1u);
                    if (!val.has_value()) {
                        return std::nullopt;
                    }
                    members.push_back(JsonMember{.key = std::move(key), .value_index = *val});
                    skipWs();
                    if (pos < text.size() && text[pos] == ',') {
                        ++pos;
                        continue;
                    }
                    if (pos < text.size() && text[pos] == '}') {
                        ++pos;
                        doc.nodes[node_idx].object_vals = std::move(members);
                        return node_idx;
                    }
                    return std::nullopt;
                }
                return std::nullopt;
            }
            if (ch == '-' || (ch >= '0' && ch <= '9')) {
                auto num = 0.0;
                if (!parseNumber(num)) {
                    return std::nullopt;
                }
                doc.nodes[node_idx].type    = JsonType::Number;
                doc.nodes[node_idx].num_val = num;
                return node_idx;
            }
            return std::nullopt;
        }

        public:
        JsonParser(std::string_view in_text, JsonDocument& in_doc) noexcept
            : text(in_text)
            , doc(in_doc) {}

        [[nodiscard]] bool parse() {
            const auto root_idx = parseValue(0u);
            if (!root_idx.has_value() || *root_idx != 0u) {
                return false;
            }
            skipWs();
            return pos == text.size();
        }
    };

    // -------------------------------------------------------------------------
    // Binary & Base64 Helpers
    // -------------------------------------------------------------------------
    [[nodiscard]] uint16_t readLe16(const std::byte* ptr) noexcept {
        auto v = uint16_t{0u};
        std::memcpy(&v, ptr, sizeof(v));
        return v;
    }

    [[nodiscard]] uint32_t readLe32(const std::byte* ptr) noexcept {
        auto v = uint32_t{0u};
        std::memcpy(&v, ptr, sizeof(v));
        return v;
    }

    [[nodiscard]] float readFloatLe(const std::byte* ptr) noexcept {
        auto v = 0.0f;
        std::memcpy(&v, ptr, sizeof(v));
        return std::isfinite(v) ? v : 0.0f;
    }

    [[nodiscard]] aru::base::Result<std::vector<std::byte>> readBinaryFile(std::string_view path) {
        if (path.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF file path must not be empty.");
        }
        auto file = std::ifstream{std::string{path}, std::ios::binary | std::ios::ate};
        if (!file.is_open()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, std::string{"Failed to open glTF file: "} + std::string{path});
        }
        const auto end_pos = file.tellg();
        if (end_pos <= 0) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "glTF file is empty or unreadable.");
        }
        auto bytes = std::vector<std::byte>(static_cast<size_t>(end_pos));
        file.seekg(0, std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to read glTF file bytes.");
        }
        return bytes;
    }

    [[nodiscard]] int32_t base64Value(char ch) noexcept {
        if (ch >= 'A' && ch <= 'Z') {
            return ch - 'A';
        }
        if (ch >= 'a' && ch <= 'z') {
            return 26 + (ch - 'a');
        }
        if (ch >= '0' && ch <= '9') {
            return 52 + (ch - '0');
        }
        if (ch == '+') {
            return 62;
        }
        if (ch == '/') {
            return 63;
        }
        return -1;
    }

    [[nodiscard]] aru::base::Result<std::vector<std::byte>> decodeBase64DataUri(std::string_view uri) {
        const auto marker = uri.find(";base64,");
        if (marker == std::string_view::npos) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF data URI is not base64-encoded.");
        }
        const auto encoded = uri.substr(marker + 8u);
        auto       out     = std::vector<std::byte>{};
        out.reserve((encoded.size() * 3u) / 4u);

        auto buf  = uint32_t{0u};
        auto bits = 0;
        for (const auto ch : encoded) {
            if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
                continue;
            }
            if (ch == '=') {
                break;
            }
            const auto val = base64Value(ch);
            if (val < 0) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF base64 data contains invalid character.");
            }
            buf = (buf << 6u) | static_cast<uint32_t>(val);
            bits += 6;
            if (bits >= 8) {
                bits -= 8;
                out.push_back(static_cast<std::byte>((buf >> bits) & 0xFFu));
            }
        }
        return out;
    }

    [[nodiscard]] std::string resolveRelativePath(std::string_view base_dir, std::string_view uri) {
        if (base_dir.empty()) {
            return std::string{uri};
        }
        return (std::filesystem::path{base_dir} / std::filesystem::path{uri}).string();
    }

    // -------------------------------------------------------------------------
    // glTF 2.0 Structures & Accessor Decoding
    // -------------------------------------------------------------------------
    struct BufferViewInfo {
        uint32_t buffer_index{0u};
        size_t   byte_offset{0u};
        size_t   byte_length{0u};
        size_t   byte_stride{0u};
    };

    struct AccessorInfo {
        uint32_t buffer_view_index{0u};
        size_t   byte_offset{0u};
        uint32_t component_type{0u};
        size_t   count{0u};
        uint32_t num_components{0u};
        bool     valid{false};
    };

    [[nodiscard]] uint32_t accessorComponentCount(std::string_view type_name) noexcept {
        if (type_name == "SCALAR") {
            return 1u;
        }
        if (type_name == "VEC2") {
            return 2u;
        }
        if (type_name == "VEC3") {
            return 3u;
        }
        if (type_name == "VEC4") {
            return 4u;
        }
        if (type_name == "MAT4") {
            return 16u;
        }
        return 0u;
    }

    [[nodiscard]] size_t componentByteSize(uint32_t component_type) noexcept {
        switch (component_type) {
            case comp_u8:
                return 1u;
            case comp_u16:
                return 2u;
            case comp_u32:
            case comp_float:
                return 4u;
            default:
                return 0u;
        }
    }

    [[nodiscard]] std::optional<std::pair<const std::byte*, size_t>> resolveAccessorPointer(
        const AccessorInfo&                         acc,
        std::span<const BufferViewInfo>             views,
        std::span<const std::vector<std::byte>>     buffers
    ) noexcept {
        if (!acc.valid || acc.count == 0u || acc.buffer_view_index >= views.size()) {
            return std::nullopt;
        }
        const auto& view = views[acc.buffer_view_index];
        if (view.buffer_index >= buffers.size()) {
            return std::nullopt;
        }
        const auto& buf       = buffers[view.buffer_index];
        const auto  comp_size = componentByteSize(acc.component_type);
        if (comp_size == 0u || acc.num_components == 0u) {
            return std::nullopt;
        }
        const auto elem_size = comp_size * static_cast<size_t>(acc.num_components);
        const auto stride    = (view.byte_stride > 0u) ? view.byte_stride : elem_size;
        if (stride < elem_size) {
            return std::nullopt;
        }
        if (view.byte_offset > buf.size() || view.byte_length > buf.size() - view.byte_offset) {
            return std::nullopt;
        }
        if (acc.byte_offset > view.byte_length) {
            return std::nullopt;
        }
        const auto last_offset = (acc.count - 1u) * stride;
        if (last_offset > view.byte_length - acc.byte_offset || elem_size > view.byte_length - acc.byte_offset - last_offset) {
            return std::nullopt;
        }
        return std::pair{buf.data() + view.byte_offset + acc.byte_offset, stride};
    }

    [[nodiscard]] float readNormalizedOrFloat(const std::byte* ptr, uint32_t component_type) noexcept {
        switch (component_type) {
            case comp_float:
                return readFloatLe(ptr);
            case comp_u8:
                return static_cast<float>(std::to_integer<uint8_t>(*ptr)) / 255.0f;
            case comp_u16:
                return static_cast<float>(readLe16(ptr)) / 65535.0f;
            default:
                return 0.0f;
        }
    }

    [[nodiscard]] aru::math::Mat4 computeNodeLocalMatrix(const JsonDocument& doc, const JsonValue& node) noexcept {
        if (const auto* mat_arr = doc.findMember(node, "matrix"); mat_arr != nullptr && mat_arr->type == JsonType::Array && mat_arr->array_vals.size() == 16u) {
            auto m = aru::math::Mat4{};
            for (auto c = size_t{0u}; c < 4u; ++c) {
                const auto* v0 = doc.at(*mat_arr, c * 4u + 0u);
                const auto* v1 = doc.at(*mat_arr, c * 4u + 1u);
                const auto* v2 = doc.at(*mat_arr, c * 4u + 2u);
                const auto* v3 = doc.at(*mat_arr, c * 4u + 3u);
                m[c] = {
                    (v0 != nullptr && v0->type == JsonType::Number) ? static_cast<float>(v0->num_val) : 0.0f,
                    (v1 != nullptr && v1->type == JsonType::Number) ? static_cast<float>(v1->num_val) : 0.0f,
                    (v2 != nullptr && v2->type == JsonType::Number) ? static_cast<float>(v2->num_val) : 0.0f,
                    (v3 != nullptr && v3->type == JsonType::Number) ? static_cast<float>(v3->num_val) : 0.0f
                };
            }
            return m;
        }

        auto t = aru::math::Vec3{0.0f, 0.0f, 0.0f};
        auto r = aru::math::Quat::identity();
        auto s = aru::math::Vec3{1.0f, 1.0f, 1.0f};

        if (const auto* tr = doc.findMember(node, "translation"); tr != nullptr && tr->type == JsonType::Array && tr->array_vals.size() == 3u) {
            t = {
                static_cast<float>(doc.at(*tr, 0u)->num_val),
                static_cast<float>(doc.at(*tr, 1u)->num_val),
                static_cast<float>(doc.at(*tr, 2u)->num_val)
            };
        }
        if (const auto* rot = doc.findMember(node, "rotation"); rot != nullptr && rot->type == JsonType::Array && rot->array_vals.size() == 4u) {
            r = aru::math::Quat{
                static_cast<float>(doc.at(*rot, 0u)->num_val),
                static_cast<float>(doc.at(*rot, 1u)->num_val),
                static_cast<float>(doc.at(*rot, 2u)->num_val),
                static_cast<float>(doc.at(*rot, 3u)->num_val)
            };
        }
        if (const auto* sc = doc.findMember(node, "scale"); sc != nullptr && sc->type == JsonType::Array && sc->array_vals.size() == 3u) {
            s = {
                static_cast<float>(doc.at(*sc, 0u)->num_val),
                static_cast<float>(doc.at(*sc, 1u)->num_val),
                static_cast<float>(doc.at(*sc, 2u)->num_val)
            };
        }

        return aru::math::Mat4::translate(t) * r.toMat4() * aru::math::Mat4::scale(s);
    }

    void generateFlatNormals(aru::render3d::MeshData& mesh) noexcept {
        for (auto i = size_t{0u}; i + 2u < mesh.indices.size(); i += 3u) {
            const auto i0 = mesh.indices[i + 0u];
            const auto i1 = mesh.indices[i + 1u];
            const auto i2 = mesh.indices[i + 2u];
            if (i0 >= mesh.vertices.size() || i1 >= mesh.vertices.size() || i2 >= mesh.vertices.size()) {
                continue;
            }
            const auto p0 = aru::math::Vec3{mesh.vertices[i0].pos_u.x, mesh.vertices[i0].pos_u.y, mesh.vertices[i0].pos_u.z};
            const auto p1 = aru::math::Vec3{mesh.vertices[i1].pos_u.x, mesh.vertices[i1].pos_u.y, mesh.vertices[i1].pos_u.z};
            const auto p2 = aru::math::Vec3{mesh.vertices[i2].pos_u.x, mesh.vertices[i2].pos_u.y, mesh.vertices[i2].pos_u.z};
            auto       n  = aru::math::normalize(aru::math::cross(p1 - p0, p2 - p0));
            if (aru::math::lengthSquared(n) <= aru::math::epsilon) {
                n = {0.0f, 1.0f, 0.0f};
            }
            mesh.vertices[i0].normal_v.x = n.x;
            mesh.vertices[i0].normal_v.y = n.y;
            mesh.vertices[i0].normal_v.z = n.z;
            mesh.vertices[i1].normal_v.x = n.x;
            mesh.vertices[i1].normal_v.y = n.y;
            mesh.vertices[i1].normal_v.z = n.z;
            mesh.vertices[i2].normal_v.x = n.x;
            mesh.vertices[i2].normal_v.y = n.y;
            mesh.vertices[i2].normal_v.z = n.z;
        }
    }

    [[nodiscard]] aru::base::Result<aru::render3d::GltfAsset> parseGltfJsonAndBuffers(
        std::string_view            json_text,
        std::span<const std::byte>  glb_bin_chunk,
        std::string_view            base_dir
    ) {
        auto doc    = JsonDocument{};
        auto parser = JsonParser{json_text, doc};
        if (!parser.parse() || doc.root() == nullptr || doc.root()->type != JsonType::Object) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF JSON payload is malformed.");
        }
        const auto& root = *doc.root();

        // 1. Load buffers.
        auto buffers = std::vector<std::vector<std::byte>>{};
        if (const auto* buf_arr = doc.findMember(root, "buffers"); buf_arr != nullptr && buf_arr->type == JsonType::Array) {
            buffers.reserve(buf_arr->array_vals.size());
            for (auto i = size_t{0u}; i < buf_arr->array_vals.size(); ++i) {
                const auto* buf_obj = doc.at(*buf_arr, i);
                if (buf_obj == nullptr || buf_obj->type != JsonType::Object) {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF buffer entry is invalid.");
                }
                const auto uri = doc.memberString(*buf_obj, "uri");
                if (!uri.has_value()) {
                    if (i == 0u && !glb_bin_chunk.empty()) {
                        buffers.emplace_back(glb_bin_chunk.begin(), glb_bin_chunk.end());
                    }
                    else {
                        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF buffer missing URI and GLB BIN chunk.");
                    }
                }
                else if (uri->starts_with("data:")) {
                    auto decoded = decodeBase64DataUri(*uri);
                    if (!decoded) {
                        return std::unexpected(decoded.error());
                    }
                    buffers.push_back(std::move(*decoded));
                }
                else {
                    auto bytes = readBinaryFile(resolveRelativePath(base_dir, *uri));
                    if (!bytes) {
                        return std::unexpected(bytes.error());
                    }
                    buffers.push_back(std::move(*bytes));
                }
            }
        }
        else if (!glb_bin_chunk.empty()) {
            buffers.emplace_back(glb_bin_chunk.begin(), glb_bin_chunk.end());
        }

        // 2. Parse bufferViews.
        auto views = std::vector<BufferViewInfo>{};
        if (const auto* bv_arr = doc.findMember(root, "bufferViews"); bv_arr != nullptr && bv_arr->type == JsonType::Array) {
            views.reserve(bv_arr->array_vals.size());
            for (auto i = size_t{0u}; i < bv_arr->array_vals.size(); ++i) {
                const auto* bv = doc.at(*bv_arr, i);
                if (bv == nullptr || bv->type != JsonType::Object) {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF bufferView entry is invalid.");
                }
                const auto buf_idx = doc.memberUint(*bv, "buffer");
                const auto len     = doc.memberUint(*bv, "byteLength");
                if (!buf_idx.has_value() || !len.has_value() || *buf_idx >= buffers.size()) {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF bufferView missing buffer/byteLength or out of range.");
                }
                const auto offset = doc.memberUint(*bv, "byteOffset").value_or(0u);
                const auto stride = doc.memberUint(*bv, "byteStride").value_or(0u);
                if (static_cast<size_t>(offset) > buffers[*buf_idx].size() ||
                    static_cast<size_t>(*len) > buffers[*buf_idx].size() - static_cast<size_t>(offset)) {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF bufferView exceeds buffer bounds.");
                }
                views.push_back(BufferViewInfo{
                    .buffer_index = *buf_idx,
                    .byte_offset  = static_cast<size_t>(offset),
                    .byte_length  = static_cast<size_t>(*len),
                    .byte_stride  = static_cast<size_t>(stride)
                });
            }
        }

        // 3. Parse accessors.
        auto accessors = std::vector<AccessorInfo>{};
        if (const auto* acc_arr = doc.findMember(root, "accessors"); acc_arr != nullptr && acc_arr->type == JsonType::Array) {
            accessors.reserve(acc_arr->array_vals.size());
            for (auto i = size_t{0u}; i < acc_arr->array_vals.size(); ++i) {
                const auto* acc = doc.at(*acc_arr, i);
                if (acc == nullptr || acc->type != JsonType::Object) {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF accessor entry is invalid.");
                }
                const auto bv_idx    = doc.memberUint(*acc, "bufferView");
                const auto comp_type = doc.memberUint(*acc, "componentType");
                const auto count     = doc.memberUint(*acc, "count");
                const auto type_str  = doc.memberString(*acc, "type");
                auto       info      = AccessorInfo{};
                if (bv_idx.has_value() && comp_type.has_value() && count.has_value() && type_str.has_value()) {
                    info.buffer_view_index = *bv_idx;
                    info.byte_offset       = static_cast<size_t>(doc.memberUint(*acc, "byteOffset").value_or(0u));
                    info.component_type    = *comp_type;
                    info.count             = static_cast<size_t>(*count);
                    info.num_components    = accessorComponentCount(*type_str);
                    info.valid             = (info.num_components > 0u);
                }
                accessors.push_back(info);
            }
        }

        auto asset = aru::render3d::GltfAsset{};

        // 4. Decode images (optional).
        if (const auto* img_arr = doc.findMember(root, "images"); img_arr != nullptr && img_arr->type == JsonType::Array) {
            asset.images.reserve(img_arr->array_vals.size());
            for (auto i = size_t{0u}; i < img_arr->array_vals.size(); ++i) {
                const auto* img = doc.at(*img_arr, i);
                if (img == nullptr || img->type != JsonType::Object) {
                    asset.images.push_back({});
                    continue;
                }
                if (const auto bv_idx = doc.memberUint(*img, "bufferView"); bv_idx.has_value() && *bv_idx < views.size()) {
                    const auto& view = views[*bv_idx];
                    const auto  span = std::span<const std::byte>{buffers[view.buffer_index].data() + view.byte_offset, view.byte_length};
                    auto        dec  = aru::render2d::decodeImageMemory(span);
                    if (!dec) {
                        return std::unexpected(dec.error());
                    }
                    asset.images.push_back(std::move(*dec));
                }
                else if (const auto uri = doc.memberString(*img, "uri"); uri.has_value()) {
                    if (uri->starts_with("data:")) {
                        auto raw = decodeBase64DataUri(*uri);
                        if (!raw) {
                            return std::unexpected(raw.error());
                        }
                        auto dec = aru::render2d::decodeImageMemory(*raw);
                        if (!dec) {
                            return std::unexpected(dec.error());
                        }
                        asset.images.push_back(std::move(*dec));
                    }
                    else {
                        auto dec = aru::render2d::decodeImageFile(resolveRelativePath(base_dir, *uri));
                        if (!dec) {
                            return std::unexpected(dec.error());
                        }
                        asset.images.push_back(std::move(*dec));
                    }
                }
                else {
                    asset.images.push_back({});
                }
            }
        }

        // 5. Parse textures -> image indices.
        auto texture_sources = std::vector<uint32_t>{};
        if (const auto* tex_arr = doc.findMember(root, "textures"); tex_arr != nullptr && tex_arr->type == JsonType::Array) {
            texture_sources.reserve(tex_arr->array_vals.size());
            for (auto i = size_t{0u}; i < tex_arr->array_vals.size(); ++i) {
                const auto* tex = doc.at(*tex_arr, i);
                const auto  src = (tex != nullptr) ? doc.memberUint(*tex, "source") : std::nullopt;
                texture_sources.push_back(src.value_or(aru::render3d::invalid_gltf_index));
            }
        }

        const auto resolve_tex_image = [&](const JsonValue& parent, std::string_view key) noexcept -> uint32_t {
            const auto* info = doc.findMember(parent, key);
            if (info == nullptr || info->type != JsonType::Object) {
                return aru::render3d::invalid_gltf_index;
            }
            const auto tex_idx = doc.memberUint(*info, "index");
            if (!tex_idx.has_value() || *tex_idx >= texture_sources.size()) {
                return aru::render3d::invalid_gltf_index;
            }
            const auto img_idx = texture_sources[*tex_idx];
            return (img_idx < asset.images.size() && asset.images[img_idx].width > 0u) ? img_idx : aru::render3d::invalid_gltf_index;
        };

        // 6. Parse materials.
        if (const auto* mat_arr = doc.findMember(root, "materials"); mat_arr != nullptr && mat_arr->type == JsonType::Array) {
            asset.materials.reserve(mat_arr->array_vals.size());
            for (auto i = size_t{0u}; i < mat_arr->array_vals.size(); ++i) {
                const auto* mat = doc.at(*mat_arr, i);
                auto        out = aru::render3d::GltfMaterialData{};
                if (mat != nullptr && mat->type == JsonType::Object) {
                    if (const auto nm = doc.memberString(*mat, "name")) {
                        out.name = std::string{*nm};
                    }
                    if (const auto* pbr = doc.findMember(*mat, "pbrMetallicRoughness"); pbr != nullptr && pbr->type == JsonType::Object) {
                        if (const auto* bcf = doc.findMember(*pbr, "baseColorFactor"); bcf != nullptr && bcf->type == JsonType::Array && bcf->array_vals.size() == 4u) {
                            out.base_color_factor = {
                                static_cast<float>(doc.at(*bcf, 0u)->num_val),
                                static_cast<float>(doc.at(*bcf, 1u)->num_val),
                                static_cast<float>(doc.at(*bcf, 2u)->num_val),
                                static_cast<float>(doc.at(*bcf, 3u)->num_val)
                            };
                        }
                        if (const auto rf = doc.memberNumber(*pbr, "roughnessFactor")) {
                            out.roughness_factor = std::clamp(static_cast<float>(*rf), 0.05f, 1.0f);
                        }
                        if (const auto mf = doc.memberNumber(*pbr, "metallicFactor")) {
                            out.metallic_factor = std::clamp(static_cast<float>(*mf), 0.0f, 1.0f);
                        }
                        out.albedo_image_index    = resolve_tex_image(*pbr, "baseColorTexture");
                        out.roughness_image_index = resolve_tex_image(*pbr, "metallicRoughnessTexture");
                    }
                    if (const auto* norm_info = doc.findMember(*mat, "normalTexture"); norm_info != nullptr && norm_info->type == JsonType::Object) {
                        out.normal_image_index = resolve_tex_image(*mat, "normalTexture");
                        if (const auto sc = doc.memberNumber(*norm_info, "scale")) {
                            out.normal_scale = std::clamp(static_cast<float>(*sc), 0.0f, 2.0f);
                        }
                    }
                }
                asset.materials.push_back(std::move(out));
            }
        }

        // 7. Parse mesh templates.
        struct ParsedPrimitive {
            aru::render3d::MeshData                       mesh{};
            std::vector<aru::render3d::SkinVertexWeights> skin_weights{};
            uint32_t                                      material_index{aru::render3d::invalid_gltf_index};
        };

        struct ParsedMesh {
            std::string                  name{};
            std::vector<ParsedPrimitive> primitives{};
        };

        auto parsed_meshes = std::vector<ParsedMesh>{};
        if (const auto* mesh_arr = doc.findMember(root, "meshes"); mesh_arr != nullptr && mesh_arr->type == JsonType::Array) {
            parsed_meshes.reserve(mesh_arr->array_vals.size());
            for (auto mi = size_t{0u}; mi < mesh_arr->array_vals.size(); ++mi) {
                const auto* mesh_obj = doc.at(*mesh_arr, mi);
                auto        pm       = ParsedMesh{};
                if (mesh_obj == nullptr || mesh_obj->type != JsonType::Object) {
                    parsed_meshes.push_back(std::move(pm));
                    continue;
                }
                if (const auto nm = doc.memberString(*mesh_obj, "name")) {
                    pm.name = std::string{*nm};
                }
                const auto* prim_arr = doc.findMember(*mesh_obj, "primitives");
                if (prim_arr == nullptr || prim_arr->type != JsonType::Array) {
                    parsed_meshes.push_back(std::move(pm));
                    continue;
                }

                for (auto pi = size_t{0u}; pi < prim_arr->array_vals.size(); ++pi) {
                    const auto* prim = doc.at(*prim_arr, pi);
                    if (prim == nullptr || prim->type != JsonType::Object) {
                        continue;
                    }
                    const auto mode = doc.memberUint(*prim, "mode").value_or(4u);
                    if (mode != 4u) {
                        continue; // Only TRIANGLES supported in minimal loader.
                    }
                    const auto* attrs = doc.findMember(*prim, "attributes");
                    if (attrs == nullptr || attrs->type != JsonType::Object) {
                        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF primitive missing attributes object.");
                    }
                    const auto pos_idx = doc.memberUint(*attrs, "POSITION");
                    if (!pos_idx.has_value() || *pos_idx >= accessors.size()) {
                        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF primitive missing valid POSITION accessor.");
                    }
                    const auto& pos_acc = accessors[*pos_idx];
                    if (pos_acc.component_type != comp_float || pos_acc.num_components != 3u) {
                        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF POSITION accessor must be VEC3 FLOAT.");
                    }
                    const auto pos_ptr = resolveAccessorPointer(pos_acc, views, buffers);
                    if (!pos_ptr.has_value()) {
                        return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF POSITION accessor exceeds bufferView bounds.");
                    }

                    auto mesh_data = aru::render3d::MeshData{};
                    mesh_data.vertices.resize(pos_acc.count);
                    for (auto vi = size_t{0u}; vi < pos_acc.count; ++vi) {
                        const auto* p                   = pos_ptr->first + vi * pos_ptr->second;
                        mesh_data.vertices[vi].pos_u    = {readFloatLe(p), readFloatLe(p + 4u), readFloatLe(p + 8u), 0.0f};
                        mesh_data.vertices[vi].normal_v = {0.0f, 1.0f, 0.0f, 0.0f};
                        mesh_data.vertices[vi].color    = {1.0f, 1.0f, 1.0f, 1.0f};
                    }

                    auto has_normals = false;
                    if (const auto n_idx = doc.memberUint(*attrs, "NORMAL"); n_idx.has_value() && *n_idx < accessors.size()) {
                        const auto& n_acc = accessors[*n_idx];
                        if (n_acc.component_type == comp_float && n_acc.num_components == 3u && n_acc.count == pos_acc.count) {
                            if (const auto n_ptr = resolveAccessorPointer(n_acc, views, buffers)) {
                                for (auto vi = size_t{0u}; vi < pos_acc.count; ++vi) {
                                    const auto* p                    = n_ptr->first + vi * n_ptr->second;
                                    mesh_data.vertices[vi].normal_v.x = readFloatLe(p);
                                    mesh_data.vertices[vi].normal_v.y = readFloatLe(p + 4u);
                                    mesh_data.vertices[vi].normal_v.z = readFloatLe(p + 8u);
                                }
                                has_normals = true;
                            }
                        }
                    }

                    if (const auto uv_idx = doc.memberUint(*attrs, "TEXCOORD_0"); uv_idx.has_value() && *uv_idx < accessors.size()) {
                        const auto& uv_acc = accessors[*uv_idx];
                        if (uv_acc.component_type == comp_float && uv_acc.num_components == 2u && uv_acc.count == pos_acc.count) {
                            if (const auto uv_ptr = resolveAccessorPointer(uv_acc, views, buffers)) {
                                for (auto vi = size_t{0u}; vi < pos_acc.count; ++vi) {
                                    const auto* p                    = uv_ptr->first + vi * uv_ptr->second;
                                    mesh_data.vertices[vi].pos_u.w    = readFloatLe(p);
                                    mesh_data.vertices[vi].normal_v.w = readFloatLe(p + 4u);
                                }
                            }
                        }
                    }

                    if (const auto col_idx = doc.memberUint(*attrs, "COLOR_0"); col_idx.has_value() && *col_idx < accessors.size()) {
                        const auto& col_acc = accessors[*col_idx];
                        const auto  cs      = componentByteSize(col_acc.component_type);
                        if ((col_acc.num_components == 3u || col_acc.num_components == 4u) && cs > 0u && col_acc.count == pos_acc.count) {
                            if (const auto col_ptr = resolveAccessorPointer(col_acc, views, buffers)) {
                                for (auto vi = size_t{0u}; vi < pos_acc.count; ++vi) {
                                    const auto* p = col_ptr->first + vi * col_ptr->second;
                                    const auto  r = readNormalizedOrFloat(p, col_acc.component_type);
                                    const auto  g = readNormalizedOrFloat(p + cs, col_acc.component_type);
                                    const auto  b = readNormalizedOrFloat(p + cs * 2u, col_acc.component_type);
                                    const auto  a = (col_acc.num_components == 4u) ? readNormalizedOrFloat(p + cs * 3u, col_acc.component_type) : 1.0f;
                                    mesh_data.vertices[vi].color = {r, g, b, a};
                                }
                            }
                        }
                    }

                    if (const auto idx_acc_id = doc.memberUint(*prim, "indices"); idx_acc_id.has_value()) {
                        if (*idx_acc_id >= accessors.size()) {
                            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF primitive indices accessor is out of range.");
                        }
                        const auto& i_acc = accessors[*idx_acc_id];
                        if (i_acc.num_components != 1u) {
                            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF indices accessor must be SCALAR.");
                        }
                        const auto i_ptr = resolveAccessorPointer(i_acc, views, buffers);
                        if (!i_ptr.has_value()) {
                            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF indices accessor exceeds bufferView bounds.");
                        }
                        mesh_data.indices.reserve(i_acc.count);
                        for (auto ii = size_t{0u}; ii < i_acc.count; ++ii) {
                            const auto* p   = i_ptr->first + ii * i_ptr->second;
                            auto        idx = uint32_t{0u};
                            if (i_acc.component_type == comp_u8) {
                                idx = static_cast<uint32_t>(std::to_integer<uint8_t>(*p));
                            }
                            else if (i_acc.component_type == comp_u16) {
                                idx = static_cast<uint32_t>(readLe16(p));
                            }
                            else if (i_acc.component_type == comp_u32) {
                                idx = readLe32(p);
                            }
                            else {
                                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF indices componentType is unsupported.");
                            }
                            if (idx >= mesh_data.vertices.size()) {
                                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF index exceeds vertex count.");
                            }
                            mesh_data.indices.push_back(idx);
                        }
                    }
                    else {
                        mesh_data.indices.resize(mesh_data.vertices.size());
                        for (auto ii = size_t{0u}; ii < mesh_data.vertices.size(); ++ii) {
                            mesh_data.indices[ii] = static_cast<uint32_t>(ii);
                        }
                    }

                    if (!has_normals) {
                        generateFlatNormals(mesh_data);
                    }

                    auto skin_weights = std::vector<aru::render3d::SkinVertexWeights>{};
                    const auto j_idx_opt = doc.memberUint(*attrs, "JOINTS_0");
                    const auto w_idx_opt = doc.memberUint(*attrs, "WEIGHTS_0");
                    if (j_idx_opt.has_value() && w_idx_opt.has_value() &&
                        *j_idx_opt < accessors.size() && *w_idx_opt < accessors.size()) {
                        const auto& j_acc = accessors[*j_idx_opt];
                        const auto& w_acc = accessors[*w_idx_opt];
                        const auto  j_cs  = componentByteSize(j_acc.component_type);
                        const auto  w_cs  = componentByteSize(w_acc.component_type);
                        if (j_acc.num_components == 4u && (j_acc.component_type == comp_u8 || j_acc.component_type == comp_u16) &&
                            w_acc.num_components == 4u && (w_acc.component_type == comp_float || w_acc.component_type == comp_u8 || w_acc.component_type == comp_u16) &&
                            j_acc.count == pos_acc.count && w_acc.count == pos_acc.count && j_cs > 0u && w_cs > 0u) {
                            const auto j_ptr = resolveAccessorPointer(j_acc, views, buffers);
                            const auto w_ptr = resolveAccessorPointer(w_acc, views, buffers);
                            if (j_ptr.has_value() && w_ptr.has_value()) {
                                skin_weights.resize(pos_acc.count);
                                for (auto vi = size_t{0u}; vi < pos_acc.count; ++vi) {
                                    const auto* jp = j_ptr->first + vi * j_ptr->second;
                                    const auto* wp = w_ptr->first + vi * w_ptr->second;
                                    auto&       sw = skin_weights[vi];
                                    auto        sum = 0.0f;
                                    for (auto k = size_t{0u}; k < 4u; ++k) {
                                        sw.joints[k] = (j_acc.component_type == comp_u8)
                                                           ? static_cast<uint16_t>(std::to_integer<uint8_t>(*(jp + k)))
                                                           : readLe16(jp + k * 2u);
                                        const auto w = readNormalizedOrFloat(wp + k * w_cs, w_acc.component_type);
                                        sw.weights[k] = (std::isfinite(w) && w > 0.0f) ? w : 0.0f;
                                        sum += sw.weights[k];
                                    }
                                    if (sum > 1.0e-5f) {
                                        const auto inv = 1.0f / sum;
                                        for (auto& w : sw.weights) {
                                            w *= inv;
                                        }
                                    }
                                    else {
                                        sw.joints  = {0u, 0u, 0u, 0u};
                                        sw.weights = {1.0f, 0.0f, 0.0f, 0.0f};
                                    }
                                }
                            }
                        }
                    }

                    const auto mat_idx = doc.memberUint(*prim, "material").value_or(aru::render3d::invalid_gltf_index);
                    pm.primitives.push_back(ParsedPrimitive{
                        .mesh           = std::move(mesh_data),
                        .skin_weights   = std::move(skin_weights),
                        .material_index = (mat_idx < asset.materials.size()) ? mat_idx : aru::render3d::invalid_gltf_index
                    });
                }
                parsed_meshes.push_back(std::move(pm));
            }
        }

        // 8. Pre-parse scene graph nodes (for skins, animations, and hierarchy traversal).
        struct ParsedNode {
            std::string           name{};
            int32_t               parent_node_index{-1};
            aru::math::Vec3       translation{0.0f, 0.0f, 0.0f};
            aru::math::Quat       rotation{aru::math::Quat::identity()};
            aru::math::Vec3       scale{1.0f, 1.0f, 1.0f};
            aru::math::Mat4       local_matrix{aru::math::Mat4::identity()};
            uint32_t              mesh_index{aru::render3d::invalid_gltf_index};
            uint32_t              skin_index{aru::render3d::invalid_gltf_index};
            std::vector<uint32_t> children{};
        };

        auto parsed_nodes = std::vector<ParsedNode>{};
        const auto* nodes_arr = doc.findMember(root, "nodes");
        if (nodes_arr != nullptr && nodes_arr->type == JsonType::Array && !nodes_arr->array_vals.empty()) {
            parsed_nodes.resize(nodes_arr->array_vals.size());
            for (auto ni = size_t{0u}; ni < nodes_arr->array_vals.size(); ++ni) {
                const auto* node_obj = doc.at(*nodes_arr, ni);
                if (node_obj == nullptr || node_obj->type != JsonType::Object) {
                    continue;
                }
                auto& pn = parsed_nodes[ni];
                if (const auto nm = doc.memberString(*node_obj, "name")) {
                    pn.name = std::string{*nm};
                }
                if (const auto* tr = doc.findMember(*node_obj, "translation"); tr != nullptr && tr->type == JsonType::Array && tr->array_vals.size() == 3u) {
                    pn.translation = {
                        static_cast<float>(doc.at(*tr, 0u)->num_val),
                        static_cast<float>(doc.at(*tr, 1u)->num_val),
                        static_cast<float>(doc.at(*tr, 2u)->num_val)
                    };
                }
                if (const auto* rot = doc.findMember(*node_obj, "rotation"); rot != nullptr && rot->type == JsonType::Array && rot->array_vals.size() == 4u) {
                    pn.rotation = aru::math::Quat{
                        static_cast<float>(doc.at(*rot, 0u)->num_val),
                        static_cast<float>(doc.at(*rot, 1u)->num_val),
                        static_cast<float>(doc.at(*rot, 2u)->num_val),
                        static_cast<float>(doc.at(*rot, 3u)->num_val)
                    }.normalize();
                }
                if (const auto* sc = doc.findMember(*node_obj, "scale"); sc != nullptr && sc->type == JsonType::Array && sc->array_vals.size() == 3u) {
                    pn.scale = {
                        static_cast<float>(doc.at(*sc, 0u)->num_val),
                        static_cast<float>(doc.at(*sc, 1u)->num_val),
                        static_cast<float>(doc.at(*sc, 2u)->num_val)
                    };
                }
                pn.local_matrix = computeNodeLocalMatrix(doc, *node_obj);
                pn.mesh_index   = doc.memberUint(*node_obj, "mesh").value_or(aru::render3d::invalid_gltf_index);
                pn.skin_index   = doc.memberUint(*node_obj, "skin").value_or(aru::render3d::invalid_gltf_index);
                if (const auto* children = doc.findMember(*node_obj, "children"); children != nullptr && children->type == JsonType::Array) {
                    for (auto ci = size_t{0u}; ci < children->array_vals.size(); ++ci) {
                        const auto* ch_val = doc.at(*children, ci);
                        if (ch_val != nullptr && ch_val->type == JsonType::Number && ch_val->num_val >= 0.0) {
                            const auto ch_idx = static_cast<uint32_t>(ch_val->num_val);
                            if (ch_idx < parsed_nodes.size()) {
                                pn.children.push_back(ch_idx);
                            }
                        }
                    }
                }
            }
            for (auto ni = size_t{0u}; ni < parsed_nodes.size(); ++ni) {
                for (const auto ch_idx : parsed_nodes[ni].children) {
                    if (ch_idx < parsed_nodes.size() && parsed_nodes[ch_idx].parent_node_index < 0) {
                        parsed_nodes[ch_idx].parent_node_index = static_cast<int32_t>(ni);
                    }
                }
            }
        }

        // 9. Parse skins (skeletons & inverse bind matrices).
        auto skin_node_to_joint = std::vector<std::vector<int32_t>>{};
        if (const auto* skin_arr = doc.findMember(root, "skins"); skin_arr != nullptr && skin_arr->type == JsonType::Array) {
            asset.skeletons.reserve(skin_arr->array_vals.size());
            skin_node_to_joint.reserve(skin_arr->array_vals.size());
            for (auto si = size_t{0u}; si < skin_arr->array_vals.size(); ++si) {
                const auto* skin_obj = doc.at(*skin_arr, si);
                auto        skel     = aru::render3d::SkeletonData{};
                auto        node_map = std::vector<int32_t>(parsed_nodes.size(), -1);
                if (skin_obj != nullptr && skin_obj->type == JsonType::Object) {
                    if (const auto nm = doc.memberString(*skin_obj, "name")) {
                        skel.name = std::string{*nm};
                    }
                    const auto* joints_arr = doc.findMember(*skin_obj, "joints");
                    if (joints_arr != nullptr && joints_arr->type == JsonType::Array) {
                        const auto joint_count = std::min(joints_arr->array_vals.size(), static_cast<size_t>(aru::render3d::max_skin_joints));
                        auto       joint_nodes = std::vector<uint32_t>(joint_count, aru::render3d::invalid_gltf_index);
                        skel.joints.resize(joint_count);

                        for (auto ji = size_t{0u}; ji < joint_count; ++ji) {
                            const auto* jv = doc.at(*joints_arr, ji);
                            if (jv != nullptr && jv->type == JsonType::Number && jv->num_val >= 0.0) {
                                const auto node_idx = static_cast<uint32_t>(jv->num_val);
                                if (node_idx < parsed_nodes.size()) {
                                    joint_nodes[ji]    = node_idx;
                                    node_map[node_idx] = static_cast<int32_t>(ji);
                                    const auto& pn     = parsed_nodes[node_idx];
                                    skel.joints[ji].name             = pn.name;
                                    skel.joints[ji].rest_translation = pn.translation;
                                    skel.joints[ji].rest_rotation    = pn.rotation;
                                    skel.joints[ji].rest_scale       = pn.scale;
                                }
                            }
                        }

                        // Resolve joint parent indices within this skeleton.
                        for (auto ji = size_t{0u}; ji < joint_count; ++ji) {
                            if (joint_nodes[ji] == aru::render3d::invalid_gltf_index) {
                                continue;
                            }
                            auto p_node = parsed_nodes[joint_nodes[ji]].parent_node_index;
                            auto depth  = uint32_t{0u};
                            while (p_node >= 0 && static_cast<size_t>(p_node) < parsed_nodes.size() && depth < max_node_depth) {
                                if (node_map[static_cast<size_t>(p_node)] >= 0) {
                                    skel.joints[ji].parent_index = node_map[static_cast<size_t>(p_node)];
                                    break;
                                }
                                p_node = parsed_nodes[static_cast<size_t>(p_node)].parent_node_index;
                                ++depth;
                            }
                        }

                        // Read optional inverseBindMatrices (MAT4 FLOAT, column-major).
                        if (const auto ibm_idx = doc.memberUint(*skin_obj, "inverseBindMatrices"); ibm_idx.has_value() && *ibm_idx < accessors.size()) {
                            const auto& ibm_acc = accessors[*ibm_idx];
                            if (ibm_acc.component_type == comp_float && ibm_acc.num_components == 16u) {
                                if (const auto ibm_ptr = resolveAccessorPointer(ibm_acc, views, buffers)) {
                                    const auto copy_count = std::min(joint_count, ibm_acc.count);
                                    for (auto ji = size_t{0u}; ji < copy_count; ++ji) {
                                        const auto* mp = ibm_ptr->first + ji * ibm_ptr->second;
                                        auto        m  = aru::math::Mat4{};
                                        for (auto c = size_t{0u}; c < 4u; ++c) {
                                            const auto* cp = mp + c * 16u;
                                            m[c] = {
                                                readFloatLe(cp + 0u),
                                                readFloatLe(cp + 4u),
                                                readFloatLe(cp + 8u),
                                                readFloatLe(cp + 12u)
                                            };
                                        }
                                        skel.joints[ji].inverse_bind_matrix = m;
                                    }
                                }
                            }
                        }
                    }
                }
                asset.skeletons.push_back(std::move(skel));
                skin_node_to_joint.push_back(std::move(node_map));
            }
        }

        // 10. Parse animations (STEP / LINEAR TRS & Quaternion channels).
        if (const auto* anim_arr = doc.findMember(root, "animations"); anim_arr != nullptr && anim_arr->type == JsonType::Array) {
            asset.animations.reserve(anim_arr->array_vals.size());
            for (auto ai = size_t{0u}; ai < anim_arr->array_vals.size(); ++ai) {
                const auto* anim_obj = doc.at(*anim_arr, ai);
                if (anim_obj == nullptr || anim_obj->type != JsonType::Object) {
                    continue;
                }
                auto clip = aru::render3d::AnimationClip{};
                if (const auto nm = doc.memberString(*anim_obj, "name")) {
                    clip.name = std::string{*nm};
                }
                const auto* samplers_arr = doc.findMember(*anim_obj, "samplers");
                const auto* channels_arr = doc.findMember(*anim_obj, "channels");
                if (samplers_arr == nullptr || samplers_arr->type != JsonType::Array ||
                    channels_arr == nullptr || channels_arr->type != JsonType::Array) {
                    continue;
                }

                auto skel_bound = false;
                for (auto ci = size_t{0u}; ci < channels_arr->array_vals.size(); ++ci) {
                    const auto* ch_obj = doc.at(*channels_arr, ci);
                    if (ch_obj == nullptr || ch_obj->type != JsonType::Object) {
                        continue;
                    }
                    const auto sampler_idx = doc.memberUint(*ch_obj, "sampler");
                    const auto* target_obj = doc.findMember(*ch_obj, "target");
                    if (!sampler_idx.has_value() || *sampler_idx >= samplers_arr->array_vals.size() ||
                        target_obj == nullptr || target_obj->type != JsonType::Object) {
                        continue;
                    }
                    const auto target_node = doc.memberUint(*target_obj, "node");
                    const auto path_str    = doc.memberString(*target_obj, "path");
                    if (!target_node.has_value() || !path_str.has_value()) {
                        continue;
                    }

                    auto path = aru::render3d::AnimTargetPath::Translation;
                    auto expected_comps = uint32_t{3u};
                    if (*path_str == "translation") {
                        path           = aru::render3d::AnimTargetPath::Translation;
                        expected_comps = 3u;
                    }
                    else if (*path_str == "rotation") {
                        path           = aru::render3d::AnimTargetPath::Rotation;
                        expected_comps = 4u;
                    }
                    else if (*path_str == "scale") {
                        path           = aru::render3d::AnimTargetPath::Scale;
                        expected_comps = 3u;
                    }
                    else {
                        continue;
                    }

                    // Match target node to a skin joint.
                    auto matched_skin  = uint32_t{0u};
                    auto matched_joint = int32_t{-1};
                    for (auto si = size_t{0u}; si < skin_node_to_joint.size(); ++si) {
                        if (*target_node < skin_node_to_joint[si].size() && skin_node_to_joint[si][*target_node] >= 0) {
                            matched_skin  = static_cast<uint32_t>(si);
                            matched_joint = skin_node_to_joint[si][*target_node];
                            break;
                        }
                    }
                    if (matched_joint < 0) {
                        continue;
                    }
                    if (!skel_bound) {
                        clip.skeleton_index = matched_skin;
                        skel_bound          = true;
                    }
                    else if (matched_skin != clip.skeleton_index) {
                        continue;
                    }

                    const auto* smp_obj = doc.at(*samplers_arr, *sampler_idx);
                    if (smp_obj == nullptr || smp_obj->type != JsonType::Object) {
                        continue;
                    }
                    const auto in_idx  = doc.memberUint(*smp_obj, "input");
                    const auto out_idx = doc.memberUint(*smp_obj, "output");
                    if (!in_idx.has_value() || !out_idx.has_value() ||
                        *in_idx >= accessors.size() || *out_idx >= accessors.size()) {
                        continue;
                    }
                    const auto& in_acc  = accessors[*in_idx];
                    const auto& out_acc = accessors[*out_idx];
                    if (in_acc.component_type != comp_float || in_acc.num_components != 1u ||
                        out_acc.component_type != comp_float || out_acc.num_components != expected_comps ||
                        in_acc.count == 0u || out_acc.count < in_acc.count) {
                        continue;
                    }
                    const auto in_ptr  = resolveAccessorPointer(in_acc, views, buffers);
                    const auto out_ptr = resolveAccessorPointer(out_acc, views, buffers);
                    if (!in_ptr.has_value() || !out_ptr.has_value()) {
                        continue;
                    }

                    auto interp = aru::render3d::AnimInterpolation::Linear;
                    if (const auto interp_str = doc.memberString(*smp_obj, "interpolation"); interp_str.has_value() && *interp_str == "STEP") {
                        interp = aru::render3d::AnimInterpolation::Step;
                    }

                    auto channel = aru::render3d::AnimChannel{
                        .target_joint_index = static_cast<uint32_t>(matched_joint),
                        .path               = path,
                        .interpolation      = interp
                    };
                    channel.times.resize(in_acc.count);
                    channel.values.resize(in_acc.count);
                    for (auto ki = size_t{0u}; ki < in_acc.count; ++ki) {
                        const auto t = readFloatLe(in_ptr->first + ki * in_ptr->second);
                        channel.times[ki] = t;
                        clip.duration     = std::max(clip.duration, t);
                        const auto* vp    = out_ptr->first + ki * out_ptr->second;
                        if (expected_comps == 4u) {
                            channel.values[ki] = {readFloatLe(vp + 0u), readFloatLe(vp + 4u), readFloatLe(vp + 8u), readFloatLe(vp + 12u)};
                        }
                        else {
                            channel.values[ki] = {readFloatLe(vp + 0u), readFloatLe(vp + 4u), readFloatLe(vp + 8u), 0.0f};
                        }
                    }
                    clip.channels.push_back(std::move(channel));
                }

                if (!clip.channels.empty()) {
                    asset.animations.push_back(std::move(clip));
                }
            }
        }

        // 11. Traverse scene graph nodes to emit positioned primitives.
        if (!parsed_nodes.empty()) {
            auto visited_node = std::vector<bool>(parsed_nodes.size(), false);
            auto emit_node    = [&](auto&& self, uint32_t node_idx, const aru::math::Mat4& parent_mat, uint32_t depth) -> void {
                if (depth > max_node_depth || node_idx >= parsed_nodes.size() || visited_node[node_idx]) {
                    return;
                }
                visited_node[node_idx] = true;
                const auto& pn         = parsed_nodes[node_idx];
                const auto  world_mat  = parent_mat * pn.local_matrix;
                if (pn.mesh_index < parsed_meshes.size()) {
                    const auto& pm       = parsed_meshes[pn.mesh_index];
                    const auto  skin_idx = (pn.skin_index < asset.skeletons.size()) ? pn.skin_index : aru::render3d::invalid_gltf_index;
                    for (const auto& pp : pm.primitives) {
                        asset.primitives.push_back(aru::render3d::GltfPrimitiveData{
                            .name           = pm.name,
                            .mesh           = pp.mesh,
                            .material_index = pp.material_index,
                            .node_matrix    = world_mat,
                            .skin_weights   = pp.skin_weights,
                            .skin_index     = (skin_idx != aru::render3d::invalid_gltf_index && !pp.skin_weights.empty()) ? skin_idx : aru::render3d::invalid_gltf_index
                        });
                    }
                }
                for (const auto ch_idx : pn.children) {
                    self(self, ch_idx, world_mat, depth + 1u);
                }
                visited_node[node_idx] = false;
            };

            const auto  scene_idx  = doc.memberUint(root, "scene").value_or(0u);
            const auto* scenes_arr = doc.findMember(root, "scenes");
            if (scenes_arr != nullptr && scenes_arr->type == JsonType::Array && scene_idx < scenes_arr->array_vals.size()) {
                const auto* scene_obj = doc.at(*scenes_arr, scene_idx);
                if (const auto* root_nodes = (scene_obj != nullptr) ? doc.findMember(*scene_obj, "nodes") : nullptr; root_nodes != nullptr && root_nodes->type == JsonType::Array) {
                    for (auto ri = size_t{0u}; ri < root_nodes->array_vals.size(); ++ri) {
                        const auto* r_val = doc.at(*root_nodes, ri);
                        if (r_val != nullptr && r_val->type == JsonType::Number && r_val->num_val >= 0.0) {
                            emit_node(emit_node, static_cast<uint32_t>(r_val->num_val), aru::math::Mat4::identity(), 0u);
                        }
                    }
                }
            }
        }

        if (asset.primitives.empty() && !parsed_meshes.empty()) {
            for (const auto& pm : parsed_meshes) {
                for (const auto& pp : pm.primitives) {
                    asset.primitives.push_back(aru::render3d::GltfPrimitiveData{
                        .name           = pm.name,
                        .mesh           = pp.mesh,
                        .material_index = pp.material_index,
                        .node_matrix    = aru::math::Mat4::identity(),
                        .skin_weights   = pp.skin_weights,
                        .skin_index     = aru::render3d::invalid_gltf_index
                    });
                }
            }
        }

        if (asset.primitives.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "glTF asset contains no triangle mesh primitives.");
        }
        return asset;
    }
}

namespace aru::render3d {
    aru::base::Result<GltfAsset> loadGlbMemory(std::span<const std::byte> glb_bytes, std::string_view base_dir) {
        if (glb_bytes.size() < 20u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "GLB buffer is smaller than the minimum 20-byte header.");
        }
        const auto magic        = readLe32(glb_bytes.data());
        const auto version      = readLe32(glb_bytes.data() + 4u);
        const auto total_length = static_cast<size_t>(readLe32(glb_bytes.data() + 8u));
        if (magic != glb_magic) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "GLB magic header is invalid.");
        }
        if (version != 2u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Only glTF/GLB version 2 is supported.");
        }
        if (total_length < 20u || total_length > glb_bytes.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "GLB total length exceeds provided buffer.");
        }

        auto json_span = std::string_view{};
        auto bin_span  = std::span<const std::byte>{};
        auto offset    = size_t{12u};

        while (offset + 8u <= total_length) {
            const auto chunk_len  = static_cast<size_t>(readLe32(glb_bytes.data() + offset));
            const auto chunk_type = readLe32(glb_bytes.data() + offset + 4u);
            offset += 8u;
            if (chunk_len > total_length - offset) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "GLB chunk length exceeds file bounds.");
            }
            if (chunk_type == glb_chunk_json && json_span.empty()) {
                json_span = std::string_view{reinterpret_cast<const char*>(glb_bytes.data() + offset), chunk_len};
            }
            else if (chunk_type == glb_chunk_bin && bin_span.empty()) {
                bin_span = std::span<const std::byte>{glb_bytes.data() + offset, chunk_len};
            }
            offset += chunk_len;
        }

        if (json_span.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "GLB file is missing its JSON chunk.");
        }
        return parseGltfJsonAndBuffers(json_span, bin_span, base_dir);
    }

    aru::base::Result<GltfAsset> loadGltfFile(std::string_view path) {
        auto raw_bytes = readBinaryFile(path);
        if (!raw_bytes) {
            return std::unexpected(raw_bytes.error());
        }
        const auto base_dir = std::filesystem::path{path}.parent_path().string();
        if (raw_bytes->size() >= 4u && readLe32(raw_bytes->data()) == glb_magic) {
            return loadGlbMemory(*raw_bytes, base_dir);
        }
        const auto json_text = std::string_view{reinterpret_cast<const char*>(raw_bytes->data()), raw_bytes->size()};
        return parseGltfJsonAndBuffers(json_text, {}, base_dir);
    }

    aru::base::Result<GltfGpuAsset> uploadGltfAsset(
        aru::graphics::Device&       device,
        aru::graphics::SamplerHandle sampler,
        const GltfAsset&             asset
    ) {
        auto gpu_asset      = GltfGpuAsset{};
        gpu_asset.materials = asset.materials;

        gpu_asset.textures.reserve(asset.images.size());
        for (const auto& img : asset.images) {
            if (img.width == 0u || img.height == 0u || img.rgba8_pixels.empty()) {
                gpu_asset.textures.push_back({});
                continue;
            }
            auto tex_res = aru::render2d::createTexture2D(device, sampler, img);
            if (!tex_res) {
                destroyGltfAsset(device, gpu_asset);
                return std::unexpected(tex_res.error());
            }
            gpu_asset.textures.push_back(*tex_res);
        }

        gpu_asset.primitives.reserve(asset.primitives.size());
        for (const auto& prim : asset.primitives) {
            auto mesh_res = uploadMesh(device, prim.mesh);
            if (!mesh_res) {
                destroyGltfAsset(device, gpu_asset);
                return std::unexpected(mesh_res.error());
            }
            gpu_asset.primitives.push_back(GltfGpuPrimitive{
                .name           = prim.name,
                .mesh           = *mesh_res,
                .material_index = prim.material_index,
                .node_matrix    = prim.node_matrix
            });
        }
        return gpu_asset;
    }

    void destroyGltfAsset(aru::graphics::Device& device, GltfGpuAsset& asset) noexcept {
        for (auto& prim : asset.primitives) {
            destroyMesh(device, prim.mesh);
        }
        asset.primitives.clear();

        for (auto& tex : asset.textures) {
            aru::render2d::destroyTexture2D(device, tex);
        }
        asset.textures.clear();
        asset.materials.clear();
    }
}
