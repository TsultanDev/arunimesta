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

    inline constexpr uint32_t invalidBindlessIndex = 0u;
    inline constexpr uint32_t maxBindlessTextures  = 1024u;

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
        uint32_t                         bytesPerPixel{4u};
    };

    struct SamplerDesc {
        FilterMode  minFilter{FilterMode::Linear};
        FilterMode  magFilter{FilterMode::Linear};
        AddressMode addressU{AddressMode::ClampToEdge};
        AddressMode addressV{AddressMode::ClampToEdge};
    };
}

namespace aru::graphics {
    struct ImageRecord {
        uint64_t  nativeImage{0u};
        uint64_t  nativeView{0u};
        void*     nativeAllocation{};
        ImageInfo info{};
    };

    struct PendingImageDestroy {
        uint64_t nativeImage{0u};
        uint64_t nativeView{0u};
        void*    nativeAllocation{};
        uint32_t timelineId{0u};
        uint64_t retireValue{0u};
    };

    struct SamplerRecord {
        uint64_t nativeSampler{0u};
    };
}