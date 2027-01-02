module;
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module aru.engine;

import aru.core;
import :Pak;
import :Asset;

namespace {
    void resolveAssetRecord(aru::engine::AssetRecord& record, std::span<const aru::engine::PakArchive> mounted_paks) {
        if (record.uri.empty()) {
            record.status = aru::engine::AssetStatus::Failed;
            record.bytes.clear();
            record.error = aru::base::Error::make(aru::base::ErrorCode::InvalidArgument, "Asset URI must not be empty.");
            return;
        }

        // LIFO overlay lookup: last mounted .arupak wins (patch/mod priority).
        for (auto i = mounted_paks.size(); i > 0u; --i) {
            const auto& pak = mounted_paks[i - 1u];
            if (pak.contains(record.uri)) {
                auto data_res = pak.readEntry(record.uri, true);
                if (!data_res) {
                    record.status = aru::engine::AssetStatus::Failed;
                    record.bytes.clear();
                    record.error = data_res.error();
                    return;
                }
                record.bytes  = std::move(*data_res);
                record.status = aru::engine::AssetStatus::Ready;
                record.error  = aru::base::Error{
                    .code        = aru::base::ErrorCode::None,
                    .message     = {},
                    .native_code = std::nullopt
                };
                return;
            }
        }

        auto file = std::ifstream{record.uri, std::ios::binary | std::ios::ate};
        if (!file.is_open()) {
            record.status = aru::engine::AssetStatus::Failed;
            record.bytes.clear();
            record.error = aru::base::Error::make(aru::base::ErrorCode::IoFailure, "Failed to open asset file.");
            return;
        }

        const auto end_pos = file.tellg();
        if (end_pos < 0) {
            record.status = aru::engine::AssetStatus::Failed;
            record.bytes.clear();
            record.error = aru::base::Error::make(aru::base::ErrorCode::IoFailure, "Failed to determine asset file size.");
            return;
        }

        const auto file_size = static_cast<size_t>(end_pos);
        file.seekg(0, std::ios::beg);
        if (!file.good()) {
            record.status = aru::engine::AssetStatus::Failed;
            record.bytes.clear();
            record.error = aru::base::Error::make(aru::base::ErrorCode::IoFailure, "Failed to rewind asset file stream.");
            return;
        }

        auto loaded = std::vector<std::byte>(file_size);
        if (file_size > 0u) {
            file.read(reinterpret_cast<char*>(loaded.data()), static_cast<std::streamsize>(file_size));
            if (file.bad() || static_cast<size_t>(file.gcount()) != file_size) {
                record.status = aru::engine::AssetStatus::Failed;
                record.bytes.clear();
                record.error = aru::base::Error::make(aru::base::ErrorCode::IoFailure, "Failed to read complete asset file.");
                return;
            }
        }

        record.bytes  = std::move(loaded);
        record.status = aru::engine::AssetStatus::Ready;
        record.error  = aru::base::Error{
            .code        = aru::base::ErrorCode::None,
            .message     = {},
            .native_code = std::nullopt
        };
    }

    void removeFromQueue(std::vector<aru::engine::AssetId>& queue, aru::engine::AssetId target) noexcept {
        const auto it = std::find(queue.begin(), queue.end(), target);
        if (it != queue.end()) {
            queue.erase(it);
        }
    }
}

namespace aru::engine {
    aru::base::Result<void> AssetRegistry::mountPakFile(std::string_view pak_file_path) {
        auto pak = PakArchive{};
        if (const auto res = pak.openFile(pak_file_path); !res) {
            return res;
        }
        mounted_paks.push_back(std::move(pak));
        return {};
    }

    aru::base::Result<void> AssetRegistry::mountPakMemory(std::vector<std::byte> pak_bytes) {
        auto pak = PakArchive{};
        if (const auto res = pak.openMemory(std::move(pak_bytes)); !res) {
            return res;
        }
        mounted_paks.push_back(std::move(pak));
        return {};
    }

