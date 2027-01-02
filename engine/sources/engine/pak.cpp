module;
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <filesystem>
#include <fstream>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module aru.engine;

import aru.core;
import :Pak;

namespace {
    inline constexpr auto arupak_magic           = std::array<char, 8>{'A', 'R', 'U', 'P', 'A', 'K', '1', '\0'};
    inline constexpr auto arupak_header_size     = size_t{32u};
    inline constexpr auto arupak_toc_fixed_size  = size_t{40u};
    inline constexpr auto arupak_max_entry_count = uint32_t{1'000'000u};
    inline constexpr auto arupak_alignment       = uint64_t{8u};

    constexpr auto crc32_table = []() constexpr noexcept {
        auto table = std::array<uint32_t, 256>{};
        for (auto i = uint32_t{0u}; i < 256u; ++i) {
            auto c = i;
            for (auto bit = 0; bit < 8; ++bit) {
                c = (c & 1u) ? (0xEDB88320u ^ (c >> 1u)) : (c >> 1u);
            }
            table[i] = c;
        }
        return table;
    }();

    [[nodiscard]] uint64_t alignUp8(uint64_t value) noexcept {
        return (value + (arupak_alignment - 1u)) & ~(arupak_alignment - 1u);
    }

    void appendLe32(std::vector<std::byte>& out, uint32_t v) {
        const auto* p = reinterpret_cast<const std::byte*>(&v);
        out.insert(out.end(), p, p + 4u);
    }

    void appendLe64(std::vector<std::byte>& out, uint64_t v) {
        const auto* p = reinterpret_cast<const std::byte*>(&v);
        out.insert(out.end(), p, p + 8u);
    }

    [[nodiscard]] uint32_t readLe32(const std::byte* p) noexcept {
        auto v = uint32_t{0u};
        std::memcpy(&v, p, sizeof(v));
        return v;
    }

    [[nodiscard]] uint64_t readLe64(const std::byte* p) noexcept {
        auto v = uint64_t{0u};
        std::memcpy(&v, p, sizeof(v));
        return v;
    }

    [[nodiscard]] aru::base::Result<std::vector<aru::engine::PakEntryInfo>> parseTocBytes(
        std::span<const std::byte> toc_bytes,
        uint32_t                   expected_entry_count,
        uint64_t                   payload_limit_offset
    ) {
        if (expected_entry_count > arupak_max_entry_count) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUPAK entry count exceeds maximum allowed limit.");
        }

        auto entries = std::vector<aru::engine::PakEntryInfo>{};
        entries.reserve(expected_entry_count);

        auto cursor = size_t{0u};
        for (auto i = uint32_t{0u}; i < expected_entry_count; ++i) {
            if (toc_bytes.size() - cursor < arupak_toc_fixed_size) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUPAK TOC is truncated.");
            }
            const auto* p           = toc_bytes.data() + cursor;
            const auto  path_hash   = readLe64(p + 0u);
            const auto  asset_kind  = readLe32(p + 8u);
            // flags at offset 12 (reserved, currently 0u)
            const auto  data_offset = readLe64(p + 16u);
            const auto  data_size   = readLe64(p + 24u);
            const auto  crc32       = readLe32(p + 32u);
            const auto  path_len    = readLe32(p + 36u);
            cursor += arupak_toc_fixed_size;

            if (path_len == 0u || toc_bytes.size() - cursor < static_cast<size_t>(path_len)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUPAK TOC path length is invalid or truncated.");
            }
            const auto raw_path  = std::string_view{reinterpret_cast<const char*>(toc_bytes.data() + cursor), static_cast<size_t>(path_len)};
            cursor += static_cast<size_t>(path_len);

