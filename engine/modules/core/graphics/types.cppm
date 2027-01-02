module;
#include <compare>
#include <cstdint>
#include <format>
#include <limits>
#include <string>
#include <string_view>

export module aru.core:graphics.Types;

import :base.Types;
import :base.Flags;

export namespace aru::graphics {
    struct ApiVersion {
        uint32_t major{0u};
        uint32_t minor{0u};
        uint32_t patch{0u};

        [[nodiscard]] constexpr bool operator==(const ApiVersion&) const noexcept  = default;
        [[nodiscard]] constexpr auto operator<=>(const ApiVersion&) const noexcept = default;

        [[nodiscard]] constexpr bool isAtLeast(uint32_t required_major, uint32_t required_minor) const noexcept {
            return (major > required_major) || (major == required_major && minor >= required_minor);
        }

        [[nodiscard]] std::string format() const {
            return std::format("{}.{}.{}", major, minor, patch);
        }
    };

    enum class AdapterType : uint32_t {
        Unknown    = 0,
        Discrete   = 1,
        Integrated = 2,
        Virtual    = 3,
        Cpu        = 4
    };

    [[nodiscard]] constexpr std::string_view adapterTypeName(AdapterType type) noexcept {
        switch (type) {
            case AdapterType::Discrete:
                return "Discrete";
            case AdapterType::Integrated:
                return "Integrated";
            case AdapterType::Virtual:
                return "Virtual";
            case AdapterType::Cpu:
                return "Cpu";
            case AdapterType::Unknown:
            default:
                return "Unknown";
        }
    }

    enum class AdapterPreference : uint32_t {
        HighPerformance = 0,
        LowPower        = 1,
        Any             = 2
    };

    enum class QueueFlag : uint32_t {
        None     = 0x00000000,
        Graphics = 0x00000001,
        Compute  = 0x00000002,
        Transfer = 0x00000004,
        Present  = 0x00000008,
        FlagMax  = 0xFFFFFFFF
    };

    using QueueFlagBits = uint32_t;

    enum class FeatureFlag : uint32_t {
        None                = 0x00000000,
        DynamicRendering    = 0x00000001,
        Synchronization2    = 0x00000002,
        TimelineSemaphore   = 0x00000004,
        BufferDeviceAddress = 0x00000008,
        DescriptorIndexing  = 0x00000010,
        Swapchain           = 0x00000020,
        Api14               = 0x00000040,
        FlagMax             = 0xFFFFFFFF
    };

    using FeatureFlagBits = uint32_t;

    enum class Format : uint32_t {
        Unknown        = 0,
        R8G8B8A8Unorm  = 1,
        R8G8B8A8Srgb   = 2,
        B8G8R8A8Unorm  = 3,
        B8G8R8A8Srgb   = 4,
        D32Sfloat          = 5,
        D24UnormS8Uint     = 6,
        R16G16B16A16Sfloat = 7
    };

    enum class PresentMode : uint32_t {
        Immediate   = 0,
        Mailbox     = 1,
        Fifo        = 2,
        FifoRelaxed = 3
    };

    enum class ImageUsageFlag : uint32_t {
        None                   = 0x00000000,
        TransferSrc            = 0x00000001,
        TransferDst            = 0x00000002,
        Sampled                = 0x00000004,
        Storage                = 0x00000008,
        ColorAttachment        = 0x00000010,
        DepthStencilAttachment = 0x00000020,
        FlagMax                = 0xFFFFFFFF
    };

    using ImageUsageFlagBits = uint32_t;

    inline constexpr auto infinite_timeout = std::numeric_limits<uint64_t>::max();

    enum class ImageLayout : uint32_t {
        Undefined              = 0,
        General                = 1,
        ColorAttachment        = 2,
        DepthStencilAttachment = 3,
        ShaderReadOnly         = 4,
        TransferSrc            = 5,
        TransferDst            = 6,
        PresentSrc             = 7
    };

    enum class LoadOp : uint32_t {
        Load     = 0,
        Clear    = 1,
        DontCare = 2
    };

