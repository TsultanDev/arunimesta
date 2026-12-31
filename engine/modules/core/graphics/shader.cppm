module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

export module aru.core:graphics.Shader;

import :base.Types;
import :base.Pool;
import :graphics.Types;

export namespace aru::graphics {
    struct ShaderTag {};

    using ShaderHandle = aru::base::GenerationalHandle<ShaderTag>;

    struct ShaderDesc {
        std::span<const uint32_t> spirvWords{};
    };

    struct ShaderStageDesc {
        ShaderHandle     shader{};
        ShaderStageFlag  stage{ShaderStageFlag::Vertex};
        std::string_view entryPoint{"main"};
    };
}

namespace aru::graphics {
    struct ShaderRecord {
        uint64_t nativeModule{0u};
        size_t   codeSizeBytes{0u};
    };
}
