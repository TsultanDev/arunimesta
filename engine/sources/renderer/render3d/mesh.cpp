module;
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <span>
#include <utility>

module aru.renderer;

import aru.core;
import :render3d.Mesh;

namespace {
    void appendTriangle(
        aru::render3d::MeshData& data,
        const aru::math::Vec3&   p0,
        const aru::math::Vec3&   p1,
        const aru::math::Vec3&   p2,
        const aru::math::Vec2&   uv0,
        const aru::math::Vec2&   uv1,
        const aru::math::Vec2&   uv2,
        const aru::math::Vec4&   c0,
        const aru::math::Vec4&   c1,
        const aru::math::Vec4&   c2
    ) {
        auto normal = aru::math::normalize(aru::math::cross(p1 - p0, p2 - p0));
        if (aru::math::lengthSquared(normal) <= aru::math::epsilon) {
            normal = {0.0f, 1.0f, 0.0f};
        }

        const auto base_index = static_cast<uint32_t>(data.vertices.size());
        data.vertices.push_back(aru::render3d::Vertex3D{
            .pos_u    = {p0.x, p0.y, p0.z, uv0.x},
            .normal_v = {normal.x, normal.y, normal.z, uv0.y},
            .color    = c0
        });
        data.vertices.push_back(aru::render3d::Vertex3D{
            .pos_u    = {p1.x, p1.y, p1.z, uv1.x},
            .normal_v = {normal.x, normal.y, normal.z, uv1.y},
            .color    = c1
        });
        data.vertices.push_back(aru::render3d::Vertex3D{
            .pos_u    = {p2.x, p2.y, p2.z, uv2.x},
            .normal_v = {normal.x, normal.y, normal.z, uv2.y},
            .color    = c2
        });

        data.indices.push_back(base_index + 0u);
        data.indices.push_back(base_index + 1u);
        data.indices.push_back(base_index + 2u);
    }

    void appendQuad(
        aru::render3d::MeshData& data,
        const aru::math::Vec3&   p0,
        const aru::math::Vec3&   p1,
        const aru::math::Vec3&   p2,
        const aru::math::Vec3&   p3,
        const aru::math::Vec3&   normal,
        const aru::math::Vec4&   color
    ) {
        const auto base_index = static_cast<uint32_t>(data.vertices.size());
        data.vertices.push_back(aru::render3d::Vertex3D{
            .pos_u    = {p0.x, p0.y, p0.z, 0.0f},
            .normal_v = {normal.x, normal.y, normal.z, 1.0f},
            .color    = color
        });
        data.vertices.push_back(aru::render3d::Vertex3D{
            .pos_u    = {p1.x, p1.y, p1.z, 1.0f},
            .normal_v = {normal.x, normal.y, normal.z, 1.0f},
            .color    = color
        });
        data.vertices.push_back(aru::render3d::Vertex3D{
            .pos_u    = {p2.x, p2.y, p2.z, 1.0f},
            .normal_v = {normal.x, normal.y, normal.z, 0.0f},
            .color    = color
        });
        data.vertices.push_back(aru::render3d::Vertex3D{
            .pos_u    = {p3.x, p3.y, p3.z, 0.0f},
            .normal_v = {normal.x, normal.y, normal.z, 0.0f},
            .color    = color
        });

        data.indices.push_back(base_index + 0u);
        data.indices.push_back(base_index + 1u);
        data.indices.push_back(base_index + 2u);
        data.indices.push_back(base_index + 0u);
        data.indices.push_back(base_index + 2u);
        data.indices.push_back(base_index + 3u);
    }
}

