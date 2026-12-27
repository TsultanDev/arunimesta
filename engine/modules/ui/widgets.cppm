module;
#include <cstdint>
#include <span>
#include <string_view>

export module aru.ui:Widgets;

import aru.core;
import :Types;
import :Layout;
import :Context;

export namespace aru::ui {
    struct PanelDesc {
        LayoutDirection       direction{LayoutDirection::Column};
        SizeSpec              width{SizeSpec::fill()};
        SizeSpec              height{SizeSpec::fill()};
        aru::math::EdgeInsets padding{};
        float                 gap{0.0f};
        bool                  drawBackground{true};
        bool                  drawBorder{true};
        bool                  elevated{false};
    };

    struct ButtonResult {
        bool            clicked{false};
        bool            hovered{false};
        bool            held{false};
        aru::math::Rect rect{};
    };

    struct ViewportSlotResult {
        aru::math::Rect bounds{};
        bool            hovered{false};
        bool            focused{false};
        aru::math::Vec2 localMousePos{};
    };

    struct GraphCanvasDesc {
        aru::math::Vec2 defaultPan{};
        float           defaultZoom{1.0f};
        SizeSpec        width{SizeSpec::fill()};
        SizeSpec        height{SizeSpec::fill()};
    };

    struct GraphNodeResult {
        aru::math::Rect screenRect{};
        bool            selected{false};
        bool            dragged{false};
    };

    void beginPanel(handle::UiContext& ui, std::string_view id, const PanelDesc& desc = {});
    void endPanel(handle::UiContext& ui);

    void label(handle::UiContext& ui, std::string_view text);

    [[nodiscard]] ButtonResult button(handle::UiContext& ui, std::string_view text);
    bool toggle(handle::UiContext& ui, std::string_view text, bool& value);
    bool sliderFloat(handle::UiContext& ui, std::string_view text, float& value, float minVal, float maxVal);
    bool splitter(handle::UiContext& ui, std::string_view id, LayoutDirection direction, float& ratio, float minRatio = 0.1f, float maxRatio = 0.9f);
    bool tabBar(handle::UiContext& ui, std::string_view id, std::span<const std::string_view> labels, uint32_t& activeIndex);

    [[nodiscard]] ViewportSlotResult viewportSlot(
        handle::UiContext& ui,
        std::string_view   id,
        uint64_t           textureHandleId,
        SizeSpec           width  = SizeSpec::fill(),
        SizeSpec           height = SizeSpec::fill()
    );

    void beginGraphCanvas(handle::UiContext& ui, std::string_view id, const GraphCanvasDesc& desc = {});
    [[nodiscard]] GraphNodeResult graphNode(
        handle::UiContext& ui,
        std::string_view   id,
        std::string_view   title,
        aru::math::Vec2&   position,
        aru::math::Vec2    size = {180.0f, 80.0f}
    );
    void graphEdge(handle::UiContext& ui, aru::math::Vec2 fromPos, aru::math::Vec2 toPos);
    void endGraphCanvas(handle::UiContext& ui);
}
