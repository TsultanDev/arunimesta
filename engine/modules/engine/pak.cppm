module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

export module aru.engine:Pak;

import aru.core;

export namespace aru::engine {
    inline constexpr auto arupak_version = uint32_t{1u};

    [[nodiscard]] uint32_t    computeCrc32(std::span<const std::byte> data) noexcept;
    [[nodiscard]] std::string normalizeVirtualPath(std::string_view path);
    [[nodiscard]] uint64_t    hashVirtualPath(std::string_view virtual_path) noexcept;

    struct PakEntryInfo {
        std::string virtual_path{};
        uint64_t    path_hash{0u};
        uint32_t    asset_kind{0u};
        uint64_t    data_offset{0u};
        uint64_t    data_size{0u};
        uint32_t    crc32{0u};
    };

    class PakBuilder {
        struct PendingEntry {
            std::string            virtual_path{};
            uint64_t               path_hash{0u};
            uint32_t               asset_kind{0u};
            std::vector<std::byte> payload{};
        };

        std::vector<PendingEntry> pending_entries{};

        public:
        PakBuilder() = default;

        [[nodiscard]] aru::base::Result<void>                   addBytes(std::string_view virtual_path, uint32_t asset_kind, std::span<const std::byte> data);
        [[nodiscard]] aru::base::Result<void>                   addText(std::string_view virtual_path, uint32_t asset_kind, std::string_view text);
        [[nodiscard]] aru::base::Result<void>                   addFile(std::string_view virtual_path, uint32_t asset_kind, std::string_view source_file_path);
        [[nodiscard]] aru::base::Result<std::vector<std::byte>> buildToMemory() const;
        [[nodiscard]] aru::base::Result<void>                   writeToFile(std::string_view output_pak_path) const;

        [[nodiscard]] size_t entryCount() const noexcept;
        void                 clear() noexcept;
    };

    class PakArchive {
        std::vector<PakEntryInfo> entry_list{};
        std::vector<std::byte>    memory_blob{};
        std::string               backing_file_path{};
        bool                      open_from_memory{false};
        bool                      is_open{false};

        public:
        PakArchive() = default;

        [[nodiscard]] aru::base::Result<void> openFile(std::string_view pak_file_path);
        [[nodiscard]] aru::base::Result<void> openMemory(std::vector<std::byte> pak_bytes);
        void                                  close() noexcept;

        [[nodiscard]] bool                                      isOpen() const noexcept;
        [[nodiscard]] size_t                                    entryCount() const noexcept;
        [[nodiscard]] std::span<const PakEntryInfo>             entries() const noexcept;
        [[nodiscard]] const PakEntryInfo*                       findEntry(std::string_view virtual_path) const noexcept;
        [[nodiscard]] bool                                      contains(std::string_view virtual_path) const noexcept;
        [[nodiscard]] aru::base::Result<std::vector<std::byte>> readEntry(std::string_view virtual_path, bool verify_crc = true) const;
        [[nodiscard]] aru::base::Result<std::vector<uint32_t>>  readSpirvWords(std::string_view virtual_path, bool verify_crc = true) const;
    };
}