            if (data_offset < arupak_header_size || data_offset > payload_limit_offset || data_size > (payload_limit_offset - data_offset)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "ARUPAK entry payload range exceeds archive bounds.");
            }

            entries.push_back(aru::engine::PakEntryInfo{
                .virtual_path = std::string{raw_path},
                .path_hash    = path_hash,
                .asset_kind   = asset_kind,
                .data_offset  = data_offset,
                .data_size    = data_size,
                .crc32        = crc32
            });
        }

        if (cursor != toc_bytes.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUPAK TOC contains unexpected trailing bytes.");
        }
        return entries;
    }

    [[nodiscard]] aru::base::Result<void> parseHeader(
        std::span<const std::byte> header_bytes,
        uint64_t                   total_file_size,
        uint32_t&                  out_entry_count,
        uint64_t&                  out_toc_offset,
        uint64_t&                  out_toc_size
    ) {
        if (header_bytes.size() < arupak_header_size || total_file_size < arupak_header_size) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUPAK buffer is smaller than 32-byte header.");
        }
        if (std::memcmp(header_bytes.data(), arupak_magic.data(), arupak_magic.size()) != 0) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUPAK magic header is invalid.");
        }
        const auto version     = readLe32(header_bytes.data() + 8u);
        const auto entry_count = readLe32(header_bytes.data() + 12u);
        const auto toc_offset  = readLe64(header_bytes.data() + 16u);
        const auto toc_size    = readLe64(header_bytes.data() + 24u);

        if (version != aru::engine::arupak_version) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Unsupported ARUPAK bundle version.");
        }
        if (entry_count > arupak_max_entry_count) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUPAK entry count exceeds maximum allowed limit.");
        }
        if (toc_offset < arupak_header_size || toc_offset > total_file_size || toc_size > (total_file_size - toc_offset)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "ARUPAK TOC offset/size exceeds archive bounds.");
        }

        out_entry_count = entry_count;
        out_toc_offset  = toc_offset;
        out_toc_size    = toc_size;
        return {};
    }
}

namespace aru::engine {
    uint32_t computeCrc32(std::span<const std::byte> data) noexcept {
        auto crc = uint32_t{0xFFFFFFFFu};
        for (const auto b : data) {
            const auto idx = static_cast<size_t>((crc ^ std::to_integer<uint8_t>(b)) & 0xFFu);
            crc            = crc32_table[idx] ^ (crc >> 8u);
        }
        return crc ^ 0xFFFFFFFFu;
    }

    std::string normalizeVirtualPath(std::string_view path) {
        auto normalized = std::string{};
        normalized.reserve(path.size());
        auto prev_slash = false;
        for (const auto ch : path) {
            if (ch == '\\' || ch == '/') {
                if (!normalized.empty() && !prev_slash) {
                    normalized.push_back('/');
                }
                prev_slash = true;
            }
            else {
                normalized.push_back(ch);
                prev_slash = false;
            }
        }
        while (normalized.starts_with("./")) {
            normalized.erase(0u, 2u);
        }
        while (!normalized.empty() && normalized.back() == '/') {
            normalized.pop_back();
        }
        return normalized;
    }

    uint64_t hashVirtualPath(std::string_view virtual_path) noexcept {
        const auto norm = normalizeVirtualPath(virtual_path);
        auto       hash = uint64_t{14695981039346656037ull};
        for (const auto ch : norm) {
            hash ^= static_cast<uint64_t>(static_cast<uint8_t>(ch));
            hash *= uint64_t{1099511628211ull};
        }
        return hash;
    }

