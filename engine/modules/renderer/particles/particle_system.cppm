module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

export module aru.renderer:particles.ParticleSystem;

import aru.core;
import :render2d.Camera2D;
import :render3d.Camera3D;

namespace aru::renderer {
    struct alignas(16) GpuParticleInstance {
        aru::math::Vec4 pos_and_size{};
        aru::math::Vec4 color{};
        aru::math::Vec4 rot_and_params{};
        uint32_t        shape_kind{0u};
        uint32_t        texture_index{0u};
        uint32_t        pad0{0u};
        uint32_t        pad1{0u};
    };

    static_assert(sizeof(GpuParticleInstance) == 64u);
    static_assert(std::is_trivially_copyable_v<GpuParticleInstance>);

    struct ParticleInstanceBufferSlot {
        aru::graphics::BufferHandle buffer{};
        uint64_t                    device_address{0u};
        uint32_t                    capacity_particles{0u};
    };
}

export namespace aru::renderer {
    enum class ParticleShape : uint32_t {
        SoftCircle = 0,
        Spark      = 1,
        Quad       = 2
    };

    struct ParticleEmitterDesc {
        aru::math::Vec3 position{0.0f, 0.0f, 0.0f};
        aru::math::Vec3 position_jitter{0.1f, 0.1f, 0.1f};
        aru::math::Vec3 velocity_min{-1.0f, 1.0f, -1.0f};
        aru::math::Vec3 velocity_max{1.0f, 3.0f, 1.0f};
        aru::math::Vec3 gravity{0.0f, -6.0f, 0.0f};
        float           drag{0.5f};
        aru::math::Vec4 color_start{1.0f, 0.9f, 0.4f, 1.0f};
        aru::math::Vec4 color_end{1.0f, 0.3f, 0.1f, 0.0f};
        float           size_start{0.25f};
        float           size_end{0.05f};
        float           aspect{1.0f};
        float           softness{0.75f};
        float           rotation_min{0.0f};
        float           rotation_max{6.2831853f};
        float           angular_velocity_min{-2.0f};
        float           angular_velocity_max{2.0f};
        float           lifetime_min{0.35f};
        float           lifetime_max{0.75f};
        float           emit_rate{24.0f};
        ParticleShape   shape{ParticleShape::SoftCircle};
        uint32_t        bindless_texture_index{0u};
        bool            additive{false};
    };

    struct Particle {
        aru::math::Vec3 position{};
        aru::math::Vec3 velocity{};
        aru::math::Vec3 gravity{};
        aru::math::Vec4 color_start{};
        aru::math::Vec4 color_end{};
        float           size_start{0.25f};
        float           size_end{0.05f};
        float           aspect{1.0f};
        float           softness{0.75f};
        float           rotation{0.0f};
        float           angular_velocity{0.0f};
        float           drag{0.0f};
        float           age{0.0f};
        float           lifetime{1.0f};
        ParticleShape   shape{ParticleShape::SoftCircle};
        uint32_t        bindless_texture_index{0u};
        bool            additive{false};
    };

    class ParticleSystem {
        std::vector<Particle> particles{};
        uint32_t              max_particles{2048u};
        uint32_t              rng_state{0xA511E9B3u};
        float                 stream_accumulator{0.0f};

        [[nodiscard]] float nextRandom01() noexcept;
        [[nodiscard]] float randomRange(float min_val, float max_val) noexcept;
        void                spawnOne(const ParticleEmitterDesc& desc);

        public:
        explicit ParticleSystem(uint32_t capacity = 2048u, uint32_t seed = 0xA511E9B3u);

        void                                    clear() noexcept;
        void                                    setSeed(uint32_t seed) noexcept;
        uint32_t                                emitBurst(const ParticleEmitterDesc& desc, uint32_t count);
        uint32_t                                emitStream(const ParticleEmitterDesc& desc, float delta_seconds);
        void                                    update(float delta_seconds) noexcept;
        [[nodiscard]] size_t                    activeCount() const noexcept;
        [[nodiscard]] uint32_t                  maxParticles() const noexcept;
        [[nodiscard]] std::span<const Particle> activeParticles() const noexcept;
    };

    struct ParticleRendererDesc {
        aru::graphics::Format     color_format{aru::graphics::Format::R8G8B8A8Unorm};
        aru::graphics::Format     depth_format{aru::graphics::Format::D32Sfloat};
        std::span<const uint32_t> shader_spirv_words{};
        uint32_t                  max_frames_in_flight{2u};
        uint32_t                  initial_particle_capacity{1024u};
    };

    class ParticleRenderer;
    using ParticleRendererHandle = aru::base::Handle<ParticleRenderer>;

    [[nodiscard]] aru::base::Result<ParticleRendererHandle> createParticleRenderer(
        aru::graphics::Device&      device,
        const ParticleRendererDesc& desc
    );

    class ParticleRenderer {
        aru::graphics::PipelineHandle           alpha_pipeline{};
        aru::graphics::PipelineHandle           additive_pipeline{};
        aru::graphics::Format                   color_format{aru::graphics::Format::Unknown};
        aru::graphics::Format                   depth_format{aru::graphics::Format::Unknown};
        std::vector<ParticleInstanceBufferSlot> instance_buffers{};
        std::vector<GpuParticleInstance>        gpu_instances{};
        uint32_t                                last_draw_calls{0u};
        uint32_t                                last_particle_count{0u};

        ParticleRenderer() noexcept = default;

        friend aru::base::Result<ParticleRendererHandle> createParticleRenderer(
            aru::graphics::Device&      device,
            const ParticleRendererDesc& desc
        );

        [[nodiscard]] aru::base::Result<uint32_t> flushInternal(
            aru::graphics::Device&              device,
            const aru::graphics::CommandBuffer& cmd,
            uint32_t                            frame_slot,
            aru::graphics::Extent2D             target_extent,
            const aru::math::Mat4&              vp,
            const aru::math::Vec3&              cam_right,
            const aru::math::Vec3&              cam_up,
            float                               mode_2d,
            const ParticleSystem&               system
        );

        public:
        ~ParticleRenderer() noexcept;

        ParticleRenderer(const ParticleRenderer&)            = delete("Pinned engine object; manage via Handle<T>");
        ParticleRenderer& operator=(const ParticleRenderer&) = delete("Pinned engine object; manage via Handle<T>");

        ParticleRenderer(ParticleRenderer&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        ParticleRenderer& operator=(ParticleRenderer&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] aru::base::Result<uint32_t> flush3D(
            aru::graphics::Device&              device,
            const aru::graphics::CommandBuffer& cmd,
            uint32_t                            frame_slot,
            aru::graphics::Extent2D             target_extent,
            const aru::render3d::Camera3D&      camera,
            const ParticleSystem&               system
        );
        [[nodiscard]] aru::base::Result<uint32_t> flush2D(
            aru::graphics::Device&              device,
            const aru::graphics::CommandBuffer& cmd,
            uint32_t                            frame_slot,
            aru::graphics::Extent2D             target_extent,
            const aru::render2d::Camera2D&      camera,
            const ParticleSystem&               system
        );
        [[nodiscard]] uint32_t lastDrawCallCount() const noexcept;
        [[nodiscard]] uint32_t lastRenderedParticleCount() const noexcept;
        void                   destroy(aru::graphics::Device& device) noexcept;
    };

    static_assert(aru::base::PinnedObject<ParticleRenderer>);
}
