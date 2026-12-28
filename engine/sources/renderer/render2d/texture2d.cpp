module;
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "../stb_image_bridge.hpp"

module aru.renderer;

import aru.core;
import :render2d.Texture2D;

namespace {
    [[nodiscard]] bool isSupportedColorFormat(aru::graphics::Format format) noexcept {
        return format == aru::graphics::Format::R8G8B8A8Unorm ||
               format == aru::graphics::Format::R8G8B8A8Srgb ||
               format == aru::graphics::Format::B8G8R8A8Unorm ||
               format == aru::graphics::Format::B8G8R8A8Srgb;
    }
}

namespace aru::render2d {
    aru::base::Result<DecodedImage> decodeImageFile(std::string_view path) {
        if (path.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Image file path must not be empty.");
        }

        const std::string pathStr{path};
        DecodedImage      image{};
        if (!detail::decodeRgba8FromFile(pathStr.c_str(), image.width, image.height, image.rgba8Pixels)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to decode image file: " + pathStr);
        }
        return image;
    }

    aru::base::Result<DecodedImage> decodeImageMemory(std::span<const std::byte> encodedBytes) {
        if (encodedBytes.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Encoded image byte span must not be empty.");
        }

        DecodedImage image{};
        if (!detail::decodeRgba8FromMemory(encodedBytes.data(), encodedBytes.size(), image.width, image.height, image.rgba8Pixels)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to decode image from memory buffer.");
        }
        return image;
    }

    DecodedImage makeCheckerboardImage(uint32_t width, uint32_t height, uint32_t cellSize) {
        if (width == 0u || height == 0u) {
            return {};
        }

        const auto   w     = static_cast<size_t>(width);
        const auto   h     = static_cast<size_t>(height);
        const size_t maxSz = std::numeric_limits<size_t>::max();
        if (w > maxSz / h || (w * h) > maxSz / 4u) {
            return {};
        }

        const uint32_t safeCell = std::max(cellSize, 1u);
        DecodedImage   image{};
        image.width  = width;
        image.height = height;
        image.rgba8Pixels.resize(w * h * 4u);

        for (uint32_t y = 0u; y < height; ++y) {
            for (uint32_t x = 0u; x < width; ++x) {
                const bool   isLight = (((x / safeCell) + (y / safeCell)) & 1u) == 0u;
                const size_t offset  = (static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4u;
                if (isLight) {
                    image.rgba8Pixels[offset + 0u] = std::byte{224};
                    image.rgba8Pixels[offset + 1u] = std::byte{228};
                    image.rgba8Pixels[offset + 2u] = std::byte{236};
                    image.rgba8Pixels[offset + 3u] = std::byte{255};
                }
                else {
                    image.rgba8Pixels[offset + 0u] = std::byte{88};
                    image.rgba8Pixels[offset + 1u] = std::byte{100};
                    image.rgba8Pixels[offset + 2u] = std::byte{120};
                    image.rgba8Pixels[offset + 3u] = std::byte{255};
                }
            }
        }
        return image;
    }

    aru::base::Result<Texture2D> createTexture2D(
        aru::graphics::handle::Device& device,
        aru::graphics::SamplerHandle   sampler,
        const DecodedImage&            image,
        aru::graphics::Format          format
    ) {
        if (image.width == 0u || image.height == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Texture2D dimensions must be greater than zero.");
        }

        if (!isSupportedColorFormat(format)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Texture2D format must be a 4-byte RGBA/BGRA color format.");
        }

        const auto   w     = static_cast<size_t>(image.width);
        const auto   h     = static_cast<size_t>(image.height);
        const size_t maxSz = std::numeric_limits<size_t>::max();
        if (w > maxSz / h || (w * h) > maxSz / 4u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Texture2D pixel byte count overflow.");
        }

        const size_t expectedBytes = w * h * 4u;
        if (image.rgba8Pixels.size() != expectedBytes) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Texture2D RGBA8 pixel buffer size does not match width * height * 4.");
        }

        if (!sampler.isValid() || !device.isSamplerAlive(sampler)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Texture2D requires a valid, live sampler handle.");
        }

        const aru::graphics::Extent2D extent{image.width, image.height};
        const aru::graphics::ImageDesc imgDesc{
            .extent = extent,
            .format = format,
            .usage  = aru::base::Flags<aru::graphics::ImageUsageFlag>{aru::graphics::ImageUsageFlag::TransferDst} | aru::graphics::ImageUsageFlag::Sampled
        };

        auto imgResult = device.createImage(imgDesc);
        if (!imgResult) {
            return std::unexpected(std::move(imgResult.error()));
        }
        const aru::graphics::ImageHandle imageHandle = *imgResult;

        auto uploadResult = device.uploadImageData(imageHandle, image.rgba8Pixels, aru::graphics::ImageLayout::ShaderReadOnly);
        if (!uploadResult) {
            static_cast<void>(device.destroyImage(imageHandle));
            return std::unexpected(std::move(uploadResult.error()));
        }

        auto bindlessResult = device.registerBindlessTexture(imageHandle, sampler);
        if (!bindlessResult) {
            static_cast<void>(device.destroyImage(imageHandle));
            return std::unexpected(std::move(bindlessResult.error()));
        }

        return Texture2D{
            .image         = imageHandle,
            .bindlessIndex = *bindlessResult,
            .extent        = extent,
            .format        = format
        };
    }

    aru::base::Result<Texture2D> loadTexture2D(
        aru::graphics::handle::Device& device,
        aru::graphics::SamplerHandle   sampler,
        std::string_view               path,
        aru::graphics::Format          format
    ) {
        auto decoded = decodeImageFile(path);
        if (!decoded) {
            return std::unexpected(std::move(decoded.error()));
        }
        return createTexture2D(device, sampler, *decoded, format);
    }

    void destroyTexture2D(aru::graphics::handle::Device& device, Texture2D& texture) noexcept {
        if (texture.bindlessIndex != aru::graphics::invalidBindlessIndex) {
            static_cast<void>(device.unregisterBindlessTexture(texture.bindlessIndex));
        }
        if (texture.image.isValid()) {
            static_cast<void>(device.destroyImage(texture.image));
        }
        texture = {};
    }
}
