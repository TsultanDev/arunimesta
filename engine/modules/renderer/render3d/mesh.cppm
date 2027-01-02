module;
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

export module aru.renderer:render3d.Mesh;

import aru.core;

export namespace aru::render3d {
    struct alignas(16) Vertex3D {
        aru::math::Vec4 pos_u{};
        aru::math::Vec4 normal_v{};
        aru::math::Vec4 color{};
    };

    static_assert(sizeof(Vertex3D) == 48u);
    static_assert(std::is_trivially_copyable_v<Vertex3D>);

    struct MeshData {
        std::vector<Vertex3D> vertices{};
        std::vector<uint32_t> indices{};
    };

    struct GpuMesh {
        aru::graphics::BufferHandle vertex_buffer{};
        aru::graphics::BufferHandle index_buffer{};
        uint64_t                    vertex_buffer_address{0u};
        uint32_t                    vertex_count{0u};
        uint32_t                    index_count{0u};

        [[nodiscard]] bool isValid() const noexcept {
            return vertex_buffer.isValid() && index_buffer.isValid() && vertex_buffer_address != 0u && vertex_count > 0u && index_count > 0u;
        }
    };

    [[nodiscard]] MeshData makePyramidMesh(float base_size = 1.4f, float height = 1.6f);
    [[nodiscard]] MeshData makeCubeMesh(float size = 1.0f, const aru::math::Vec4& color = {1.0f, 1.0f, 1.0f, 1.0f});
    [[nodiscard]] MeshData makePlaneMesh(float width = 4.0f, float depth = 4.0f, const aru::math::Vec4& color = {1.0f, 1.0f, 1.0f, 1.0f});
    [[nodiscard]] MeshData makeUvSphereMesh(float radius = 0.5f, uint32_t rings = 16u, uint32_t sectors = 24u, const aru::math::Vec4& color = {1.0f, 1.0f, 1.0f, 1.0f});

    [[nodiscard]] aru::base::Result<GpuMesh> uploadMesh(aru::graphics::Device& device, const MeshData& data);
    [[nodiscard]] aru::base::Result<GpuMesh> uploadDynamicMesh(aru::graphics::Device& device, const MeshData& data);
    [[nodiscard]] aru::base::Result<void>    updateDynamicMeshVertices(aru::graphics::Device& device, const GpuMesh& mesh, std::span<const Vertex3D> vertices);
    void                                     destroyMesh(aru::graphics::Device& device, GpuMesh& mesh) noexcept;
}
