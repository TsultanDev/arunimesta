module;
#include <cstdint>
#include <type_traits>
#include <vector>

export module aru.renderer:render3d.Mesh;

import aru.core;

export namespace aru::render3d {
    struct alignas(16) Vertex3D {
        aru::math::Vec4 posU{};
        aru::math::Vec4 normalV{};
        aru::math::Vec4 color{};
    };

    static_assert(sizeof(Vertex3D) == 48u);
    static_assert(std::is_trivially_copyable_v<Vertex3D>);

    struct MeshData {
        std::vector<Vertex3D> vertices{};
        std::vector<uint32_t> indices{};
    };

    struct GpuMesh {
        aru::graphics::BufferHandle vertexBuffer{};
        aru::graphics::BufferHandle indexBuffer{};
        uint64_t                    vertexBufferAddress{0u};
        uint32_t                    vertexCount{0u};
        uint32_t                    indexCount{0u};

        [[nodiscard]] bool isValid() const noexcept {
            return vertexBuffer.isValid() && indexBuffer.isValid() && vertexBufferAddress != 0u && vertexCount > 0u && indexCount > 0u;
        }
    };

    [[nodiscard]] MeshData makePyramidMesh(float baseSize = 1.4f, float height = 1.6f);
    [[nodiscard]] MeshData makeCubeMesh(float size = 1.0f, const aru::math::Vec4& color = {1.0f, 1.0f, 1.0f, 1.0f});
    [[nodiscard]] MeshData makePlaneMesh(float width = 4.0f, float depth = 4.0f, const aru::math::Vec4& color = {1.0f, 1.0f, 1.0f, 1.0f});
    [[nodiscard]] MeshData makeUvSphereMesh(float radius = 0.5f, uint32_t rings = 16u, uint32_t sectors = 24u, const aru::math::Vec4& color = {1.0f, 1.0f, 1.0f, 1.0f});

    [[nodiscard]] aru::base::Result<GpuMesh> uploadMesh(aru::graphics::handle::Device& device, const MeshData& data);
    void                                     destroyMesh(aru::graphics::handle::Device& device, GpuMesh& mesh) noexcept;
}
