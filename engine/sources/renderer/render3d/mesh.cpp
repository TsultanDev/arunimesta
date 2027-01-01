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
        aru::math::Vec3 normal = aru::math::normalize(aru::math::cross(p1 - p0, p2 - p0));
        if (aru::math::lengthSquared(normal) <= aru::math::epsilon) {
            normal = {0.0f, 1.0f, 0.0f};
        }

        const auto baseIndex = static_cast<uint32_t>(data.vertices.size());
        data.vertices.push_back(aru::render3d::Vertex3D{
            .posU    = {p0.x, p0.y, p0.z, uv0.x},
            .normalV = {normal.x, normal.y, normal.z, uv0.y},
            .color   = c0
        });
        data.vertices.push_back(aru::render3d::Vertex3D{
            .posU    = {p1.x, p1.y, p1.z, uv1.x},
            .normalV = {normal.x, normal.y, normal.z, uv1.y},
            .color   = c1
        });
        data.vertices.push_back(aru::render3d::Vertex3D{
            .posU    = {p2.x, p2.y, p2.z, uv2.x},
            .normalV = {normal.x, normal.y, normal.z, uv2.y},
            .color   = c2
        });

        data.indices.push_back(baseIndex + 0u);
        data.indices.push_back(baseIndex + 1u);
        data.indices.push_back(baseIndex + 2u);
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
        const auto baseIndex = static_cast<uint32_t>(data.vertices.size());
        data.vertices.push_back(aru::render3d::Vertex3D{
            .posU    = {p0.x, p0.y, p0.z, 0.0f},
            .normalV = {normal.x, normal.y, normal.z, 1.0f},
            .color   = color
        });
        data.vertices.push_back(aru::render3d::Vertex3D{
            .posU    = {p1.x, p1.y, p1.z, 1.0f},
            .normalV = {normal.x, normal.y, normal.z, 1.0f},
            .color   = color
        });
        data.vertices.push_back(aru::render3d::Vertex3D{
            .posU    = {p2.x, p2.y, p2.z, 1.0f},
            .normalV = {normal.x, normal.y, normal.z, 0.0f},
            .color   = color
        });
        data.vertices.push_back(aru::render3d::Vertex3D{
            .posU    = {p3.x, p3.y, p3.z, 0.0f},
            .normalV = {normal.x, normal.y, normal.z, 0.0f},
            .color   = color
        });

        data.indices.push_back(baseIndex + 0u);
        data.indices.push_back(baseIndex + 1u);
        data.indices.push_back(baseIndex + 2u);
        data.indices.push_back(baseIndex + 0u);
        data.indices.push_back(baseIndex + 2u);
        data.indices.push_back(baseIndex + 3u);
    }
}

namespace aru::render3d {
    MeshData makePyramidMesh(float baseSize, float height) {
        const float half = std::max(baseSize, 0.01f) * 0.5f;
        const float topY = std::max(height, 0.01f);

        const aru::math::Vec3 fl{-half, 0.0f, half};
        const aru::math::Vec3 fr{half, 0.0f, half};
        const aru::math::Vec3 br{half, 0.0f, -half};
        const aru::math::Vec3 bl{-half, 0.0f, -half};
        const aru::math::Vec3 apex{0.0f, topY, 0.0f};

        const aru::math::Vec4 cRed{0.96f, 0.28f, 0.30f, 1.0f};
        const aru::math::Vec4 cGreen{0.24f, 0.86f, 0.42f, 1.0f};
        const aru::math::Vec4 cBlue{0.25f, 0.52f, 0.98f, 1.0f};
        const aru::math::Vec4 cYellow{0.98f, 0.80f, 0.22f, 1.0f};
        const aru::math::Vec4 cApex{0.98f, 0.94f, 0.45f, 1.0f};
        const aru::math::Vec4 cBase{0.34f, 0.36f, 0.46f, 1.0f};

        MeshData data{};
        data.vertices.reserve(18u);
        data.indices.reserve(18u);

        // Front (+Z), right (+X), back (-Z), left (-X) faces in CCW outward winding.
        appendTriangle(data, fl, fr, apex, {0.0f, 1.0f}, {1.0f, 1.0f}, {0.5f, 0.0f}, cRed, cGreen, cApex);
        appendTriangle(data, fr, br, apex, {0.0f, 1.0f}, {1.0f, 1.0f}, {0.5f, 0.0f}, cGreen, cBlue, cApex);
        appendTriangle(data, br, bl, apex, {0.0f, 1.0f}, {1.0f, 1.0f}, {0.5f, 0.0f}, cBlue, cYellow, cApex);
        appendTriangle(data, bl, fl, apex, {0.0f, 1.0f}, {1.0f, 1.0f}, {0.5f, 0.0f}, cYellow, cRed, cApex);

        // Bottom (-Y) face.
        appendTriangle(data, fl, bl, br, {0.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}, cBase, cBase, cBase);
        appendTriangle(data, fl, br, fr, {0.0f, 0.0f}, {1.0f, 1.0f}, {1.0f, 0.0f}, cBase, cBase, cBase);
        return data;
    }

    MeshData makeCubeMesh(float size, const aru::math::Vec4& color) {
        const float h = std::max(size, 0.01f) * 0.5f;

        MeshData data{};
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
        const float hw = std::max(width, 0.01f) * 0.5f;
        const float hd = std::max(depth, 0.01f) * 0.5f;

        MeshData data{};
        data.vertices.reserve(4u);
        data.indices.reserve(6u);
        appendQuad(data, {-hw, 0.0f, hd}, {hw, 0.0f, hd}, {hw, 0.0f, -hd}, {-hw, 0.0f, -hd}, {0.0f, 1.0f, 0.0f}, color);
        return data;
    }

