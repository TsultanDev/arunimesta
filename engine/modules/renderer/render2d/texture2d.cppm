module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

export module aru.renderer:render2d.Texture2D;

import aru.core;

export namespace aru::render2d {
    struct DecodedImage {
        uint32_t               width{0u};
        uint32_t               height{0u};
        std::vector<std::byte> rgba8Pixels{};
    };

    struct Texture2D {
        aru::graphics::ImageHandle image{};
        uint32_t                   bindlessIndex{aru::graphics::invalidBindlessIndex};
        aru::graphics::Extent2D    extent{};
        aru::graphics::Format      format{aru::graphics::Format::Unknown};

        [[nodiscard]] constexpr bool isValid() const noexcept {
            return image.isValid() && bindlessIndex != aru::graphics::invalidBindlessIndex;
        }
    };

    [[nodiscard]] aru::base::Result<DecodedImage> decodeImageFile(std::string_view path);
    [[nodiscard]] aru::base::Result<DecodedImage> decodeImageMemory(std::span<const std::byte> encodedBytes);
    [[nodiscard]] DecodedImage                    makeCheckerboardImage(uint32_t width, uint32_t height, uint32_t cellSize = 8u);
    [[nodiscard]] aru::base::Result<Texture2D>    createTexture2D(aru::graphics::handle::Device& device, aru::graphics::SamplerHandle sampler, const DecodedImage& image, aru::graphics::Format format = aru::graphics::Format::R8G8B8A8Unorm);
    [[nodiscard]] aru::base::Result<Texture2D>    loadTexture2D(aru::graphics::handle::Device& device, aru::graphics::SamplerHandle sampler, std::string_view path, aru::graphics::Format format = aru::graphics::Format::R8G8B8A8Unorm);
    void                                          destroyTexture2D(aru::graphics::handle::Device& device, Texture2D& texture) noexcept;
}