    aru::base::Result<void> PakBuilder::addBytes(std::string_view virtual_path, uint32_t asset_kind, std::span<const std::byte> data) {
        const auto norm = normalizeVirtualPath(virtual_path);
        if (norm.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUPAK virtual path must not be empty.");
        }
        const auto hash = hashVirtualPath(norm);
        for (const auto& existing : pending_entries) {
            if (existing.virtual_path == norm || existing.path_hash == hash) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Duplicate ARUPAK virtual path: " + norm);
            }
        }
        pending_entries.push_back(PendingEntry{
            .virtual_path = norm,
            .path_hash    = hash,
            .asset_kind   = asset_kind,
            .payload      = std::vector<std::byte>(data.begin(), data.end())
        });
        return {};
    }

    aru::base::Result<void> PakBuilder::addText(std::string_view virtual_path, uint32_t asset_kind, std::string_view text) {
        const auto bytes = std::span<const std::byte>{reinterpret_cast<const std::byte*>(text.data()), text.size()};
        return addBytes(virtual_path, asset_kind, bytes);
    }

    aru::base::Result<void> PakBuilder::addFile(std::string_view virtual_path, uint32_t asset_kind, std::string_view source_file_path) {
        if (source_file_path.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Source file path must not be empty.");
        }
        auto file = std::ifstream{std::filesystem::path{source_file_path}, std::ios::binary | std::ios::ate};
        if (!file.is_open()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to open source file for ARUPAK: " + std::string{source_file_path});
        }
        const auto end_pos = file.tellg();
        if (end_pos < 0) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to determine source file size.");
        }
        auto bytes = std::vector<std::byte>(static_cast<size_t>(end_pos));
        file.seekg(0, std::ios::beg);
        if (!bytes.empty() && !file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to read source file bytes.");
        }
        return addBytes(virtual_path, asset_kind, bytes);
    }

    aru::base::Result<std::vector<std::byte>> PakBuilder::buildToMemory() const {
        if (pending_entries.size() > static_cast<size_t>(arupak_max_entry_count)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "ARUPAK entry count exceeds maximum allowed limit.");
        }

        auto out = std::vector<std::byte>{};
        out.resize(arupak_header_size, std::byte{0u});

        struct WrittenMeta {
            const PendingEntry* entry{};
            uint64_t            offset{0u};
            uint64_t            size{0u};
            uint32_t            crc32{0u};
        };
        auto metas = std::vector<WrittenMeta>{};
        metas.reserve(pending_entries.size());

        for (const auto& e : pending_entries) {
            const auto aligned = alignUp8(static_cast<uint64_t>(out.size()));
            if (aligned > static_cast<uint64_t>(out.size())) {
                out.resize(static_cast<size_t>(aligned), std::byte{0u});
            }
            const auto offset = static_cast<uint64_t>(out.size());
            const auto size   = static_cast<uint64_t>(e.payload.size());
            const auto crc    = computeCrc32(e.payload);
            out.insert(out.end(), e.payload.begin(), e.payload.end());
            metas.push_back(WrittenMeta{.entry = &e, .offset = offset, .size = size, .crc32 = crc});
        }

        const auto toc_offset = alignUp8(static_cast<uint64_t>(out.size()));
        if (toc_offset > static_cast<uint64_t>(out.size())) {
            out.resize(static_cast<size_t>(toc_offset), std::byte{0u});
        }

        for (const auto& m : metas) {
            appendLe64(out, m.entry->path_hash);
            appendLe32(out, m.entry->asset_kind);
            appendLe32(out, 0u); // reserved flags
            appendLe64(out, m.offset);
            appendLe64(out, m.size);
            appendLe32(out, m.crc32);
            appendLe32(out, static_cast<uint32_t>(m.entry->virtual_path.size()));
            for (const auto ch : m.entry->virtual_path) {
                out.push_back(static_cast<std::byte>(ch));
            }
        }

        const auto toc_size    = static_cast<uint64_t>(out.size()) - toc_offset;
        const auto entry_count = static_cast<uint32_t>(metas.size());

        std::memcpy(out.data(), arupak_magic.data(), arupak_magic.size());
        const auto ver = arupak_version;
        std::memcpy(out.data() + 8u, &ver, 4u);
        std::memcpy(out.data() + 12u, &entry_count, 4u);
        std::memcpy(out.data() + 16u, &toc_offset, 8u);
        std::memcpy(out.data() + 24u, &toc_size, 8u);

        return out;
    }

    aru::base::Result<void> PakBuilder::writeToFile(std::string_view output_pak_path) const {
        if (output_pak_path.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Output ARUPAK path must not be empty.");
        }
        auto blob_res = buildToMemory();
        if (!blob_res) {
            return std::unexpected(blob_res.error());
        }

        const auto path = std::filesystem::path{output_pak_path};
        if (path.has_parent_path()) {
            auto ec = std::error_code{};
            std::filesystem::create_directories(path.parent_path(), ec);
        }

        auto file = std::ofstream{path, std::ios::binary | std::ios::trunc};
        if (!file.is_open()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to open ARUPAK output file for writing.");
        }
        if (!blob_res->empty() &&
            !file.write(reinterpret_cast<const char*>(blob_res->data()), static_cast<std::streamsize>(blob_res->size()))) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to write ARUPAK output file.");
        }
        return {};
    }

    size_t PakBuilder::entryCount() const noexcept {
        return pending_entries.size();
    }

    void PakBuilder::clear() noexcept {
        pending_entries.clear();
    }

    aru::base::Result<void> PakArchive::openFile(std::string_view pak_file_path) {
        if (pak_file_path.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUPAK file path must not be empty.");
        }
        auto file = std::ifstream{std::filesystem::path{pak_file_path}, std::ios::binary | std::ios::ate};
        if (!file.is_open()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to open ARUPAK file: " + std::string{pak_file_path});
        }
        const auto end_pos = file.tellg();
        if (end_pos < static_cast<std::streamoff>(arupak_header_size)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUPAK file is smaller than 32-byte header.");
        }
        const auto total_size = static_cast<uint64_t>(end_pos);

        auto header = std::array<std::byte, arupak_header_size>{};
        file.seekg(0, std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(arupak_header_size))) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to read ARUPAK header.");
        }

        auto entry_count = uint32_t{0u};
        auto toc_offset  = uint64_t{0u};
        auto toc_size    = uint64_t{0u};
        if (const auto h_res = parseHeader(header, total_size, entry_count, toc_offset, toc_size); !h_res) {
            return h_res;
        }

        auto toc_bytes = std::vector<std::byte>(static_cast<size_t>(toc_size));
        if (toc_size > 0u) {
            file.seekg(static_cast<std::streamoff>(toc_offset), std::ios::beg);
            if (!file.read(reinterpret_cast<char*>(toc_bytes.data()), static_cast<std::streamsize>(toc_size))) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to read ARUPAK TOC.");
            }
        }

        auto entries_res = parseTocBytes(toc_bytes, entry_count, toc_offset);
        if (!entries_res) {
            return std::unexpected(entries_res.error());
        }

        entry_list        = std::move(*entries_res);
        memory_blob.clear();
        backing_file_path = std::string{pak_file_path};
        open_from_memory  = false;
        is_open           = true;
        return {};
    }

    aru::base::Result<void> PakArchive::openMemory(std::vector<std::byte> pak_bytes) {
        auto entry_count = uint32_t{0u};
        auto toc_offset  = uint64_t{0u};
        auto toc_size    = uint64_t{0u};
        if (const auto h_res = parseHeader(pak_bytes, static_cast<uint64_t>(pak_bytes.size()), entry_count, toc_offset, toc_size); !h_res) {
            return h_res;
        }

        const auto toc_span = std::span<const std::byte>{pak_bytes.data() + static_cast<size_t>(toc_offset), static_cast<size_t>(toc_size)};
        auto entries_res    = parseTocBytes(toc_span, entry_count, toc_offset);
        if (!entries_res) {
            return std::unexpected(entries_res.error());
        }

        entry_list        = std::move(*entries_res);
        memory_blob       = std::move(pak_bytes);
        backing_file_path.clear();
        open_from_memory  = true;
        is_open           = true;
        return {};
    }

    void PakArchive::close() noexcept {
        entry_list.clear();
        memory_blob.clear();
        backing_file_path.clear();
        open_from_memory = false;
        is_open          = false;
    }

    bool PakArchive::isOpen() const noexcept {
        return is_open;
    }

    size_t PakArchive::entryCount() const noexcept {
        return entry_list.size();
    }

    std::span<const PakEntryInfo> PakArchive::entries() const noexcept {
        return entry_list;
    }

    const PakEntryInfo* PakArchive::findEntry(std::string_view virtual_path) const noexcept {
        if (!is_open) {
            return nullptr;
        }
        const auto norm = normalizeVirtualPath(virtual_path);
        const auto hash = hashVirtualPath(norm);
        for (const auto& e : entry_list) {
            if (e.path_hash == hash && e.virtual_path == norm) {
                return &e;
            }
        }
        return nullptr;
    }

    bool PakArchive::contains(std::string_view virtual_path) const noexcept {
        return findEntry(virtual_path) != nullptr;
    }

    aru::base::Result<std::vector<std::byte>> PakArchive::readEntry(std::string_view virtual_path, bool verify_crc) const {
        if (!is_open) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "ARUPAK archive is not open.");
        }
        const auto* entry = findEntry(virtual_path);
        if (entry == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "ARUPAK entry not found: " + normalizeVirtualPath(virtual_path));
        }

        auto out = std::vector<std::byte>(static_cast<size_t>(entry->data_size));
        if (entry->data_size > 0u) {
            if (open_from_memory) {
                const auto offset = static_cast<size_t>(entry->data_offset);
                const auto size   = static_cast<size_t>(entry->data_size);
                if (offset > memory_blob.size() || size > memory_blob.size() - offset) {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "ARUPAK entry exceeds memory archive bounds.");
                }
                std::memcpy(out.data(), memory_blob.data() + offset, size);
            }
            else {
                auto file = std::ifstream{std::filesystem::path{backing_file_path}, std::ios::binary};
                if (!file.is_open()) {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to open backing ARUPAK file.");
                }
                file.seekg(static_cast<std::streamoff>(entry->data_offset), std::ios::beg);
                if (!file.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(entry->data_size))) {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to read ARUPAK entry payload.");
                }
            }
        }

        if (verify_crc && computeCrc32(out) != entry->crc32) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUPAK CRC-32 integrity check failed for: " + entry->virtual_path);
        }
        return out;
    }

    aru::base::Result<std::vector<uint32_t>> PakArchive::readSpirvWords(std::string_view virtual_path, bool verify_crc) const {
        auto bytes_res = readEntry(virtual_path, verify_crc);
        if (!bytes_res) {
            return std::unexpected(bytes_res.error());
        }
        if (bytes_res->empty() || (bytes_res->size() % sizeof(uint32_t)) != 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ARUPAK SPIR-V entry is empty or not 4-byte aligned.");
        }
        auto words = std::vector<uint32_t>(bytes_res->size() / sizeof(uint32_t));
        std::memcpy(words.data(), bytes_res->data(), bytes_res->size());
        return words;
    }
}
