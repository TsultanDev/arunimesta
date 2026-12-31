module;
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <new>
#include <span>
#include <type_traits>
#include <utility>

module aru.renderer;

import aru.core;
import :render2d.Camera2D;
import :render2d.SpriteBatch;

namespace {
    struct SpritePushConstants {
        aru::math::Vec4 vpCol0{};
        aru::math::Vec4 vpCol1{};
        aru::math::Vec4 vpCol2{};
        aru::math::Vec4 vpCol3{};
        uint64_t        instancesAddress{0u};
        uint32_t        instanceCount{0u};
        uint32_t        pad0{0u};
    };

    static_assert(sizeof(SpritePushConstants) == 80u);
    static_assert(std::is_trivially_copyable_v<SpritePushConstants>);

    inline constexpr uint32_t maxSpriteCount = std::numeric_limits<uint32_t>::max() / 6u;

    [[nodiscard]] aru::base::Result<aru::render2d::SpriteInstanceBufferSlot> allocateInstanceSlot(
        aru::graphics::handle::Device& device,
        uint32_t                       spriteCapacity
    ) {
        if (spriteCapacity == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch buffer capacity must be greater than zero.");
        }

        const uint64_t stride = sizeof(aru::render2d::GpuSpriteInstance);
        if (static_cast<uint64_t>(spriteCapacity) > std::numeric_limits<uint64_t>::max() / stride) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "SpriteBatch buffer byte size overflow.");
        }

        const aru::graphics::BufferDesc bufDesc{
            .size               = static_cast<uint64_t>(spriteCapacity) * stride,
            .usage              = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Storage} | aru::graphics::BufferUsageFlag::DeviceAddress,
            .memoryUsage        = aru::graphics::MemoryUsage::CpuToGpu,
            .persistentlyMapped = true
        };

        auto bufferResult = device.createBuffer(bufDesc);
        if (!bufferResult) {
            return std::unexpected(std::move(bufferResult.error()));
        }
        const aru::graphics::BufferHandle buffer = *bufferResult;

        auto infoResult = device.bufferInfo(buffer);
        if (!infoResult) {
            static_cast<void>(device.destroyBuffer(buffer));
            return std::unexpected(std::move(infoResult.error()));
        }

        if (infoResult->deviceAddress == 0u) {
            static_cast<void>(device.destroyBuffer(buffer));
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "SpriteBatch instance buffer returned null device address.");
        }

        return aru::render2d::SpriteInstanceBufferSlot{
            .buffer          = buffer,
            .deviceAddress   = infoResult->deviceAddress,
            .capacitySprites = spriteCapacity
        };
    }

    [[nodiscard]] aru::base::Result<aru::graphics::PipelineHandle> createSpriteBatchPipeline(
        aru::graphics::handle::Device& device,
        aru::graphics::Format          colorFormat,
        std::span<const uint32_t>      shaderSpirvWords
    ) {
        auto shaderResult = device.createShader(aru::graphics::ShaderDesc{
            .spirvWords = shaderSpirvWords
        });
        if (!shaderResult) {
            return std::unexpected(std::move(shaderResult.error()));
        }
        const aru::graphics::ShaderHandle shader = *shaderResult;

        const std::array<aru::graphics::Format, 1> colorFormats{colorFormat};
        const std::array<aru::graphics::PushConstantRange, 1> pushRanges{
            aru::graphics::PushConstantRange{
                .stages = aru::graphics::ShaderStageFlag::Vertex,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(SpritePushConstants))
            }
        };

        aru::graphics::GraphicsPipelineDesc pipeDesc{};
        pipeDesc.vertexStage = aru::graphics::ShaderStageDesc{
            .shader     = shader,
            .stage      = aru::graphics::ShaderStageFlag::Vertex,
            .entryPoint = "vsMain"
        };
        pipeDesc.fragmentStage = aru::graphics::ShaderStageDesc{
            .shader     = shader,
            .stage      = aru::graphics::ShaderStageFlag::Fragment,
            .entryPoint = "fsMain"
        };
        pipeDesc.colorAttachmentFormats = colorFormats;
        pipeDesc.depthAttachmentFormat  = aru::graphics::Format::Unknown;
        pipeDesc.pushConstantRanges     = pushRanges;
        pipeDesc.topology               = aru::graphics::PrimitiveTopology::TriangleList;
        pipeDesc.polygonMode            = aru::graphics::PolygonMode::Fill;
        pipeDesc.cullMode               = aru::graphics::CullMode::None;
        pipeDesc.frontFace              = aru::graphics::FrontFace::CounterClockwise;
        pipeDesc.blendMode              = aru::graphics::BlendMode::AlphaBlend;
        pipeDesc.useBindlessTextures    = true;

        auto pipelineResult = device.createGraphicsPipeline(pipeDesc);
        static_cast<void>(device.destroyShader(shader));
        return pipelineResult;
    }
}

namespace aru::render2d {
    SpriteBatch::~SpriteBatch() noexcept = default;

