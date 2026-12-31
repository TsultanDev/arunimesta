module;
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

export module aru.renderer:render3d.Renderer3D;

import aru.core;
import :render3d.Camera3D;
import :render3d.Mesh;

namespace aru::render3d {
    struct alignas(16) GpuFrame3D {
        aru::math::Vec4 vpCol0{};
        aru::math::Vec4 vpCol1{};
        aru::math::Vec4 vpCol2{};
        aru::math::Vec4 vpCol3{};
        aru::math::Vec4 viewCol0{};
        aru::math::Vec4 viewCol1{};
        aru::math::Vec4 viewCol2{};
        aru::math::Vec4 viewCol3{};
        aru::math::Vec4 cameraPosAndAspect{};
        aru::math::Vec4 lightDirAndIntensity{};
        aru::math::Vec4 skyColor{};
        aru::math::Vec4 groundColor{};
    };

    static_assert(sizeof(GpuFrame3D) == 192u);
    static_assert(std::is_trivially_copyable_v<GpuFrame3D>);

    struct alignas(16) GpuMeshDrawItem {
        aru::math::Vec4 modelCol0{};
        aru::math::Vec4 modelCol1{};
        aru::math::Vec4 modelCol2{};
        aru::math::Vec4 modelCol3{};
        aru::math::Vec4 normalCol0{};
        aru::math::Vec4 normalCol1{};
        aru::math::Vec4 normalCol2{};
        aru::math::Vec4 baseColor{};
        aru::math::Vec4 rimColorAndPower{};
    };

    static_assert(sizeof(GpuMeshDrawItem) == 144u);
    static_assert(std::is_trivially_copyable_v<GpuMeshDrawItem>);

    struct alignas(16) GizmoVertex {
        aru::math::Vec4 posAndPad{};
        aru::math::Vec4 color{};
    };

    static_assert(sizeof(GizmoVertex) == 32u);
    static_assert(std::is_trivially_copyable_v<GizmoVertex>);

    struct FrameBufferSlot {
        aru::graphics::BufferHandle buffer{};
        uint64_t                    deviceAddress{0u};
    };

    struct DrawBufferSlot {
        aru::graphics::BufferHandle buffer{};
        uint64_t                    deviceAddress{0u};
        uint32_t                    capacityDraws{0u};
    };

    struct QueuedMeshDraw {
        aru::graphics::BufferHandle indexBuffer{};
        uint64_t                    vertexBufferAddress{0u};
        uint32_t                    indexCount{0u};
        uint32_t                    drawItemIndex{0u};
    };
}

export namespace aru::render3d {
    struct SceneLighting3D {
        aru::math::Vec3 lightDirection{-0.45f, -0.82f, -0.35f};
        float           lightIntensity{1.15f};
        aru::math::Vec4 skyColor{0.34f, 0.44f, 0.62f, 1.0f};
        aru::math::Vec4 groundColor{0.11f, 0.10f, 0.14f, 1.0f};
    };

    struct MeshDrawDesc {
        aru::math::Mat4 modelMatrix{aru::math::Mat4::identity()};
        aru::math::Vec4 baseColor{1.0f, 1.0f, 1.0f, 1.0f};
        aru::math::Vec4 rimColor{0.40f, 0.72f, 1.0f, 0.45f};
        float           rimPower{3.0f};
    };

    struct Grid3DDesc {
        float gridSpacing{1.0f};
        float majorInterval{5.0f};
        float fadeDistance{36.0f};
        float gridExtent{64.0f};
        float axisWidth{1.6f};
        float opacity{0.72f};
    };

    struct Gizmo3DDesc {
        aru::math::Vec3 origin{0.0f, 0.0f, 0.0f};
        float           worldScaleFactor{0.16f};
        bool            drawWorldGizmo{true};
        bool            drawCornerTriad{true};
        float           cornerNdcX{0.82f};
        float           cornerNdcY{-0.76f};
        float           cornerHalfSize{0.13f};
        uint32_t        highlightedAxis{0u};
    };

    struct Renderer3DDesc {
        aru::graphics::Format     colorFormat{aru::graphics::Format::R8G8B8A8Unorm};
        aru::graphics::Format     depthFormat{aru::graphics::Format::D32Sfloat};
        std::span<const uint32_t> meshSpirvWords{};
        std::span<const uint32_t> gridSpirvWords{};
        std::span<const uint32_t> gizmoSpirvWords{};
        uint32_t                  maxFramesInFlight{2u};
        uint32_t                  initialDrawCapacity{256u};
    };

