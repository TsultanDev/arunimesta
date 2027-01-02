module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

export module aru.renderer:render3d.Gltf;

import aru.core;
import :render2d.Texture2D;
import :render3d.Mesh;
import :render3d.Animation;

export namespace aru::render3d {
    inline constexpr auto invalid_gltf_index = uint32_t{0xFFFFFFFFu};

    struct GltfMaterialData {
        std::string     name{};
        aru::math::Vec4 base_color_factor{1.0f, 1.0f, 1.0f, 1.0f};
        float           roughness_factor{0.65f};
        float           metallic_factor{0.0f};
        float           normal_scale{1.0f};
        uint32_t        albedo_image_index{invalid_gltf_index};
        uint32_t        normal_image_index{invalid_gltf_index};
        uint32_t        roughness_image_index{invalid_gltf_index};
    };

    struct GltfPrimitiveData {
        std::string                    name{};
        MeshData                       mesh{};
        uint32_t                       material_index{invalid_gltf_index};
        aru::math::Mat4                node_matrix{aru::math::Mat4::identity()};
        std::vector<SkinVertexWeights> skin_weights{};
        uint32_t                       skin_index{invalid_gltf_index};
    };

    struct GltfAsset {
        std::vector<GltfPrimitiveData>           primitives{};
        std::vector<GltfMaterialData>            materials{};
        std::vector<aru::render2d::DecodedImage> images{};
        std::vector<SkeletonData>                skeletons{};
        std::vector<AnimationClip>               animations{};
    };

    struct GltfGpuPrimitive {
        std::string     name{};
        GpuMesh         mesh{};
        uint32_t        material_index{invalid_gltf_index};
        aru::math::Mat4 node_matrix{aru::math::Mat4::identity()};
    };

    struct GltfGpuAsset {
        std::vector<GltfGpuPrimitive>         primitives{};
        std::vector<GltfMaterialData>         materials{};
        std::vector<aru::render2d::Texture2D> textures{};

        [[nodiscard]] bool isValid() const noexcept {
            return !primitives.empty();
        }
    };

    [[nodiscard]] aru::base::Result<GltfAsset>    loadGlbMemory(std::span<const std::byte> glb_bytes, std::string_view base_dir = {});
    [[nodiscard]] aru::base::Result<GltfAsset>    loadGltfFile(std::string_view path);
    [[nodiscard]] aru::base::Result<GltfGpuAsset> uploadGltfAsset(aru::graphics::Device& device, aru::graphics::SamplerHandle sampler, const GltfAsset& asset);
    void                                          destroyGltfAsset(aru::graphics::Device& device, GltfGpuAsset& asset) noexcept;
}
