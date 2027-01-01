module;
#include <cstdint>
#include <vector>

export module aru.ui:Layout;

import aru.core;
import :Types;

export namespace aru::ui {
    enum class LayoutDirection : uint32_t {
        Row    = 0,
        Column = 1
    };

    enum class SizeMode : uint32_t {
        Fixed    = 0,
        Fill     = 1,
        Fit      = 2,
        Fraction = 3
    };

    struct SizeSpec {
        SizeMode mode{SizeMode::Fill};
        float    value{1.0f};
        float    minSize{0.0f};
        float    maxSize{1.0e9f};

        [[nodiscard]] static constexpr SizeSpec fixed(float v, float minV = 0.0f, float maxV = 1.0e9f) noexcept {
            return {SizeMode::Fixed, v, minV, maxV};
        }

        [[nodiscard]] static constexpr SizeSpec fill(float weight = 1.0f, float minV = 0.0f, float maxV = 1.0e9f) noexcept {
            return {SizeMode::Fill, weight, minV, maxV};
        }

        [[nodiscard]] static constexpr SizeSpec fit(float minV = 0.0f, float maxV = 1.0e9f) noexcept {
            return {SizeMode::Fit, 0.0f, minV, maxV};
        }

        [[nodiscard]] static constexpr SizeSpec fraction(float f, float minV = 0.0f, float maxV = 1.0e9f) noexcept {
            return {SizeMode::Fraction, f, minV, maxV};
        }
    };

    enum class LayoutAlign : uint32_t {
        Start   = 0,
        Center  = 1,
        End     = 2,
        Stretch = 3
    };

    struct LayoutNodeDesc {
        WidgetId              id{};
        LayoutDirection       direction{LayoutDirection::Column};
        SizeSpec              width{SizeSpec::fill()};
        SizeSpec              height{SizeSpec::fill()};
        aru::math::EdgeInsets padding{};
        float                 gap{0.0f};
        LayoutAlign           crossAlign{LayoutAlign::Stretch};
        bool                  clipsChildren{true};
        bool                  scrollableY{false};
        float                 scrollOffsetY{0.0f};
        bool                  isFloating{false};
        aru::math::Rect       floatingRect{};
    };

    struct LayoutNode {
        LayoutNodeDesc  desc{};
        uint32_t        parent{aru::base::invalid_index};
        uint32_t        firstChild{aru::base::invalid_index};
        uint32_t        lastChild{aru::base::invalid_index};
        uint32_t        nextSibling{aru::base::invalid_index};
        aru::math::Vec2 intrinsicSize{};
        aru::math::Vec2 measuredSize{};
        float           contentMainSize{0.0f};
        aru::math::Rect computedRect{};
        aru::math::Rect clipRect{};
    };

    class LayoutTree {
        std::vector<LayoutNode> nodes{};
        std::vector<uint32_t>   openStack{};
        aru::math::Rect         rootClipBounds{};

        void measureNode(uint32_t index) noexcept;
        void arrangeNode(uint32_t index, aru::math::Rect rect, aru::math::Rect parentClip) noexcept;

        public:
        LayoutTree() noexcept = default;

        LayoutTree(const LayoutTree&)            = delete;
        LayoutTree& operator=(const LayoutTree&) = delete;

        LayoutTree(LayoutTree&&) noexcept            = default;
        LayoutTree& operator=(LayoutTree&&) noexcept = default;

        void clear() noexcept;

        uint32_t beginNode(const LayoutNodeDesc& desc, aru::math::Vec2 intrinsicSize = {});
        uint32_t addLeaf(const LayoutNodeDesc& desc, aru::math::Vec2 intrinsicSize = {});
        bool     endNode() noexcept;

        void solve(aru::math::Rect rootBounds) noexcept;

        [[nodiscard]] uint32_t          nodeCount() const noexcept;
        [[nodiscard]] const LayoutNode* node(uint32_t index) const noexcept;
        [[nodiscard]] LayoutNode*       nodeMutable(uint32_t index) noexcept;
        [[nodiscard]] const LayoutNode* findById(WidgetId id) const noexcept;
    };
}