    struct Renderer3DReloadDesc {
        std::span<const uint32_t> meshSpirvWords{};
        std::span<const uint32_t> gridSpirvWords{};
        std::span<const uint32_t> gizmoSpirvWords{};
    };

    namespace handle {
        class Renderer3D;
    }

    class Renderer3D;
    using Renderer3DOwner = aru::base::Owner<Renderer3D>;

    [[nodiscard]] aru::base::Result<Renderer3DOwner> createRenderer3D(aru::graphics::handle::Device& device, const Renderer3DDesc& desc);

    class Renderer3D {
        aru::graphics::PipelineHandle solidMeshPipeline{};
        aru::graphics::PipelineHandle wireframeMeshPipeline{};
        aru::graphics::PipelineHandle gridPipeline{};
        aru::graphics::PipelineHandle gizmoPipeline{};
        aru::graphics::Format         colorFormat{aru::graphics::Format::Unknown};
        aru::graphics::Format         depthFormat{aru::graphics::Format::Unknown};
        aru::graphics::BufferHandle   gizmoVertexBuffer{};
        uint64_t                      gizmoVertexBufferAddress{0u};
        uint32_t                      gizmoVertexCount{0u};
        std::vector<FrameBufferSlot>  frameBuffers{};
        std::vector<DrawBufferSlot>   drawBuffers{};
        std::vector<QueuedMeshDraw>   queuedDraws{};
        std::vector<GpuMeshDrawItem>  gpuDrawItems{};
        Camera3D                      activeCamera{};
        SceneLighting3D               activeLighting{};
        GpuFrame3D                    activeFrameData{};
        uint32_t                      lastMeshDrawCount{0u};
        bool                          inFrame{false};

        Renderer3D() noexcept = default;

        friend class handle::Renderer3D;
        friend aru::base::Result<Renderer3DOwner> createRenderer3D(aru::graphics::handle::Device& device, const Renderer3DDesc& desc);

        public:
        ~Renderer3D() noexcept;

        Renderer3D(const Renderer3D&)            = delete;
        Renderer3D& operator=(const Renderer3D&) = delete;

        Renderer3D(Renderer3D&&) noexcept            = delete;
        Renderer3D& operator=(Renderer3D&&) noexcept = delete;
    };

    static_assert(aru::base::PinnedDataClass<Renderer3D>);

    namespace handle {
        class Renderer3D {
            aru::render3d::Renderer3D& renderer;

            public:
            explicit Renderer3D(aru::render3d::Renderer3D& target) noexcept;

            Renderer3D(const Renderer3D&) noexcept = default;
            Renderer3D(Renderer3D&&) noexcept      = default;

            void                                      begin(const Camera3D& camera, const SceneLighting3D& lighting = {}) noexcept;
            void                                      drawMesh(const GpuMesh& mesh, const MeshDrawDesc& drawDesc);
            void                                      end() noexcept;
            [[nodiscard]] aru::base::Result<void>     uploadFrameData(aru::graphics::handle::Device& device, uint32_t frameSlot);
            [[nodiscard]] aru::base::Result<uint32_t> flushMeshes(aru::graphics::handle::Device& device, const aru::graphics::handle::CommandBuffer& cmd, uint32_t frameSlot, aru::graphics::Extent2D targetExtent, bool wireframe = false);
            [[nodiscard]] aru::base::Result<uint32_t> flushGrid(const aru::graphics::handle::CommandBuffer& cmd, uint32_t frameSlot, aru::graphics::Extent2D targetExtent, const Grid3DDesc& gridDesc = {});
            [[nodiscard]] aru::base::Result<uint32_t> flushGizmo(const aru::graphics::handle::CommandBuffer& cmd, uint32_t frameSlot, aru::graphics::Extent2D targetExtent, const Gizmo3DDesc& gizmoDesc = {});
            [[nodiscard]] aru::base::Result<void>     reloadPipelines(
                aru::graphics::handle::Device&                  device,
                const Renderer3DReloadDesc&                     desc,
                const aru::graphics::handle::TimelineSemaphore& retireTimeline,
                uint64_t                                        retireValue
            );
            [[nodiscard]] bool                        isWireframeSupported() const noexcept;
            [[nodiscard]] uint32_t                    queuedMeshCount() const noexcept;
            [[nodiscard]] uint32_t                    lastMeshDrawCalls() const noexcept;
            void                                      destroy(aru::graphics::handle::Device& device) noexcept;
        };
    }
}
