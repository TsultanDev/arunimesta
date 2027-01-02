module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

export module aru.engine:Asset;

import aru.core;
import :Pak;

export namespace aru::engine {
    struct AssetTag {};
    using AssetId = aru::base::GenerationalHandle<AssetTag>;

    enum class AssetKind : uint32_t {
        Binary      = 0,
        Text        = 1,
        Scene       = 2,
        ShaderSpirv = 3,
        Image       = 4,
        Audio       = 5,
        Model       = 6
    };

    enum class AssetStatus : uint32_t {
        Pending = 0,
        Ready   = 1,
        Failed  = 2
    };

    struct AssetRecord {
        AssetKind              kind{AssetKind::Binary};
        AssetStatus            status{AssetStatus::Pending};
        std::string            uri{};
        std::vector<std::byte> bytes{};
        aru::base::Error       error{};
    };

    class AssetRegistry {
        aru::base::ResourcePool<AssetRecord, AssetTag> pool{};
        std::vector<AssetId>                           pending_queue{};
        std::vector<PakArchive>                        mounted_paks{};

        public:
        AssetRegistry() = default;

        [[nodiscard]] aru::base::Result<void> mountPakFile(std::string_view pak_file_path);
        [[nodiscard]] aru::base::Result<void> mountPakMemory(std::vector<std::byte> pak_bytes);
        void                                  unmountAllPaks() noexcept;
        [[nodiscard]] size_t                  mountedPakCount() const noexcept;

        [[nodiscard]] AssetId requestLoad(AssetKind kind, std::string_view uri, bool force_reload = false);
        uint32_t              pollPending(uint32_t max_requests = 8u);
        [[nodiscard]] AssetId loadSync(AssetKind kind, std::string_view uri, bool force_reload = false);

        [[nodiscard]] bool                       isAlive(AssetId id) const noexcept;
        [[nodiscard]] AssetStatus                status(AssetId id) const noexcept;
        [[nodiscard]] std::span<const std::byte> bytes(AssetId id) const noexcept;
        [[nodiscard]] std::string_view           text(AssetId id) const noexcept;
        [[nodiscard]] const aru::base::Error*    error(AssetId id) const noexcept;

        bool                 unload(AssetId id) noexcept;
        void                 clear() noexcept;
        [[nodiscard]] size_t assetCount() const noexcept;
        [[nodiscard]] size_t pendingCount() const noexcept;
    };
}