    MeshData makeUvSphereMesh(float radius, uint32_t rings, uint32_t sectors, const aru::math::Vec4& color) {
        const float    r          = std::max(radius, 0.01f);
        const uint32_t safeRings  = std::max(rings, 3u);
        const uint32_t safeSector = std::max(sectors, 3u);

        MeshData data{};
        data.vertices.reserve(static_cast<size_t>(safeRings + 1u) * static_cast<size_t>(safeSector + 1u));
        data.indices.reserve(static_cast<size_t>(safeRings) * static_cast<size_t>(safeSector) * 6u);

        for (uint32_t ring = 0u; ring <= safeRings; ++ring) {
            const float v    = static_cast<float>(ring) / static_cast<float>(safeRings);
            const float phi  = v * aru::math::pi;
            const float sinP = std::sin(phi);
            const float cosP = std::cos(phi);

            for (uint32_t sector = 0u; sector <= safeSector; ++sector) {
                const float u     = static_cast<float>(sector) / static_cast<float>(safeSector);
                const float theta = u * aru::math::two_pi;
                const float nx    = sinP * std::cos(theta);
                const float ny    = cosP;
                const float nz    = sinP * std::sin(theta);

                data.vertices.push_back(Vertex3D{
                    .posU    = {nx * r, ny * r, nz * r, u},
                    .normalV = {nx, ny, nz, v},
                    .color   = color
                });
            }
        }

        const uint32_t stride = safeSector + 1u;
        for (uint32_t ring = 0u; ring < safeRings; ++ring) {
            for (uint32_t sector = 0u; sector < safeSector; ++sector) {
                const uint32_t a = ring * stride + sector;
                const uint32_t b = (ring + 1u) * stride + sector;
                const uint32_t c = (ring + 1u) * stride + (sector + 1u);
                const uint32_t d = ring * stride + (sector + 1u);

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

    aru::base::Result<GpuMesh> uploadMesh(aru::graphics::handle::Device& device, const MeshData& data) {
        if (data.vertices.empty() || data.indices.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "MeshData vertices and indices must not be empty.");
        }
        if (data.vertices.size() > std::numeric_limits<uint32_t>::max() || data.indices.size() > std::numeric_limits<uint32_t>::max()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "MeshData vertex or index count exceeds uint32_t range.");
        }

        const auto vertexCount = static_cast<uint32_t>(data.vertices.size());
        const auto indexCount  = static_cast<uint32_t>(data.indices.size());
        for (const uint32_t index : data.indices) {
            if (index >= vertexCount) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "MeshData contains an index out of vertex buffer bounds.");
            }
        }

        const uint64_t vertexBytes = static_cast<uint64_t>(data.vertices.size()) * sizeof(Vertex3D);
        const uint64_t indexBytes  = static_cast<uint64_t>(data.indices.size()) * sizeof(uint32_t);

        const aru::graphics::BufferDesc vbDesc{
            .size               = vertexBytes,
            .usage              = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Vertex} | aru::graphics::BufferUsageFlag::DeviceAddress | aru::graphics::BufferUsageFlag::TransferDst,
            .memoryUsage        = aru::graphics::MemoryUsage::GpuOnly,
            .persistentlyMapped = false
        };
        auto vbResult = device.createBuffer(vbDesc);
        if (!vbResult) {
            return std::unexpected(std::move(vbResult.error()));
        }
        const aru::graphics::BufferHandle vb = *vbResult;

        auto vbInfoResult = device.bufferInfo(vb);
        if (!vbInfoResult || vbInfoResult->deviceAddress == 0u) {
            static_cast<void>(device.destroyBuffer(vb));
            if (!vbInfoResult) {
                return std::unexpected(std::move(vbInfoResult.error()));
            }
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Mesh vertex buffer returned null device address.");
        }

        auto vbUpload = device.uploadBufferData(vb, 0u, std::as_bytes(std::span<const Vertex3D>{data.vertices}));
        if (!vbUpload) {
            static_cast<void>(device.destroyBuffer(vb));
            return std::unexpected(std::move(vbUpload.error()));
        }

        const aru::graphics::BufferDesc ibDesc{
            .size               = indexBytes,
            .usage              = aru::base::Flags<aru::graphics::BufferUsageFlag>{aru::graphics::BufferUsageFlag::Index} | aru::graphics::BufferUsageFlag::TransferDst,
            .memoryUsage        = aru::graphics::MemoryUsage::GpuOnly,
            .persistentlyMapped = false
        };
        auto ibResult = device.createBuffer(ibDesc);
        if (!ibResult) {
            static_cast<void>(device.destroyBuffer(vb));
            return std::unexpected(std::move(ibResult.error()));
        }
        const aru::graphics::BufferHandle ib = *ibResult;

        auto ibUpload = device.uploadBufferData(ib, 0u, std::as_bytes(std::span<const uint32_t>{data.indices}));
        if (!ibUpload) {
            static_cast<void>(device.destroyBuffer(ib));
            static_cast<void>(device.destroyBuffer(vb));
            return std::unexpected(std::move(ibUpload.error()));
        }

        return GpuMesh{
            .vertexBuffer        = vb,
            .indexBuffer         = ib,
            .vertexBufferAddress = vbInfoResult->deviceAddress,
            .vertexCount         = vertexCount,
            .indexCount          = indexCount
        };
    }

    void destroyMesh(aru::graphics::handle::Device& device, GpuMesh& mesh) noexcept {
        if (mesh.indexBuffer.isValid()) {
            static_cast<void>(device.destroyBuffer(mesh.indexBuffer));
        }
        if (mesh.vertexBuffer.isValid()) {
            static_cast<void>(device.destroyBuffer(mesh.vertexBuffer));
        }
        mesh = {};
    }
}
