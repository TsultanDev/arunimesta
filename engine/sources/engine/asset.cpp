module;
#include <algorithm>
#include <cstddef>
#include <cstdint>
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
import :Asset;

namespace {
    void resolveAssetRecord(aru::engine::AssetRecord& record) {
        if (record.uri.empty()) {
            record.status = aru::engine::AssetStatus::Failed;
            record.bytes.clear();
            record.error = aru::base::Error::make(aru::base::ErrorCode::InvalidArgument, "Asset URI must not be empty.");
            return;
        }

        std::ifstream file{record.uri, std::ios::binary | std::ios::ate};
        if (!file.is_open()) {
            record.status = aru::engine::AssetStatus::Failed;
            record.bytes.clear();
            record.error = aru::base::Error::make(aru::base::ErrorCode::IoFailure, "Failed to open asset file.");
            return;
        }

        const std::streampos endPos = file.tellg();
        if (endPos < 0) {
            record.status = aru::engine::AssetStatus::Failed;
            record.bytes.clear();
            record.error = aru::base::Error::make(aru::base::ErrorCode::IoFailure, "Failed to determine asset file size.");
            return;
        }

        const auto fileSize = static_cast<size_t>(endPos);
        file.seekg(0, std::ios::beg);
        if (!file.good()) {
            record.status = aru::engine::AssetStatus::Failed;
            record.bytes.clear();
            record.error = aru::base::Error::make(aru::base::ErrorCode::IoFailure, "Failed to rewind asset file stream.");
            return;
        }

        std::vector<std::byte> loaded(fileSize);
        if (fileSize > 0u) {
            file.read(reinterpret_cast<char*>(loaded.data()), static_cast<std::streamsize>(fileSize));
            if (file.bad() || static_cast<size_t>(file.gcount()) != fileSize) {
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
    AssetId AssetRegistry::requestLoad(AssetKind kind, std::string_view uri, bool forceReload) {
        AssetId existing{};
        pool.forEachAlive([&](AssetId id, AssetRecord& record) {
            if (!existing.isValid() && record.kind == kind && record.uri == uri) {
                existing = id;
            }
        });

        if (existing.isValid()) {
            if (!forceReload) {
                return existing;
            }

            if (AssetRecord* record = pool.get(existing)) {
                record->status = AssetStatus::Pending;
                record->bytes.clear();
                record->error = aru::base::Error{};
            }
            if (std::find(pendingQueue.begin(), pendingQueue.end(), existing) == pendingQueue.end()) {
                pendingQueue.push_back(existing);
            }
            return existing;
        }

        const AssetId id = pool.emplace(AssetRecord{
            .kind   = kind,
            .status = AssetStatus::Pending,
            .uri    = std::string{uri},
            .bytes  = {},
            .error  = {}
        });
        pendingQueue.push_back(id);
        return id;
    }

    uint32_t AssetRegistry::pollPending(uint32_t maxRequests) {
        uint32_t processed = 0u;
        size_t   consumed  = 0u;
        while (consumed < pendingQueue.size() && processed < maxRequests) {
            const AssetId id     = pendingQueue[consumed++];
            AssetRecord*  record = pool.get(id);
            if (record == nullptr || record->status != AssetStatus::Pending) {
                continue;
            }
            resolveAssetRecord(*record);
            ++processed;
        }

        if (consumed > 0u) {
            pendingQueue.erase(pendingQueue.begin(), pendingQueue.begin() + static_cast<std::ptrdiff_t>(consumed));
        }
        return processed;
    }

    AssetId AssetRegistry::loadSync(AssetKind kind, std::string_view uri, bool forceReload) {
        const AssetId id     = requestLoad(kind, uri, forceReload);
        AssetRecord*  record = pool.get(id);
        if (record != nullptr && record->status == AssetStatus::Pending) {
            resolveAssetRecord(*record);
            removeFromQueue(pendingQueue, id);
        }
        return id;
    }

    bool AssetRegistry::isAlive(AssetId id) const noexcept {
        return pool.isAlive(id);
    }

    AssetStatus AssetRegistry::status(AssetId id) const noexcept {
        const AssetRecord* record = pool.get(id);
        if (record == nullptr) {
            return AssetStatus::Failed;
        }
        return record->status;
    }

    std::span<const std::byte> AssetRegistry::bytes(AssetId id) const noexcept {
        const AssetRecord* record = pool.get(id);
        if (record == nullptr || record->status != AssetStatus::Ready) {
            return {};
        }
        return record->bytes;
    }

    std::string_view AssetRegistry::text(AssetId id) const noexcept {
        const std::span<const std::byte> data = bytes(id);
        if (data.empty()) {
            return {};
        }
        return std::string_view{reinterpret_cast<const char*>(data.data()), data.size()};
    }

    const aru::base::Error* AssetRegistry::error(AssetId id) const noexcept {
        const AssetRecord* record = pool.get(id);
        if (record == nullptr || record->status != AssetStatus::Failed) {
            return nullptr;
        }
        return &record->error;
    }

    bool AssetRegistry::unload(AssetId id) noexcept {
        if (!pool.destroy(id)) {
            return false;
        }
        removeFromQueue(pendingQueue, id);
        return true;
    }

    void AssetRegistry::clear() noexcept {
        pool.clear();
        pendingQueue.clear();
    }

    size_t AssetRegistry::assetCount() const noexcept {
        return pool.size();
    }

    size_t AssetRegistry::pendingCount() const noexcept {
        return pendingQueue.size();
    }
}