namespace aru::render3d {
    MeshData makePyramidMesh(float base_size, float height) {
        const auto half  = std::max(base_size, 0.01f) * 0.5f;
        const auto top_y = std::max(height, 0.01f);

        const auto fl   = aru::math::Vec3{-half, 0.0f, half};
        const auto fr   = aru::math::Vec3{half, 0.0f, half};
        const auto br   = aru::math::Vec3{half, 0.0f, -half};
        const auto bl   = aru::math::Vec3{-half, 0.0f, -half};
        const auto apex = aru::math::Vec3{0.0f, top_y, 0.0f};

        const auto c_red    = aru::math::Vec4{0.96f, 0.28f, 0.30f, 1.0f};
        const auto c_green  = aru::math::Vec4{0.24f, 0.86f, 0.42f, 1.0f};
        const auto c_blue   = aru::math::Vec4{0.25f, 0.52f, 0.98f, 1.0f};
        const auto c_yellow = aru::math::Vec4{0.98f, 0.80f, 0.22f, 1.0f};
        const auto c_apex   = aru::math::Vec4{0.98f, 0.94f, 0.45f, 1.0f};
        const auto c_base   = aru::math::Vec4{0.34f, 0.36f, 0.46f, 1.0f};

        auto data = MeshData{};
        data.vertices.reserve(18u);
        data.indices.reserve(18u);

        // Front (+Z), right (+X), back (-Z), left (-X) faces in CCW outward winding.
        appendTriangle(data, fl, fr, apex, {0.0f, 1.0f}, {1.0f, 1.0f}, {0.5f, 0.0f}, c_red, c_green, c_apex);
        appendTriangle(data, fr, br, apex, {0.0f, 1.0f}, {1.0f, 1.0f}, {0.5f, 0.0f}, c_green, c_blue, c_apex);
        appendTriangle(data, br, bl, apex, {0.0f, 1.0f}, {1.0f, 1.0f}, {0.5f, 0.0f}, c_blue, c_yellow, c_apex);
        appendTriangle(data, bl, fl, apex, {0.0f, 1.0f}, {1.0f, 1.0f}, {0.5f, 0.0f}, c_yellow, c_red, c_apex);

        // Bottom (-Y) face.
        appendTriangle(data, fl, bl, br, {0.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}, c_base, c_base, c_base);
        appendTriangle(data, fl, br, fr, {0.0f, 0.0f}, {1.0f, 1.0f}, {1.0f, 0.0f}, c_base, c_base, c_base);
        return data;
    }

    MeshData makeCubeMesh(float size, const aru::math::Vec4& color) {
        const auto h = std::max(size, 0.01f) * 0.5f;

        auto data = MeshData{};
        data.vertices.reserve(24u);
        data.indices.reserve(36u);

        appendQuad(data, {-h, -h, h}, {h, -h, h}, {h, h, h}, {-h, h, h}, {0.0f, 0.0f, 1.0f}, color);
        appendQuad(data, {h, -h, -h}, {-h, -h, -h}, {-h, h, -h}, {h, h, -h}, {0.0f, 0.0f, -1.0f}, color);
        appendQuad(data, {h, -h, h}, {h, -h, -h}, {h, h, -h}, {h, h, h}, {1.0f, 0.0f, 0.0f}, color);
        appendQuad(data, {-h, -h, -h}, {-h, -h, h}, {-h, h, h}, {-h, h, -h}, {-1.0f, 0.0f, 0.0f}, color);
        appendQuad(data, {-h, h, h}, {h, h, h}, {h, h, -h}, {-h, h, -h}, {0.0f, 1.0f, 0.0f}, color);
        appendQuad(data, {-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}, {0.0f, -1.0f, 0.0f}, color);
        return data;
    }

    MeshData makePlaneMesh(float width, float depth, const aru::math::Vec4& color) {
        const auto hw = std::max(width, 0.01f) * 0.5f;
        const auto hd = std::max(depth, 0.01f) * 0.5f;

        auto data = MeshData{};
        data.vertices.reserve(4u);
        data.indices.reserve(6u);
        appendQuad(data, {-hw, 0.0f, hd}, {hw, 0.0f, hd}, {hw, 0.0f, -hd}, {-hw, 0.0f, -hd}, {0.0f, 1.0f, 0.0f}, color);
        return data;
    }

