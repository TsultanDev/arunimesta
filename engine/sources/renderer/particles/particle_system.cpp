module;
#include <algorithm>
#include <array>
#include <cmath>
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
import :render3d.Camera3D;
import :particles.ParticleSystem;

namespace {
    struct ParticlePushConstants {
        aru::math::Vec4 vp_col0{};
        aru::math::Vec4 vp_col1{};
        aru::math::Vec4 vp_col2{};
        aru::math::Vec4 vp_col3{};
        aru::math::Vec4 cam_right_and_mode{};
        aru::math::Vec4 cam_up_and_pad{};
        uint64_t        instances_address{0u};
        uint32_t        instance_offset{0u};
        uint32_t        instance_count{0u};
    };

    static_assert(sizeof(ParticlePushConstants) == 112u);
    static_assert(std::is_trivially_copyable_v<ParticlePushConstants>);

    inline constexpr auto max_particle_count = std::numeric_limits<uint32_t>::max() / 6u;

    [[nodiscard]] aru::base::Result<aru::renderer::ParticleInstanceBufferSlot> allocateInstanceSlot(
        aru::graphics::Device& device,
        uint32_t               particle_capacity
    ) {
        if (particle_capacity == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ParticleRenderer buffer capacity must be greater than zero.");
        }

        const auto stride = static_cast<uint64_t>(sizeof(aru::renderer::GpuParticleInstance));
        if (static_cast<uint64_t>(particle_capacity) > std::numeric_limits<uint64_t>::max() / stride) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "ParticleRenderer buffer byte size overflow.");
        }

        const auto buf_desc = aru::graphics::BufferDesc{
            .size                = static_cast<uint64_t>(particle_capacity) * stride,
            .usage               = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Storage} | aru::graphics::BufferUsageFlag::DeviceAddress,
            .memory_usage        = aru::graphics::MemoryUsage::CpuToGpu,
            .persistently_mapped = true
        };

        auto buffer_result = device.createBuffer(buf_desc);
        if (!buffer_result) {
            return std::unexpected(std::move(buffer_result.error()));
        }
        const auto buffer = *buffer_result;

        auto info_result = device.bufferInfo(buffer);
        if (!info_result) {
            static_cast<void>(device.destroyBuffer(buffer));
            return std::unexpected(std::move(info_result.error()));
        }
        if (info_result->device_address == 0u) {
            static_cast<void>(device.destroyBuffer(buffer));
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "ParticleRenderer instance buffer returned null device address.");
        }

        return aru::renderer::ParticleInstanceBufferSlot{
            .buffer             = buffer,
            .device_address     = info_result->device_address,
            .capacity_particles = particle_capacity
        };
    }

    [[nodiscard]] aru::base::Result<aru::graphics::PipelineHandle> createParticlePipeline(
        aru::graphics::Device&    device,
        aru::graphics::Format     color_format,
        aru::graphics::Format     depth_format,
        aru::graphics::BlendMode  blend_mode,
        aru::graphics::ShaderHandle shader
    ) {
        const auto color_formats = std::array<aru::graphics::Format, 1>{color_format};
        const auto push_ranges   = std::array<aru::graphics::PushConstantRange, 1>{
            aru::graphics::PushConstantRange{
                .stages = aru::graphics::ShaderStageFlag::Vertex,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(ParticlePushConstants))
            }
        };

        auto pipe_desc         = aru::graphics::GraphicsPipelineDesc{};
        pipe_desc.vertex_stage = aru::graphics::ShaderStageDesc{
            .shader      = shader,
            .stage       = aru::graphics::ShaderStageFlag::Vertex,
            .entry_point = "vsMain"
        };
        pipe_desc.fragment_stage = aru::graphics::ShaderStageDesc{
            .shader      = shader,
            .stage       = aru::graphics::ShaderStageFlag::Fragment,
            .entry_point = "fsMain"
        };
        pipe_desc.color_attachment_formats = color_formats;
        pipe_desc.depth_attachment_format  = depth_format;
        pipe_desc.push_constant_ranges     = push_ranges;
        pipe_desc.topology                 = aru::graphics::PrimitiveTopology::TriangleList;
        pipe_desc.polygon_mode             = aru::graphics::PolygonMode::Fill;
        pipe_desc.cull_mode                = aru::graphics::CullMode::None;
        pipe_desc.front_face               = aru::graphics::FrontFace::CounterClockwise;
        pipe_desc.blend_mode               = blend_mode;
        pipe_desc.use_bindless_textures    = true;
        pipe_desc.depth_test_enable        = (depth_format != aru::graphics::Format::Unknown);
        pipe_desc.depth_write_enable       = false;
        pipe_desc.depth_compare_op         = aru::graphics::CompareOp::LessOrEqual;

        return device.createGraphicsPipeline(pipe_desc);
    }

    [[nodiscard]] aru::renderer::GpuParticleInstance packParticle(const aru::renderer::Particle& p) noexcept {
        const auto safe_life = (p.lifetime > 1.0e-5f) ? p.lifetime : 1.0f;
        const auto t         = std::clamp(p.age / safe_life, 0.0f, 1.0f);
        const auto size      = p.size_start + (p.size_end - p.size_start) * t;
        const auto color     = aru::math::Vec4{
            p.color_start.x + (p.color_end.x - p.color_start.x) * t,
            p.color_start.y + (p.color_end.y - p.color_start.y) * t,
            p.color_start.z + (p.color_end.z - p.color_start.z) * t,
            p.color_start.w + (p.color_end.w - p.color_start.w) * t
        };

        return aru::renderer::GpuParticleInstance{
            .pos_and_size   = {p.position.x, p.position.y, p.position.z, std::max(size, 0.0f)},
            .color          = color,
            .rot_and_params = {p.rotation, std::max(p.aspect, 0.1f), std::clamp(p.softness, 0.01f, 1.0f), 0.0f},
            .shape_kind     = static_cast<uint32_t>(p.shape),
            .texture_index  = p.bindless_texture_index,
            .pad0           = 0u,
            .pad1           = 0u
        };
    }
}

