#include "stb_image_bridge.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

namespace {
    [[nodiscard]] bool copyDecodedRgba(unsigned char* pixels, int width, int height, uint32_t& outW, uint32_t& outH, std::vector<std::byte>& outPixels) {
        if (pixels == nullptr || width <= 0 || height <= 0) {
            if (pixels != nullptr) {
                stbi_image_free(pixels);
            }
            return false;
        }

        const auto   w     = static_cast<size_t>(width);
        const auto   h     = static_cast<size_t>(height);
        const size_t maxSz = std::numeric_limits<size_t>::max();
        if (w > maxSz / h || (w * h) > maxSz / 4u) {
            stbi_image_free(pixels);
            return false;
        }

        const size_t byteCount = w * h * 4u;
        outPixels.resize(byteCount);
        std::memcpy(outPixels.data(), pixels, byteCount);
        stbi_image_free(pixels);

        outW = static_cast<uint32_t>(width);
        outH = static_cast<uint32_t>(height);
        return true;
    }
}

namespace aru::render2d::detail {
    bool decodeRgba8FromFile(const char* path, uint32_t& outW, uint32_t& outH, std::vector<std::byte>& outPixels) {
        outW = 0u;
        outH = 0u;
        outPixels.clear();

        if (path == nullptr || path[0] == '\0') {
            return false;
        }

        stbi_set_flip_vertically_on_load(0);
        int            width    = 0;
        int            height   = 0;
        int            channels = 0;
        unsigned char* pixels   = stbi_load(path, &width, &height, &channels, 4);
        return copyDecodedRgba(pixels, width, height, outW, outH, outPixels);
    }

    bool decodeRgba8FromMemory(const std::byte* data, size_t size, uint32_t& outW, uint32_t& outH, std::vector<std::byte>& outPixels) {
        outW = 0u;
        outH = 0u;
        outPixels.clear();

        if (data == nullptr || size == 0u || size > static_cast<size_t>(std::numeric_limits<int>::max())) {
            return false;
        }

        stbi_set_flip_vertically_on_load(0);
        int            width    = 0;
        int            height   = 0;
        int            channels = 0;
        unsigned char* pixels   = stbi_load_from_memory(
            reinterpret_cast<const stbi_uc*>(data),
            static_cast<int>(size),
            &width,
            &height,
            &channels,
            4
        );
        return copyDecodedRgba(pixels, width, height, outW, outH, outPixels);
    }
}