    enum class StoreOp : uint32_t {
        Store    = 0,
        DontCare = 1
    };

    enum class PipelineStageFlag : uint32_t {
        None                  = 0x00000000,
        TopOfPipe             = 0x00000001,
        ColorAttachmentOutput = 0x00000002,
        Transfer              = 0x00000004,
        BottomOfPipe          = 0x00000008,
        AllCommands           = 0x00000010,
        Host                  = 0x00000020,
        VertexShader          = 0x00000040,
        FragmentShader        = 0x00000080,
        EarlyFragmentTests    = 0x00000100,
        LateFragmentTests     = 0x00000200,
        FlagMax               = 0xFFFFFFFF
    };

    using PipelineStageFlagBits = uint32_t;

    enum class CompareOp : uint32_t {
        Never          = 0,
        Less           = 1,
        Equal          = 2,
        LessOrEqual    = 3,
        Greater        = 4,
        NotEqual       = 5,
        GreaterOrEqual = 6,
        Always         = 7
    };

    struct ClearDepthStencil {
        float    depth{1.0f};
        uint32_t stencil{0u};
    };

    [[nodiscard]] constexpr bool isDepthFormat(Format format) noexcept {
        return (format == Format::D32Sfloat) || (format == Format::D24UnormS8Uint);
    }

    [[nodiscard]] constexpr bool isStencilFormat(Format format) noexcept {
        return format == Format::D24UnormS8Uint;
    }

    enum class ShaderStageFlag : uint32_t {
        None        = 0x00000000,
        Vertex      = 0x00000001,
        Fragment    = 0x00000002,
        Compute     = 0x00000004,
        AllGraphics = 0x00000003,
        FlagMax     = 0xFFFFFFFF
    };

    using ShaderStageFlagBits = uint32_t;

    enum class IndexType : uint32_t {
        Uint16 = 0,
        Uint32 = 1
    };

    struct Viewport {
        float x{0.0f};
        float y{0.0f};
        float width{0.0f};
        float height{0.0f};
        float min_depth{0.0f};
        float max_depth{1.0f};

        [[nodiscard]] constexpr bool operator==(const Viewport&) const noexcept = default;
    };

    struct Rect2D {
        int32_t  x{0};
        int32_t  y{0};
        uint32_t width{0u};
        uint32_t height{0u};

        [[nodiscard]] constexpr bool operator==(const Rect2D&) const noexcept = default;
    };

    enum class MemoryUsage : uint32_t {
        GpuOnly  = 0,
        CpuToGpu = 1,
        GpuToCpu = 2
    };

    enum class BufferUsageFlag : uint32_t {
        None          = 0x00000000,
        TransferSrc   = 0x00000001,
        TransferDst   = 0x00000002,
        Uniform       = 0x00000004,
        Storage       = 0x00000008,
        Index         = 0x00000010,
        Vertex        = 0x00000020,
        Indirect      = 0x00000040,
        DeviceAddress = 0x00000080,
        FlagMax       = 0xFFFFFFFF
    };

    using BufferUsageFlagBits = uint32_t;

    struct MemoryStats {
        uint64_t allocation_count{0u};
        uint64_t allocated_bytes{0u};
        uint64_t block_count{0u};
        uint64_t block_bytes{0u};
    };

    enum class SwapchainStatus : uint32_t {
        Ok         = 0,
        Suboptimal = 1,
        OutOfDate  = 2
    };

    struct ClearColor {
        float r{0.0f};
        float g{0.0f};
        float b{0.0f};
        float a{1.0f};
    };

    struct Extent2D {
        uint32_t width{0u};
        uint32_t height{0u};

        [[nodiscard]] constexpr bool operator==(const Extent2D&) const noexcept = default;
    };

    struct QueueFamilyInfo {
        uint32_t                    family_index{aru::base::invalid_index};
        uint32_t                    queue_count{0u};
        aru::base::Flags<QueueFlag> flags{};
    };
}
