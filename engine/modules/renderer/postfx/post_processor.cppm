module;
#include <cstdint>
#include <span>

export module aru.renderer:postfx.PostProcessor;

import aru.core;

export namespace aru::renderer {
    struct PostFxSettings {
        bool  enabled{true};
        bool  bloom_enabled{true};
        bool  fxaa_enabled{true};
        float bloom_threshold{0.75f};
        float bloom_knee{0.45f};
        float bloom_intensity{0.55f};
        float exposure{1.05f};
        float fxaa_span_max{8.0f};
    };

    struct PostProcessorDesc {
        aru::graphics::Format     output_format{aru::graphics::Format::B8G8R8A8Srgb};
        aru::graphics::Extent2D   extent{1280u, 720u};
        std::span<const uint32_t> shader_spirv_words{};
    };

    class PostProcessor;
    using PostProcessorHandle = aru::base::Handle<PostProcessor>;

    class PostProcessor {
        aru::graphics::ShaderHandle   shader{};
        aru::graphics::PipelineHandle hdr_pipeline{};
        aru::graphics::PipelineHandle output_pipeline{};
        aru::graphics::SamplerHandle  sampler{};
        aru::graphics::ImageHandle    hdr_image{};
        aru::graphics::ImageHandle    bloom_a{};
        aru::graphics::ImageHandle    bloom_b{};
        uint32_t                      hdr_bindless{aru::graphics::invalid_bindless_index};
        uint32_t                      bloom_a_bindless{aru::graphics::invalid_bindless_index};
        uint32_t                      bloom_b_bindless{aru::graphics::invalid_bindless_index};
        aru::graphics::Format         output_format{aru::graphics::Format::Unknown};
        aru::graphics::Extent2D       current_extent{};
        aru::graphics::Extent2D       bloom_extent{};
        uint32_t                      last_draw_calls{0u};
        bool                          hdr_initialized{false};
        bool                          bloom_a_initialized{false};
        bool                          bloom_b_initialized{false};

        PostProcessor() = default;
        void releaseTargets(aru::graphics::Device& device) noexcept;
        [[nodiscard]] aru::base::Result<void> allocateTargets(aru::graphics::Device& device, aru::graphics::Extent2D target_extent);
        [[nodiscard]] aru::base::Result<uint32_t> runBloomPasses(const aru::graphics::CommandBuffer& cmd, const PostFxSettings& settings);

        friend aru::base::Result<PostProcessorHandle> createPostProcessor(aru::graphics::Device& device, const PostProcessorDesc& desc);

        public:
        ~PostProcessor() noexcept = default;

        PostProcessor(const PostProcessor&)            = delete("Pinned engine object; manage via Handle<T>");
        PostProcessor& operator=(const PostProcessor&) = delete("Pinned engine object; manage via Handle<T>");

        PostProcessor(PostProcessor&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        PostProcessor& operator=(PostProcessor&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] aru::base::Result<void>     resize(aru::graphics::Device& device, aru::graphics::Extent2D new_extent);
        [[nodiscard]] aru::base::Result<void>     beginHdrScenePass(
            const aru::graphics::CommandBuffer&       cmd,
            aru::graphics::ImageHandle                depth_image,
            const aru::graphics::ColorAttachmentDesc& color_attachment,
            const aru::graphics::DepthAttachmentDesc& depth_attachment
        );
        [[nodiscard]] aru::base::Result<uint32_t> executeToSwapchain(
            const aru::graphics::CommandBuffer& cmd,
            const aru::graphics::Swapchain&     swapchain,
            uint32_t                            image_index,
            const PostFxSettings&               settings = {}
        );
        [[nodiscard]] aru::base::Result<uint32_t> executeToImage(
            const aru::graphics::CommandBuffer& cmd,
            aru::graphics::ImageHandle          dst_image,
            aru::graphics::Extent2D             dst_extent,
            const PostFxSettings&               settings = {}
        );

        [[nodiscard]] aru::graphics::ImageHandle hdrImage() const noexcept;
        [[nodiscard]] aru::graphics::Format      hdrFormat() const noexcept;
        [[nodiscard]] aru::graphics::Format      outputFormat() const noexcept;
        [[nodiscard]] aru::graphics::Extent2D    extent() const noexcept;
        [[nodiscard]] uint32_t                   lastDrawCalls() const noexcept;
        void                                     destroy(aru::graphics::Device& device) noexcept;
    };

    static_assert(aru::base::PinnedObject<PostProcessor>);

    [[nodiscard]] aru::base::Result<PostProcessorHandle> createPostProcessor(
        aru::graphics::Device&   device,
        const PostProcessorDesc& desc
    );
}