    void AssetRegistry::unmountAllPaks() noexcept {
        mounted_paks.clear();
    }

    size_t AssetRegistry::mountedPakCount() const noexcept {
        return mounted_paks.size();
    }

    AssetId AssetRegistry::requestLoad(AssetKind kind, std::string_view uri, bool force_reload) {
        auto existing = AssetId{};
        pool.forEachAlive([&](AssetId id, AssetRecord& record) {
            if (!existing.isValid() && record.kind == kind && record.uri == uri) {
                existing = id;
            }
        });

        if (existing.isValid()) {
            if (!force_reload) {
                return existing;
            }

            if (auto* record = pool.get(existing)) {
                record->status = AssetStatus::Pending;
                record->bytes.clear();
                record->error = aru::base::Error{};
            }
            if (std::find(pending_queue.begin(), pending_queue.end(), existing) == pending_queue.end()) {
                pending_queue.push_back(existing);
            }
            return existing;
        }

        const auto id = pool.emplace(AssetRecord{
            .kind   = kind,
            .status = AssetStatus::Pending,
            .uri    = std::string{uri},
            .bytes  = {},
            .error  = {}
        });
        pending_queue.push_back(id);
        return id;
    }

    uint32_t AssetRegistry::pollPending(uint32_t max_requests) {
        auto processed = uint32_t{0u};
        auto consumed  = size_t{0u};
        while (consumed < pending_queue.size() && processed < max_requests) {
            const auto id     = pending_queue[consumed++];
            auto*      record = pool.get(id);
            if (record == nullptr || record->status != AssetStatus::Pending) {
                continue;
            }
            resolveAssetRecord(*record, mounted_paks);
            ++processed;
        }

        if (consumed > 0u) {
            pending_queue.erase(pending_queue.begin(), pending_queue.begin() + static_cast<std::ptrdiff_t>(consumed));
        }
        return processed;
    }

    AssetId AssetRegistry::loadSync(AssetKind kind, std::string_view uri, bool force_reload) {
        const auto id     = requestLoad(kind, uri, force_reload);
        auto*      record = pool.get(id);
        if (record != nullptr && record->status == AssetStatus::Pending) {
            resolveAssetRecord(*record, mounted_paks);
            removeFromQueue(pending_queue, id);
        }
        return id;
    }

    bool AssetRegistry::isAlive(AssetId id) const noexcept {
        return pool.isAlive(id);
    }

    AssetStatus AssetRegistry::status(AssetId id) const noexcept {
        const auto* record = pool.get(id);
        if (record == nullptr) {
            return AssetStatus::Failed;
        }
        return record->status;
    }

    std::span<const std::byte> AssetRegistry::bytes(AssetId id) const noexcept {
        const auto* record = pool.get(id);
        if (record == nullptr || record->status != AssetStatus::Ready) {
            return {};
        }
        return record->bytes;
    }

    std::string_view AssetRegistry::text(AssetId id) const noexcept {
        const auto data = bytes(id);
        if (data.empty()) {
            return {};
        }
        return std::string_view{reinterpret_cast<const char*>(data.data()), data.size()};
    }

    const aru::base::Error* AssetRegistry::error(AssetId id) const noexcept {
        const auto* record = pool.get(id);
        if (record == nullptr || record->status != AssetStatus::Failed) {
            return nullptr;
        }
        return &record->error;
    }

    bool AssetRegistry::unload(AssetId id) noexcept {
        if (!pool.destroy(id)) {
            return false;
        }
        removeFromQueue(pending_queue, id);
        return true;
    }

    void AssetRegistry::clear() noexcept {
        pool.clear();
        pending_queue.clear();
    }

    size_t AssetRegistry::assetCount() const noexcept {
        return pool.size();
    }

    size_t AssetRegistry::pendingCount() const noexcept {
        return pending_queue.size();
    }
}