namespace aru::renderer {
    ParticleSystem::ParticleSystem(uint32_t capacity, uint32_t seed)
        : max_particles(std::max(capacity, uint32_t{1u}))
        , rng_state((seed != 0u) ? seed : uint32_t{0xA511E9B3u}) {
        particles.reserve(max_particles);
    }

    float ParticleSystem::nextRandom01() noexcept {
        auto x = rng_state;
        x ^= x << 13u;
        x ^= x >> 17u;
        x ^= x << 5u;
        rng_state = (x != 0u) ? x : uint32_t{0xA511E9B3u};
        return static_cast<float>(x & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    }

    float ParticleSystem::randomRange(float min_val, float max_val) noexcept {
        if (max_val <= min_val) {
            return min_val;
        }
        return min_val + (max_val - min_val) * nextRandom01();
    }

    void ParticleSystem::spawnOne(const ParticleEmitterDesc& desc) {
        if (particles.size() >= max_particles) {
            return;
        }

        const auto jx   = randomRange(-std::abs(desc.position_jitter.x), std::abs(desc.position_jitter.x));
        const auto jy   = randomRange(-std::abs(desc.position_jitter.y), std::abs(desc.position_jitter.y));
        const auto jz   = randomRange(-std::abs(desc.position_jitter.z), std::abs(desc.position_jitter.z));
        const auto life = std::max(0.02f, randomRange(desc.lifetime_min, desc.lifetime_max));

        particles.push_back(Particle{
            .position               = {desc.position.x + jx, desc.position.y + jy, desc.position.z + jz},
            .velocity               = {
                randomRange(desc.velocity_min.x, desc.velocity_max.x),
                randomRange(desc.velocity_min.y, desc.velocity_max.y),
                randomRange(desc.velocity_min.z, desc.velocity_max.z)
            },
            .gravity                = desc.gravity,
            .color_start            = desc.color_start,
            .color_end              = desc.color_end,
            .size_start             = std::max(desc.size_start, 0.0f),
            .size_end               = std::max(desc.size_end, 0.0f),
            .aspect                 = std::max(desc.aspect, 0.1f),
            .softness               = std::clamp(desc.softness, 0.01f, 1.0f),
            .rotation               = randomRange(desc.rotation_min, desc.rotation_max),
            .angular_velocity       = randomRange(desc.angular_velocity_min, desc.angular_velocity_max),
            .drag                   = std::max(desc.drag, 0.0f),
            .age                    = 0.0f,
            .lifetime               = life,
            .shape                  = desc.shape,
            .bindless_texture_index = desc.bindless_texture_index,
            .additive               = desc.additive
        });
    }

    void ParticleSystem::clear() noexcept {
        particles.clear();
        stream_accumulator = 0.0f;
    }

    void ParticleSystem::setSeed(uint32_t seed) noexcept {
        rng_state = (seed != 0u) ? seed : uint32_t{0xA511E9B3u};
    }

    uint32_t ParticleSystem::emitBurst(const ParticleEmitterDesc& desc, uint32_t count) {
        auto spawned = uint32_t{0u};
        for (auto i = uint32_t{0u}; i < count; ++i) {
            if (particles.size() >= max_particles) {
                break;
            }
            spawnOne(desc);
            ++spawned;
        }
        return spawned;
    }

    uint32_t ParticleSystem::emitStream(const ParticleEmitterDesc& desc, float delta_seconds) {
        if (!(delta_seconds > 0.0f) || !std::isfinite(delta_seconds) ||
            !(desc.emit_rate > 0.0f) || !std::isfinite(desc.emit_rate)) {
            return 0u;
        }

        stream_accumulator += delta_seconds * desc.emit_rate;
        const auto to_emit = static_cast<uint32_t>(std::floor(stream_accumulator));
        if (to_emit == 0u) {
            return 0u;
        }
        stream_accumulator -= static_cast<float>(to_emit);
        return emitBurst(desc, to_emit);
    }

    void ParticleSystem::update(float delta_seconds) noexcept {
        if (!(delta_seconds > 0.0f) || !std::isfinite(delta_seconds)) {
            return;
        }

        auto i = size_t{0u};
        while (i < particles.size()) {
            auto& p = particles[i];
            p.age += delta_seconds;
            if (p.age >= p.lifetime || !std::isfinite(p.age)) {
                p = particles.back();
                particles.pop_back();
                continue;
            }

            p.velocity += p.gravity * delta_seconds;
            if (p.drag > 0.0f) {
                const auto damp = 1.0f / (1.0f + p.drag * delta_seconds);
                p.velocity *= damp;
            }
            p.position += p.velocity * delta_seconds;
            p.rotation += p.angular_velocity * delta_seconds;
            ++i;
        }
    }

    size_t ParticleSystem::activeCount() const noexcept {
        return particles.size();
    }

    uint32_t ParticleSystem::maxParticles() const noexcept {
        return max_particles;
    }

    std::span<const Particle> ParticleSystem::activeParticles() const noexcept {
        return particles;
    }

    ParticleRenderer::~ParticleRenderer() noexcept = default;

    aru::base::Result<ParticleRendererHandle> createParticleRenderer(
        aru::graphics::Device&      device,
        const ParticleRendererDesc& desc
    ) {
        if (desc.shader_spirv_words.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ParticleRenderer shader SPIR-V must not be empty.");
        }
        if (desc.max_frames_in_flight == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ParticleRenderer max_frames_in_flight must be at least 1.");
        }
        if (desc.color_format == aru::graphics::Format::Unknown) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "ParticleRenderer color_format must not be Unknown.");
        }

