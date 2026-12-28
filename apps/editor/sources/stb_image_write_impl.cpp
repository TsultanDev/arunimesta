#include "png_exporter.hpp"

#include <climits>
#include <cstdint>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

namespace aru::editor_app {
    bool writeRgba8PngFile(const char* path, uint32_t width, uint32_t height, const void* rgbaPixels) noexcept {
        if (path == nullptr || path[0] == '\0' || rgbaPixels == nullptr || width == 0u || height == 0u) {
            return false;
        }
        if (width > static_cast<uint32_t>(INT_MAX / 4) || height > static_cast<uint32_t>(INT_MAX)) {
            return false;
        }

        const int w      = static_cast<int>(width);
        const int h      = static_cast<int>(height);
        const int stride = static_cast<int>(width * 4u);
        return stbi_write_png(path, w, h, 4, rgbaPixels, stride) != 0;
    }
}