    MeshData makeUvSphereMesh(float radius, uint32_t rings, uint32_t sectors, const aru::math::Vec4& color) {
        const auto r           = std::max(radius, 0.01f);
        const auto safe_rings  = std::max(rings, 3u);
        const auto safe_sector = std::max(sectors, 3u);

        auto data = MeshData{};
        data.vertices.reserve(static_cast<size_t>(safe_rings + 1u) * static_cast<size_t>(safe_sector + 1u));
        data.indices.reserve(static_cast<size_t>(safe_rings) * static_cast<size_t>(safe_sector) * 6u);

        for (auto ring = uint32_t{0u}; ring <= safe_rings; ++ring) {
            const auto v     = static_cast<float>(ring) / static_cast<float>(safe_rings);
            const auto phi   = v * aru::math::pi;
            const auto sin_p = std::sin(phi);
            const auto cos_p = std::cos(phi);

            for (auto sector = uint32_t{0u}; sector <= safe_sector; ++sector) {
                const auto u     = static_cast<float>(sector) / static_cast<float>(safe_sector);
                const auto theta = u * aru::math::two_pi;
                const auto nx    = sin_p * std::cos(theta);
                const auto ny    = cos_p;
                const auto nz    = sin_p * std::sin(theta);

                data.vertices.push_back(Vertex3D{
                    .pos_u    = {nx * r, ny * r, nz * r, u},
                    .normal_v = {nx, ny, nz, v},
                    .color    = color
                });
            }
        }

        const auto stride = safe_sector + 1u;
        for (auto ring = uint32_t{0u}; ring < safe_rings; ++ring) {
            for (auto sector = uint32_t{0u}; sector < safe_sector; ++sector) {
                const auto a = ring * stride + sector;
                const auto b = (ring + 1u) * stride + sector;
                const auto c = (ring + 1u) * stride + (sector + 1u);
                const auto d = ring * stride + (sector + 1u);

                data.indices.push_back(a);
                data.indices.push_back(d);
                data.indices.push_back(b);

                data.indices.push_back(d);
                data.indices.push_back(c);
                data.indices.push_back(b);
            }
        }

        return data;
    }

