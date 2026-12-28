#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace aru::render2d::detail {
    [[nodiscard]] bool decodeRgba8FromFile(const char* path, uint32_t& outW, uint32_t& outH, std::vector<std::byte>& outPixels);
    [[nodiscard]] bool decodeRgba8FromMemory(const std::byte* data, size_t size, uint32_t& outW, uint32_t& outH, std::vector<std::byte>& outPixels);
}
