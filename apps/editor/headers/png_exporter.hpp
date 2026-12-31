#pragma once

#include <cstdint>

namespace aru::editor_app {
    [[nodiscard]] bool writeRgba8PngFile(const char* path, uint32_t width, uint32_t height, const void* rgbaPixels) noexcept;
}