    aru::base::Result<GpuMesh> uploadMesh(aru::graphics::Device& device, const MeshData& data) {
        if (data.vertices.empty() || data.indices.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "MeshData vertices and indices must not be empty.");
        }
        if (data.vertices.size() > std::numeric_limits<uint32_t>::max() || data.indices.size() > std::numeric_limits<uint32_t>::max()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "MeshData vertex or index count exceeds uint32_t range.");
        }

        const auto vertex_count = static_cast<uint32_t>(data.vertices.size());
        const auto index_count  = static_cast<uint32_t>(data.indices.size());
        for (const auto index : data.indices) {
            if (index >= vertex_count) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "MeshData contains an index out of vertex buffer bounds.");
            }
        }

        const auto vertex_bytes = static_cast<uint64_t>(data.vertices.size()) * sizeof(Vertex3D);
        const auto index_bytes  = static_cast<uint64_t>(data.indices.size()) * sizeof(uint32_t);

        const auto vb_desc = aru::graphics::BufferDesc{
            .size                = vertex_bytes,
            .usage               = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Vertex} | aru::graphics::BufferUsageFlag::DeviceAddress | aru::graphics::BufferUsageFlag::TransferDst,
            .memory_usage        = aru::graphics::MemoryUsage::GpuOnly,
            .persistently_mapped = false
        };
        auto vb_result = device.createBuffer(vb_desc);
        if (!vb_result) {
            return std::unexpected(std::move(vb_result.error()));
        }
        const auto vb = *vb_result;

        auto vb_info_result = device.bufferInfo(vb);
        if (!vb_info_result || vb_info_result->device_address == 0u) {
            static_cast<void>(device.destroyBuffer(vb));
            if (!vb_info_result) {
                return std::unexpected(std::move(vb_info_result.error()));
            }
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Mesh vertex buffer returned null device address.");
        }

        auto vb_upload = device.uploadBufferData(vb, 0u, std::as_bytes(std::span<const Vertex3D>{data.vertices}));
        if (!vb_upload) {
            static_cast<void>(device.destroyBuffer(vb));
            return std::unexpected(std::move(vb_upload.error()));
        }

        const auto ib_desc = aru::graphics::BufferDesc{
            .size                = index_bytes,
            .usage               = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Index} | aru::graphics::BufferUsageFlag::TransferDst,
            .memory_usage        = aru::graphics::MemoryUsage::GpuOnly,
            .persistently_mapped = false
        };
        auto ib_result = device.createBuffer(ib_desc);
        if (!ib_result) {
            static_cast<void>(device.destroyBuffer(vb));
            return std::unexpected(std::move(ib_result.error()));
        }
        const auto ib = *ib_result;

        auto ib_upload = device.uploadBufferData(ib, 0u, std::as_bytes(std::span<const uint32_t>{data.indices}));
        if (!ib_upload) {
            static_cast<void>(device.destroyBuffer(ib));
            static_cast<void>(device.destroyBuffer(vb));
            return std::unexpected(std::move(ib_upload.error()));
        }

        return GpuMesh{
            .vertex_buffer         = vb,
            .index_buffer          = ib,
            .vertex_buffer_address = vb_info_result->device_address,
            .vertex_count          = vertex_count,
            .index_count           = index_count
        };
    }

    aru::base::Result<GpuMesh> uploadDynamicMesh(aru::graphics::Device& device, const MeshData& data) {
        if (data.vertices.empty() || data.indices.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "MeshData vertices and indices must not be empty.");
        }
        if (data.vertices.size() > std::numeric_limits<uint32_t>::max() || data.indices.size() > std::numeric_limits<uint32_t>::max()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "MeshData vertex or index count exceeds uint32_t range.");
        }

        const auto vertex_count = static_cast<uint32_t>(data.vertices.size());
        const auto index_count  = static_cast<uint32_t>(data.indices.size());
        for (const auto index : data.indices) {
            if (index >= vertex_count) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "MeshData contains an index out of vertex buffer bounds.");
            }
        }

        const auto vertex_bytes = static_cast<uint64_t>(data.vertices.size()) * sizeof(Vertex3D);
        const auto index_bytes  = static_cast<uint64_t>(data.indices.size()) * sizeof(uint32_t);

        const auto vb_desc = aru::graphics::BufferDesc{
            .size                = vertex_bytes,
            .usage               = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Vertex} | aru::graphics::BufferUsageFlag::DeviceAddress,
            .memory_usage        = aru::graphics::MemoryUsage::CpuToGpu,
            .persistently_mapped = true
        };
        auto vb_result = device.createBuffer(vb_desc);
        if (!vb_result) {
            return std::unexpected(std::move(vb_result.error()));
        }
        const auto vb = *vb_result;

        auto vb_info_result = device.bufferInfo(vb);
        if (!vb_info_result || vb_info_result->device_address == 0u) {
            static_cast<void>(device.destroyBuffer(vb));
            if (!vb_info_result) {
                return std::unexpected(std::move(vb_info_result.error()));
            }
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Dynamic mesh vertex buffer returned null device address.");
        }

        auto vb_write = device.writeBuffer(vb, 0u, std::as_bytes(std::span<const Vertex3D>{data.vertices}));
        if (!vb_write) {
            static_cast<void>(device.destroyBuffer(vb));
            return std::unexpected(std::move(vb_write.error()));
        }

        const auto ib_desc = aru::graphics::BufferDesc{
            .size                = index_bytes,
            .usage               = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Index} | aru::graphics::BufferUsageFlag::TransferDst,
            .memory_usage        = aru::graphics::MemoryUsage::GpuOnly,
            .persistently_mapped = false
        };
        auto ib_result = device.createBuffer(ib_desc);
        if (!ib_result) {
            static_cast<void>(device.destroyBuffer(vb));
            return std::unexpected(std::move(ib_result.error()));
        }
        const auto ib = *ib_result;

        auto ib_upload = device.uploadBufferData(ib, 0u, std::as_bytes(std::span<const uint32_t>{data.indices}));
        if (!ib_upload) {
            static_cast<void>(device.destroyBuffer(ib));
            static_cast<void>(device.destroyBuffer(vb));
            return std::unexpected(std::move(ib_upload.error()));
        }

        return GpuMesh{
            .vertex_buffer         = vb,
            .index_buffer          = ib,
            .vertex_buffer_address = vb_info_result->device_address,
            .vertex_count          = vertex_count,
            .index_count           = index_count
        };
    }

    aru::base::Result<void> updateDynamicMeshVertices(
        aru::graphics::Device&    device,
        const GpuMesh&            mesh,
        std::span<const Vertex3D> vertices
    ) {
        if (!mesh.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Dynamic GpuMesh handle is invalid.");
        }
        if (vertices.size() != static_cast<size_t>(mesh.vertex_count)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Dynamic mesh vertex update count does not match buffer vertex count.");
        }
        return device.writeBuffer(mesh.vertex_buffer, 0u, std::as_bytes(vertices));
    }

    void destroyMesh(aru::graphics::Device& device, GpuMesh& mesh) noexcept {
        if (mesh.index_buffer.isValid()) {
            static_cast<void>(device.destroyBuffer(mesh.index_buffer));
        }
        if (mesh.vertex_buffer.isValid()) {
            static_cast<void>(device.destroyBuffer(mesh.vertex_buffer));
        }
        mesh = {};
    }
}