    aru::base::Result<SpriteBatchOwner> createSpriteBatch(
        aru::graphics::handle::Device& device,
        const SpriteBatchDesc&         desc
    ) {
        if (desc.shaderSpirvWords.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch shader SPIR-V must not be empty.");
        }
        if (desc.maxFramesInFlight == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch maxFramesInFlight must be at least 1.");
        }
        if (desc.colorFormat == aru::graphics::Format::Unknown) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch colorFormat must not be Unknown.");
        }

        auto pipelineResult = createSpriteBatchPipeline(device, desc.colorFormat, desc.shaderSpirvWords);
        if (!pipelineResult) {
            return std::unexpected(std::move(pipelineResult.error()));
        }

        auto* rawBatch = new (std::nothrow) SpriteBatch();
        if (rawBatch == nullptr) {
            static_cast<void>(device.destroyPipeline(*pipelineResult));
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfMemory, "Failed to allocate SpriteBatch.");
        }

        SpriteBatchOwner owner = aru::base::adoptOwner(rawBatch);
        owner->pipeline        = *pipelineResult;
        owner->colorFormat     = desc.colorFormat;

        const uint32_t initialCapacity = std::clamp(desc.initialSpriteCapacity, 1u, maxSpriteCount);
        owner->instanceBuffers.reserve(desc.maxFramesInFlight);

        for (uint32_t slotIndex = 0u; slotIndex < desc.maxFramesInFlight; ++slotIndex) {
            auto slotResult = allocateInstanceSlot(device, initialCapacity);
            if (!slotResult) {
                handle::SpriteBatch{*owner}.destroy(device);
                return std::unexpected(std::move(slotResult.error()));
            }
            owner->instanceBuffers.push_back(*slotResult);
        }

        owner->sprites.reserve(initialCapacity);
        owner->gpuInstances.reserve(initialCapacity);
        return owner;
    }

    namespace handle {
        SpriteBatch::SpriteBatch(aru::render2d::SpriteBatch& target) noexcept
            : batch{target} {
        }

        void SpriteBatch::begin(const Camera2D& camera) noexcept {
            batch.activeCamera  = camera;
            batch.sprites.clear();
            batch.lastSortLayer = 0.0f;
            batch.lastDrawCalls = 0u;
            batch.inFrame       = true;
            batch.needsSort     = false;
        }

        void SpriteBatch::drawSprite(const SpriteDesc& sprite) {
            if (!batch.inFrame) {
                return;
            }

            if (!batch.sprites.empty() && sprite.sortLayer < batch.lastSortLayer) {
                batch.needsSort = true;
            }
            else {
                batch.lastSortLayer = sprite.sortLayer;
            }

            batch.sprites.push_back(sprite);
        }

        void SpriteBatch::end() {
            if (batch.needsSort) {
                std::stable_sort(
                    batch.sprites.begin(),
                    batch.sprites.end(),
                    [](const SpriteDesc& a, const SpriteDesc& b) noexcept {
                        return a.sortLayer < b.sortLayer;
                    }
                );
                batch.needsSort = false;
            }
            batch.inFrame = false;
        }

        aru::base::Result<uint32_t> SpriteBatch::flush(
            aru::graphics::handle::Device&              device,
            const aru::graphics::handle::CommandBuffer& cmd,
            uint32_t                                    frameSlot,
            aru::graphics::Extent2D                     targetExtent
        ) {
            if (!batch.pipeline.isValid() || !device.isPipelineAlive(batch.pipeline)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "SpriteBatch pipeline is not valid.");
            }
            if (frameSlot >= batch.instanceBuffers.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "SpriteBatch frameSlot is out of range.");
            }

            if (batch.sprites.empty() || targetExtent.width == 0u || targetExtent.height == 0u) {
                batch.lastDrawCalls = 0u;
                return 0u;
            }

            if (batch.sprites.size() > static_cast<size_t>(maxSpriteCount)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "SpriteBatch sprite count exceeds uint32 vertex limit.");
            }

            if (batch.needsSort) {
                std::stable_sort(
                    batch.sprites.begin(),
                    batch.sprites.end(),
                    [](const SpriteDesc& a, const SpriteDesc& b) noexcept {
                        return a.sortLayer < b.sortLayer;
                    }
                );
                batch.needsSort = false;
            }

            const auto                count = static_cast<uint32_t>(batch.sprites.size());
            SpriteInstanceBufferSlot& slot  = batch.instanceBuffers[frameSlot];

            if (count > slot.capacitySprites) {
                const uint32_t doubled      = (slot.capacitySprites <= maxSpriteCount / 2u) ? (slot.capacitySprites * 2u) : maxSpriteCount;
                const uint32_t nextCapacity = std::max(doubled, count);

                auto grownSlot = allocateInstanceSlot(device, nextCapacity);
                if (!grownSlot) {
                    return std::unexpected(std::move(grownSlot.error()));
                }

                if (slot.buffer.isValid()) {
                    static_cast<void>(device.destroyBuffer(slot.buffer));
                }
                slot = *grownSlot;
            }

            batch.gpuInstances.resize(count);
            for (uint32_t i = 0u; i < count; ++i) {
                const SpriteDesc& sprite = batch.sprites[i];
                batch.gpuInstances[i]    = GpuSpriteInstance{
                    .posAndSize   = {sprite.position.x, sprite.position.y, sprite.size.x, sprite.size.y},
                    .uvRect       = {sprite.uvMin.x, sprite.uvMin.y, sprite.uvMax.x, sprite.uvMax.y},
                    .color        = sprite.color,
                    .originAndRot = {sprite.origin.x, sprite.origin.y, sprite.rotationRadians, 0.0f},
                    .textureIndex = sprite.bindlessTextureIndex,
                    .pad0         = 0u,
                    .pad1         = 0u,
                    .pad2         = 0u
                };
            }

            auto writeResult = device.writeBuffer(
                slot.buffer,
                0u,
                std::as_bytes(std::span<const GpuSpriteInstance>{batch.gpuInstances})
            );
            if (!writeResult) {
                return std::unexpected(std::move(writeResult.error()));
            }

            cmd.setViewport(aru::graphics::Viewport{
                .x        = 0.0f,
                .y        = 0.0f,
                .width    = static_cast<float>(targetExtent.width),
                .height   = static_cast<float>(targetExtent.height),
                .minDepth = 0.0f,
                .maxDepth = 1.0f
            });
            cmd.setScissor(aru::graphics::Rect2D{
                .x      = 0,
                .y      = 0,
                .width  = targetExtent.width,
                .height = targetExtent.height
            });

            auto bindResult = cmd.bindGraphicsPipeline(batch.pipeline);
            if (!bindResult) {
                return std::unexpected(std::move(bindResult.error()));
            }

            const aru::math::Mat4 vp = batch.activeCamera.viewProjectionMatrix();
            const SpritePushConstants pc{
                .vpCol0           = vp[0],
                .vpCol1           = vp[1],
                .vpCol2           = vp[2],
                .vpCol3           = vp[3],
                .instancesAddress = slot.deviceAddress,
                .instanceCount    = count,
                .pad0             = 0u
            };

            auto pushResult = cmd.pushConstants(
                batch.pipeline,
                aru::graphics::ShaderStageFlag::Vertex,
                0u,
                std::as_bytes(std::span<const SpritePushConstants, 1>{&pc, 1u})
            );
            if (!pushResult) {
                return std::unexpected(std::move(pushResult.error()));
            }

            cmd.draw(count * 6u);
            batch.lastDrawCalls = 1u;
            return 1u;
        }

        aru::base::Result<void> SpriteBatch::reloadPipeline(
            aru::graphics::handle::Device&                  device,
            std::span<const uint32_t>                       shaderSpirvWords,
            const aru::graphics::handle::TimelineSemaphore& retireTimeline,
            uint64_t                                        retireValue
        ) {
            if (shaderSpirvWords.empty()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch reload shader SPIR-V must not be empty.");
            }
            if (batch.colorFormat == aru::graphics::Format::Unknown) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch colorFormat must not be Unknown.");
            }
            if (!retireTimeline.isValid()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SpriteBatch reload requires a valid retireTimeline.");
            }

            auto pipelineResult = createSpriteBatchPipeline(device, batch.colorFormat, shaderSpirvWords);
            if (!pipelineResult) {
                return std::unexpected(std::move(pipelineResult.error()));
            }
            const aru::graphics::PipelineHandle newPipeline = *pipelineResult;

            if (batch.pipeline.isValid()) {
                auto deferResult = device.deferDestroyPipeline(batch.pipeline, retireTimeline, retireValue);
                if (!deferResult) {
                    static_cast<void>(device.destroyPipeline(newPipeline));
                    return std::unexpected(std::move(deferResult.error()));
                }
            }

            batch.pipeline = newPipeline;
            return {};
        }

        uint32_t SpriteBatch::spriteCount() const noexcept {
            return static_cast<uint32_t>(batch.sprites.size());
        }

        uint32_t SpriteBatch::lastDrawCallCount() const noexcept {
            return batch.lastDrawCalls;
        }

        void SpriteBatch::destroy(aru::graphics::handle::Device& device) noexcept {
            for (SpriteInstanceBufferSlot& slot : batch.instanceBuffers) {
                if (slot.buffer.isValid()) {
                    static_cast<void>(device.destroyBuffer(slot.buffer));
                }
            }
            batch.instanceBuffers.clear();

            if (batch.pipeline.isValid()) {
                static_cast<void>(device.destroyPipeline(batch.pipeline));
                batch.pipeline = {};
            }

            batch.sprites.clear();
            batch.gpuInstances.clear();
            batch.lastSortLayer = 0.0f;
            batch.lastDrawCalls = 0u;
            batch.inFrame       = false;
            batch.needsSort     = false;
        }
    }
}
