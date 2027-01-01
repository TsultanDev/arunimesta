module;
#include <cstdint>

export module aru.core:graphics.Image;

import :base.Types;
import :base.Flags;
import :base.Pool;
import :graphics.Types;

export namespace aru::graphics {
    struct ImageTag {};

    using ImageHandle = aru::base::GenerationalHandle<ImageTag>;

    struct SamplerTag {};

    using SamplerHandle = aru::base::GenerationalHandle<SamplerTag>;

    inline constexpr auto invalid_bindless_index = uint32_t{0u};
    inline constexpr auto max_bindless_textures  = uint32_t{1024u};

    enum class FilterMode : uint32_t {
        Nearest = 0,
        Linear  = 1
    };

    enum class AddressMode : uint32_t {
        ClampToEdge = 0,
        Repeat      = 1
    };

    struct ImageDesc {
        Extent2D                         extent{};
        Format                           format{Format::R8G8B8A8Unorm};
        aru::base::Flags<ImageUsageFlag> usage{};
    };

    struct ImageInfo {
        Extent2D                         extent{};
        Format                           format{Format::Unknown};
        aru::base::Flags<ImageUsageFlag> usage{};
        uint32_t                         bytes_per_pixel{4u};
    };

    struct SamplerDesc {
        FilterMode  min_filter{FilterMode::Linear};
        FilterMode  mag_filter{FilterMode::Linear};
        AddressMode address_u{AddressMode::ClampToEdge};
        AddressMode address_v{AddressMode::ClampToEdge};
    };
}

namespace aru::graphics {
    struct ImageRecord {
        uint64_t  native_image{0u};
        uint64_t  native_view{0u};
        void*     native_allocation{};
        ImageInfo info{};
    };

    struct PendingImageDestroy {
        uint64_t native_image{0u};
        uint64_t native_view{0u};
        void*    native_allocation{};
        uint32_t timeline_id{0u};
        uint64_t retire_value{0u};
    };

    struct SamplerRecord {
        uint64_t native_sampler{0u};
    };
}
