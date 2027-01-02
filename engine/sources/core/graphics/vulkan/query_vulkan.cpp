module;
#include "vulkan_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

module aru.core;

import :base.Types;
import :base.Error;
import :base.Pool;
import :graphics.Types;
import :graphics.Query;
import :graphics.Device;

namespace aru::graphics {
    bool Device::hasPipelineCache() const noexcept {
        if (native_state == nullptr) {
            return false;
        }
        const auto* state = static_cast<const detail::DeviceNativeState*>(native_state);
        return (state->device != VK_NULL_HANDLE) && (state->pipelineCache != VK_NULL_HANDLE);
    }

    aru::base::Result<void> Device::loadPipelineCacheData(std::span<const std::byte> initial_data) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }
        auto* state = static_cast<detail::DeviceNativeState*>(native_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createPipelineCache == nullptr || state->dispatch.destroyPipelineCache == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Pipeline cache dispatch functions are not resolved");
        }

        auto create_info            = VkPipelineCacheCreateInfo{};
        create_info.sType           = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
        create_info.initialDataSize = initial_data.size();
        create_info.pInitialData    = initial_data.empty() ? nullptr : initial_data.data();

        auto       next_cache = VkPipelineCache{VK_NULL_HANDLE};
        const auto res        = state->dispatch.createPipelineCache(state->device, &create_info, nullptr, &next_cache);
        if (res != VK_SUCCESS || next_cache == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreatePipelineCache failed: "} + std::string{detail::vkResultName(res)},
                static_cast<int64_t>(res)
            );
        }

        if (state->pipelineCache != VK_NULL_HANDLE) {
            state->dispatch.destroyPipelineCache(state->device, state->pipelineCache, nullptr);
        }
        state->pipelineCache = next_cache;
        return {};
    }

    aru::base::Result<std::vector<std::byte>> Device::savePipelineCacheData() const {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }
        const auto* state = static_cast<const detail::DeviceNativeState*>(native_state);
        if (state->device == VK_NULL_HANDLE || state->pipelineCache == VK_NULL_HANDLE || state->dispatch.getPipelineCacheData == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Pipeline cache is not initialized");
        }

        auto       data_size = size_t{0u};
        const auto size_res  = state->dispatch.getPipelineCacheData(state->device, state->pipelineCache, &data_size, nullptr);
        if (size_res != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkGetPipelineCacheData (size) failed: "} + std::string{detail::vkResultName(size_res)},
                static_cast<int64_t>(size_res)
            );
        }

        auto out = std::vector<std::byte>(data_size);
        if (data_size == 0u) {
            return out;
        }

        const auto read_res = state->dispatch.getPipelineCacheData(state->device, state->pipelineCache, &data_size, out.data());
        if (read_res != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkGetPipelineCacheData failed: "} + std::string{detail::vkResultName(read_res)},
                static_cast<int64_t>(read_res)
            );
        }
        out.resize(data_size);
        return out;
    }

    aru::base::Result<void> Device::loadPipelineCacheFile(std::string_view file_path) {
        if (file_path.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Pipeline cache file path must not be empty");
        }
        const auto path = std::filesystem::path{file_path};
        if (!std::filesystem::exists(path)) {
            return {};
        }

        auto file = std::ifstream{path, std::ios::binary | std::ios::ate};
        if (!file.is_open()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to open pipeline cache file for reading");
        }
        const auto end_pos = file.tellg();
        if (end_pos <= 0) {
            return {};
        }

        auto bytes = std::vector<std::byte>(static_cast<size_t>(end_pos));
        file.seekg(0, std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to read pipeline cache file");
        }
        return loadPipelineCacheData(bytes);
    }

    aru::base::Result<void> Device::savePipelineCacheFile(std::string_view file_path) const {
        if (file_path.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Pipeline cache file path must not be empty");
        }
        auto data_res = savePipelineCacheData();
        if (!data_res) {
            return std::unexpected(data_res.error());
        }

        const auto path = std::filesystem::path{file_path};
        if (path.has_parent_path()) {
            auto ec = std::error_code{};
            std::filesystem::create_directories(path.parent_path(), ec);
        }

        auto file = std::ofstream{path, std::ios::binary | std::ios::trunc};
        if (!file.is_open()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to open pipeline cache file for writing");
        }
        if (!data_res->empty() &&
            !file.write(reinterpret_cast<const char*>(data_res->data()), static_cast<std::streamsize>(data_res->size()))) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to write pipeline cache file");
        }
        return {};
    }

    bool Device::isTimestampQuerySupported() const noexcept {
        if (native_state == nullptr) {
            return false;
        }
        const auto* state = static_cast<const detail::DeviceNativeState*>(native_state);
        return state->timestampSupported;
    }

    float Device::timestampPeriodNs() const noexcept {
        if (native_state == nullptr) {
            return 0.0f;
        }
        const auto* state = static_cast<const detail::DeviceNativeState*>(native_state);
        return state->timestampPeriodNs;
    }

    aru::base::Result<QueryPoolHandle> Device::createTimestampQueryPool(const TimestampQueryPoolDesc& desc) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }
        auto* state = static_cast<detail::DeviceNativeState*>(native_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createQueryPool == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkCreateQueryPool is not resolved");
        }
        if (desc.query_count == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Timestamp query pool count must be greater than zero");
        }

        auto create_info       = VkQueryPoolCreateInfo{};
        create_info.sType      = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        create_info.queryType  = VK_QUERY_TYPE_TIMESTAMP;
        create_info.queryCount = desc.query_count;

        auto       vk_pool = VkQueryPool{VK_NULL_HANDLE};
        const auto res     = state->dispatch.createQueryPool(state->device, &create_info, nullptr, &vk_pool);
        if (res != VK_SUCCESS || vk_pool == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateQueryPool failed: "} + std::string{detail::vkResultName(res)},
                static_cast<int64_t>(res)
            );
        }

        const auto record = QueryPoolRecord{
            .native_pool = detail::handleToUint64(vk_pool),
            .info        = TimestampQueryPoolInfo{
                .query_count         = desc.query_count,
                .timestamp_period_ns = state->timestampPeriodNs,
                .supported           = state->timestampSupported
            }
        };
        return query_pool_storage.emplace(record);
    }

    bool Device::isQueryPoolAlive(QueryPoolHandle pool) const noexcept {
        return query_pool_storage.isAlive(pool);
    }

    aru::base::Result<TimestampQueryPoolInfo> Device::queryPoolInfo(QueryPoolHandle pool) const {
        const auto* record = query_pool_storage.get(pool);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "QueryPool handle is invalid or expired");
        }
        return record->info;
    }

    aru::base::Result<bool> Device::readTimestampQueryResults(
        QueryPoolHandle      pool,
        uint32_t             first_query,
        std::span<uint64_t>  out_timestamps,
        bool                 wait
    ) const {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }
        const auto* state = static_cast<const detail::DeviceNativeState*>(native_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.getQueryPoolResults == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkGetQueryPoolResults is not resolved");
        }
        const auto* record = query_pool_storage.get(pool);
        if (record == nullptr || record->native_pool == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "QueryPool handle is invalid or expired");
        }
        if (out_timestamps.empty()) {
            return true;
        }
        if (first_query >= record->info.query_count || out_timestamps.size() > static_cast<size_t>(record->info.query_count - first_query)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Timestamp query read range exceeds pool size");
        }

        const auto flags = static_cast<VkQueryResultFlags>(VK_QUERY_RESULT_64_BIT) |
                           (wait ? static_cast<VkQueryResultFlags>(VK_QUERY_RESULT_WAIT_BIT) : VkQueryResultFlags{0u});
        const auto res   = state->dispatch.getQueryPoolResults(
            state->device,
            detail::uint64ToHandle<VkQueryPool>(record->native_pool),
            first_query,
            static_cast<uint32_t>(out_timestamps.size()),
            out_timestamps.size() * sizeof(uint64_t),
            out_timestamps.data(),
            sizeof(uint64_t),
            flags
        );
        if (res == VK_SUCCESS) {
            return true;
        }
        if (res == VK_NOT_READY) {
            return false;
        }
        return aru::base::makeUnexpected(
            aru::base::ErrorCode::GraphicsFailure,
            std::string{"vkGetQueryPoolResults failed: "} + std::string{detail::vkResultName(res)},
            static_cast<int64_t>(res)
        );
    }

    bool Device::destroyQueryPool(QueryPoolHandle pool) noexcept {
        auto* record = query_pool_storage.get(pool);
        if (record == nullptr) {
            return false;
        }
        if (native_state != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(native_state);
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroyQueryPool != nullptr && record->native_pool != 0u) {
                state->dispatch.destroyQueryPool(state->device, detail::uint64ToHandle<VkQueryPool>(record->native_pool), nullptr);
            }
            record->native_pool = 0u;
        }
        return query_pool_storage.destroy(pool);
    }

    size_t Device::queryPoolCount() const noexcept {
        return query_pool_storage.size();
    }
}
