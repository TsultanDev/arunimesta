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

#include "stb_image_bridge.hpp"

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

        const auto path_str = std::string{path};
        auto       image    = DecodedImage{};
        if (!detail::decodeRgba8FromFile(path_str.c_str(), image.width, image.height, image.rgba8_pixels)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to decode image file: " + path_str);
        }
        return image;
    }

    aru::base::Result<DecodedImage> decodeImageMemory(std::span<const std::byte> encoded_bytes) {
        if (encoded_bytes.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Encoded image byte span must not be empty.");
        }

        auto image = DecodedImage{};
        if (!detail::decodeRgba8FromMemory(encoded_bytes.data(), encoded_bytes.size(), image.width, image.height, image.rgba8_pixels)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::IoFailure, "Failed to decode image from memory buffer.");
        }
        return image;
    }

    DecodedImage makeCheckerboardImage(uint32_t width, uint32_t height, uint32_t cell_size) {
        if (width == 0u || height == 0u) {
            return {};
        }

        const auto w      = static_cast<size_t>(width);
        const auto h      = static_cast<size_t>(height);
        const auto max_sz = std::numeric_limits<size_t>::max();
        if (w > max_sz / h || (w * h) > max_sz / 4u) {
            return {};
        }

        const auto safe_cell = std::max(cell_size, 1u);
        auto       image     = DecodedImage{};
        image.width          = width;
        image.height         = height;
        image.rgba8_pixels.resize(w * h * 4u);

        for (auto y = uint32_t{0u}; y < height; ++y) {
            for (auto x = uint32_t{0u}; x < width; ++x) {
                const auto is_light = (((x / safe_cell) + (y / safe_cell)) & 1u) == 0u;
                const auto offset   = (static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4u;
                if (is_light) {
                    image.rgba8_pixels[offset + 0u] = std::byte{224};
                    image.rgba8_pixels[offset + 1u] = std::byte{228};
                    image.rgba8_pixels[offset + 2u] = std::byte{236};
                    image.rgba8_pixels[offset + 3u] = std::byte{255};
                }
                else {
                    image.rgba8_pixels[offset + 0u] = std::byte{88};
                    image.rgba8_pixels[offset + 1u] = std::byte{100};
                    image.rgba8_pixels[offset + 2u] = std::byte{120};
                    image.rgba8_pixels[offset + 3u] = std::byte{255};
                }
            }
        }
        return image;
    }

    aru::base::Result<Texture2D> createTexture2D(
        aru::graphics::Device&       device,
        aru::graphics::SamplerHandle sampler,
        const DecodedImage&          image,
        aru::graphics::Format        format
    ) {
        if (image.width == 0u || image.height == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Texture2D dimensions must be greater than zero.");
        }

        if (!isSupportedColorFormat(format)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Texture2D format must be a 4-byte RGBA/BGRA color format.");
        }

        const auto w      = static_cast<size_t>(image.width);
        const auto h      = static_cast<size_t>(image.height);
        const auto max_sz = std::numeric_limits<size_t>::max();
        if (w > max_sz / h || (w * h) > max_sz / 4u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Texture2D pixel byte count overflow.");
        }

        const auto expected_bytes = w * h * 4u;
        if (image.rgba8_pixels.size() != expected_bytes) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Texture2D RGBA8 pixel buffer size does not match width * height * 4.");
        }

        if (!sampler.isValid() || !device.isSamplerAlive(sampler)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Texture2D requires a valid, live sampler handle.");
        }

        const auto extent   = aru::graphics::Extent2D{image.width, image.height};
        const auto img_desc = aru::graphics::ImageDesc{
            .extent = extent,
            .format = format,
            .usage  = aru::base::Flags<aru::graphics::ImageUsageFlag>{aru::graphics::ImageUsageFlag::TransferDst} | aru::graphics::ImageUsageFlag::Sampled
        };

        auto img_result = device.createImage(img_desc);
        if (!img_result) {
            return std::unexpected(std::move(img_result.error()));
        }
        const auto image_handle = *img_result;

        auto upload_result = device.uploadImageData(image_handle, image.rgba8_pixels, aru::graphics::ImageLayout::ShaderReadOnly);
        if (!upload_result) {
            static_cast<void>(device.destroyImage(image_handle));
            return std::unexpected(std::move(upload_result.error()));
        }

        auto bindless_result = device.registerBindlessTexture(image_handle, sampler);
        if (!bindless_result) {
            static_cast<void>(device.destroyImage(image_handle));
            return std::unexpected(std::move(bindless_result.error()));
        }

        return Texture2D{
            .image          = image_handle,
            .bindless_index = *bindless_result,
            .extent         = extent,
            .format         = format
        };
    }

    aru::base::Result<Texture2D> loadTexture2D(
        aru::graphics::Device&       device,
        aru::graphics::SamplerHandle sampler,
        std::string_view             path,
        aru::graphics::Format        format
    ) {
        auto decoded = decodeImageFile(path);
        if (!decoded) {
            return std::unexpected(std::move(decoded.error()));
        }
        return createTexture2D(device, sampler, *decoded, format);
    }

    void destroyTexture2D(aru::graphics::Device& device, Texture2D& texture) noexcept {
        if (texture.bindless_index != aru::graphics::invalid_bindless_index) {
            static_cast<void>(device.unregisterBindlessTexture(texture.bindless_index));
        }
        if (texture.image.isValid()) {
            static_cast<void>(device.destroyImage(texture.image));
        }
        texture = {};
    }
}