        auto shader_res = device.createShader(aru::graphics::ShaderDesc{.spirv_words = desc.shader_spirv_words});
        if (!shader_res) {
            return std::unexpected(std::move(shader_res.error()));
        }
        const auto shader = *shader_res;

        auto alpha_res = createParticlePipeline(device, desc.color_format, desc.depth_format, aru::graphics::BlendMode::AlphaBlend, shader);
        if (!alpha_res) {
            static_cast<void>(device.destroyShader(shader));
            return std::unexpected(std::move(alpha_res.error()));
        }

        auto additive_res = createParticlePipeline(device, desc.color_format, desc.depth_format, aru::graphics::BlendMode::Additive, shader);
        static_cast<void>(device.destroyShader(shader));
        if (!additive_res) {
            static_cast<void>(device.destroyPipeline(*alpha_res));
            return std::unexpected(std::move(additive_res.error()));
        }

        auto* raw = new (std::nothrow) ParticleRenderer();
        if (raw == nullptr) {
            static_cast<void>(device.destroyPipeline(*additive_res));
            static_cast<void>(device.destroyPipeline(*alpha_res));
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfMemory, "Failed to allocate ParticleRenderer.");
        }

        auto renderer               = aru::base::adoptHandle(raw);
        renderer->alpha_pipeline    = *alpha_res;
        renderer->additive_pipeline = *additive_res;
        renderer->color_format      = desc.color_format;
        renderer->depth_format      = desc.depth_format;

        const auto initial_cap = std::clamp(desc.initial_particle_capacity, uint32_t{1u}, max_particle_count);
        renderer->instance_buffers.reserve(desc.max_frames_in_flight);
        for (auto slot_idx = uint32_t{0u}; slot_idx < desc.max_frames_in_flight; ++slot_idx) {
            auto slot_res = allocateInstanceSlot(device, initial_cap);
            if (!slot_res) {
                renderer->destroy(device);
                return std::unexpected(std::move(slot_res.error()));
            }
            renderer->instance_buffers.push_back(*slot_res);
        }

        renderer->gpu_instances.reserve(initial_cap);
        return renderer;
    }

    aru::base::Result<uint32_t> ParticleRenderer::flushInternal(
        aru::graphics::Device&              device,
        const aru::graphics::CommandBuffer& cmd,
        uint32_t                            frame_slot,
        aru::graphics::Extent2D             target_extent,
        const aru::math::Mat4&              vp,
        const aru::math::Vec3&              cam_right,
        const aru::math::Vec3&              cam_up,
        float                               mode_2d,
        const ParticleSystem&               system
    ) {
        last_draw_calls     = 0u;
        last_particle_count = 0u;

        if (!alpha_pipeline.isValid() || !additive_pipeline.isValid() ||
            !device.isPipelineAlive(alpha_pipeline) || !device.isPipelineAlive(additive_pipeline)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "ParticleRenderer pipelines are not valid.");
        }
        if (frame_slot >= instance_buffers.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "ParticleRenderer frame_slot is out of range.");
        }

        const auto active = system.activeParticles();
        if (active.empty() || target_extent.width == 0u || target_extent.height == 0u) {
            return 0u;
        }
        if (active.size() > static_cast<size_t>(max_particle_count)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Particle count exceeds uint32 vertex limit.");
        }

        const auto total_count = static_cast<uint32_t>(active.size());
        auto&      slot        = instance_buffers[frame_slot];

        if (total_count > slot.capacity_particles) {
            const auto doubled  = (slot.capacity_particles <= max_particle_count / 2u) ? (slot.capacity_particles * 2u) : max_particle_count;
            const auto next_cap = std::max(doubled, total_count);
            auto       grown    = allocateInstanceSlot(device, next_cap);
            if (!grown) {
                return std::unexpected(std::move(grown.error()));
            }
            if (slot.buffer.isValid()) {
                static_cast<void>(device.destroyBuffer(slot.buffer));
            }
            slot = *grown;
        }

        gpu_instances.clear();
        gpu_instances.reserve(total_count);

        // Partition: [alpha..., additive...] in a single upload buffer.
        auto alpha_count = uint32_t{0u};
        for (const auto& p : active) {
            if (!p.additive) {
                gpu_instances.push_back(packParticle(p));
                ++alpha_count;
            }
        }
        auto additive_count = uint32_t{0u};
        for (const auto& p : active) {
            if (p.additive) {
                gpu_instances.push_back(packParticle(p));
                ++additive_count;
            }
        }

        const auto bytes = std::as_bytes(std::span<const GpuParticleInstance>{gpu_instances});
        if (const auto write_res = device.writeBuffer(slot.buffer, 0u, bytes); !write_res.has_value()) {
            return std::unexpected(write_res.error());
        }

        const auto viewport = aru::graphics::Viewport{
            .x         = 0.0f,
            .y         = 0.0f,
            .width     = static_cast<float>(target_extent.width),
            .height    = static_cast<float>(target_extent.height),
            .min_depth = 0.0f,
            .max_depth = 1.0f
        };
        const auto scissor = aru::graphics::Rect2D{
            .x      = 0,
            .y      = 0,
            .width  = target_extent.width,
            .height = target_extent.height
        };
        cmd.setViewport(viewport);
        cmd.setScissor(scissor);

        auto draws = uint32_t{0u};
        auto pc    = ParticlePushConstants{
            .vp_col0            = vp[0],
            .vp_col1            = vp[1],
            .vp_col2            = vp[2],
            .vp_col3            = vp[3],
            .cam_right_and_mode = {cam_right.x, cam_right.y, cam_right.z, mode_2d},
            .cam_up_and_pad     = {cam_up.x, cam_up.y, cam_up.z, 0.0f},
            .instances_address  = slot.device_address,
            .instance_offset    = 0u,
            .instance_count     = 0u
        };

        if (alpha_count > 0u) {
            if (const auto bind_res = cmd.bindGraphicsPipeline(alpha_pipeline); !bind_res.has_value()) {
                return std::unexpected(bind_res.error());
            }
            pc.instance_offset = 0u;
            pc.instance_count  = alpha_count;
            if (const auto pc_res = cmd.pushConstants(alpha_pipeline, aru::graphics::ShaderStageFlag::Vertex, 0u, std::as_bytes(std::span{&pc, 1u})); !pc_res.has_value()) {
                return std::unexpected(pc_res.error());
            }
            cmd.draw(alpha_count * 6u, 1u, 0u, 0u);
            ++draws;
        }

        if (additive_count > 0u) {
            if (const auto bind_res = cmd.bindGraphicsPipeline(additive_pipeline); !bind_res.has_value()) {
                return std::unexpected(bind_res.error());
            }
            pc.instance_offset = alpha_count;
            pc.instance_count  = additive_count;
            if (const auto pc_res = cmd.pushConstants(additive_pipeline, aru::graphics::ShaderStageFlag::Vertex, 0u, std::as_bytes(std::span{&pc, 1u})); !pc_res.has_value()) {
                return std::unexpected(pc_res.error());
            }
            cmd.draw(additive_count * 6u, 1u, 0u, 0u);
            ++draws;
        }

        last_draw_calls     = draws;
        last_particle_count = total_count;
        return draws;
    }

    aru::base::Result<uint32_t> ParticleRenderer::flush3D(
        aru::graphics::Device&              device,
        const aru::graphics::CommandBuffer& cmd,
        uint32_t                            frame_slot,
        aru::graphics::Extent2D             target_extent,
        const aru::render3d::Camera3D&      camera,
        const ParticleSystem&               system
    ) {
        auto cam          = camera;
        cam.viewport_size = {static_cast<float>(target_extent.width), static_cast<float>(target_extent.height)};
        return flushInternal(device, cmd, frame_slot, target_extent, cam.viewProjectionMatrix(), cam.right(), cam.up(), 0.0f, system);
    }

    aru::base::Result<uint32_t> ParticleRenderer::flush2D(
        aru::graphics::Device&              device,
        const aru::graphics::CommandBuffer& cmd,
        uint32_t                            frame_slot,
        aru::graphics::Extent2D             target_extent,
        const aru::render2d::Camera2D&      camera,
        const ParticleSystem&               system
    ) {
        auto cam          = camera;
        cam.viewport_size = {static_cast<float>(target_extent.width), static_cast<float>(target_extent.height)};
        const auto c      = std::cos(cam.rotation_radians);
        const auto s      = std::sin(cam.rotation_radians);
        const auto right  = aru::math::Vec3{c, s, 0.0f};
        const auto up     = aru::math::Vec3{-s, c, 0.0f};
        return flushInternal(device, cmd, frame_slot, target_extent, cam.viewProjectionMatrix(), right, up, 1.0f, system);
    }

    uint32_t ParticleRenderer::lastDrawCallCount() const noexcept {
        return last_draw_calls;
    }

    uint32_t ParticleRenderer::lastRenderedParticleCount() const noexcept {
        return last_particle_count;
    }

    void ParticleRenderer::destroy(aru::graphics::Device& device) noexcept {
        for (auto& slot : instance_buffers) {
            if (slot.buffer.isValid()) {
                static_cast<void>(device.destroyBuffer(slot.buffer));
                slot.buffer = {};
            }
            slot.device_address     = 0u;
            slot.capacity_particles = 0u;
        }
        instance_buffers.clear();
        gpu_instances.clear();

        if (additive_pipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(additive_pipeline));
            additive_pipeline = {};
        }
        if (alpha_pipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(alpha_pipeline));
            alpha_pipeline = {};
        }
        color_format        = aru::graphics::Format::Unknown;
        depth_format        = aru::graphics::Format::Unknown;
        last_draw_calls     = 0u;
        last_particle_count = 0u;
    }
}
