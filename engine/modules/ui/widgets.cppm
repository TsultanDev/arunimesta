module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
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

    enum class ButtonTone : uint32_t {
        Default   = 0,
        Primary   = 1,
        Secondary = 2,
        Ghost     = 3
    };

    struct ButtonDesc {
        bool             selected{false};
        ButtonTone       tone{ButtonTone::Default};
        SizeSpec         width{SizeSpec::fit()};
        bool             alignLeft{false};
        UiIconId         icon{UiIconId::None};
        UiFontStyle      fontStyle{UiFontStyle::Body};
        bool             iconOnly{false};
        std::string_view tooltip{};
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

    struct PixelCanvasResult {
        aru::math::Rect bounds{};
        bool            hovered{false};
        bool            pressed{false};
        bool            held{false};
        bool            released{false};
        uint32_t        pixelX{0u};
        uint32_t        pixelY{0u};
        bool            pixelValid{false};
    };

    struct GraphCanvasDesc {
        aru::math::Vec2 defaultPan{};
        float           defaultZoom{1.0f};
        SizeSpec        width{SizeSpec::fill()};
        SizeSpec        height{SizeSpec::fill()};
    };

    struct GraphNodeDesc {
        Color            headerColor{};
        Color            headerColorBottom{0.0f, 0.0f, 0.0f, 0.0f};
        UiIconId         headerIcon{UiIconId::None};
        std::string_view subtitle{};
        bool             useCustomHeaderColor{false};
        bool             hasInputPort{true};
        bool             hasOutputPort{true};
    };

    struct ScrollRegionDesc {
        SizeSpec              width{SizeSpec::fill()};
        SizeSpec              height{SizeSpec::fill()};
        aru::math::EdgeInsets padding{};
        float                 gap{6.0f};
    };

    struct GraphNodeResult {
        aru::math::Rect screenRect{};
        bool            selected{false};
        bool            dragged{false};
        bool            clicked{false};
    };

    void beginPanel(handle::UiContext& ui, std::string_view id, const PanelDesc& desc = {});
    void endPanel(handle::UiContext& ui);

    void label(handle::UiContext& ui, std::string_view text);
    void labelStyled(handle::UiContext& ui, std::string_view text, UiFontStyle fontStyle, Color color);
    void icon(handle::UiContext& ui, UiIconId iconId, float size = 14.0f, Color color = {0.0f, 0.0f, 0.0f, 0.0f});
    void tooltip(handle::UiContext& ui, std::string_view text);
    void badge(handle::UiContext& ui, std::string_view text, Color tint, UiIconId iconId = UiIconId::None);

    void beginScrollRegion(handle::UiContext& ui, std::string_view id, const ScrollRegionDesc& desc = {});
    void endScrollRegion(handle::UiContext& ui);

    void beginOverlayPanel(handle::UiContext& ui, std::string_view id, aru::math::Rect rect, const PanelDesc& desc = {});
    void endOverlayPanel(handle::UiContext& ui);
    [[nodiscard]] bool shouldCloseOverlay(handle::UiContext& ui, aru::math::Rect overlayRect, aru::math::Rect anchorRect = {}) noexcept;

    void separatorVertical(handle::UiContext& ui, float height = 20.0f);
    void separatorHorizontal(handle::UiContext& ui);
    void spacer(handle::UiContext& ui, SizeSpec width = SizeSpec::fill(), SizeSpec height = SizeSpec::fixed(1.0f));

    void beginMenuBar(handle::UiContext& ui, std::string_view id = "MenuBar");
    void endMenuBar(handle::UiContext& ui);
    [[nodiscard]] bool beginMenu(handle::UiContext& ui, std::string_view label);
    [[nodiscard]] bool menuItem(handle::UiContext& ui, std::string_view label, std::string_view shortcut = {});
    void menuSeparator(handle::UiContext& ui);
    void endMenu(handle::UiContext& ui);

    bool collapsingHeader(handle::UiContext& ui, std::string_view title, bool& open);
    bool searchBox(handle::UiContext& ui, std::string_view id, std::string_view placeholder, std::string& text, size_t maxLength = 64u);

    [[nodiscard]] ButtonResult button(handle::UiContext& ui, std::string_view text);
    [[nodiscard]] ButtonResult button(handle::UiContext& ui, std::string_view text, const ButtonDesc& desc);
    bool toggle(handle::UiContext& ui, std::string_view text, bool& value);
    bool sliderFloat(handle::UiContext& ui, std::string_view text, float& value, float minVal, float maxVal);
    bool sliderFloatRow(handle::UiContext& ui, std::string_view labelText, float& value, float minVal, float maxVal, std::string_view formattedValue);
    bool splitter(handle::UiContext& ui, std::string_view id, LayoutDirection direction, float& ratio, float minRatio = 0.1f, float maxRatio = 0.9f);
    bool tabBar(handle::UiContext& ui, std::string_view id, std::span<const std::string_view> labels, uint32_t& activeIndex);
    bool segmentedControl(
        handle::UiContext&                ui,
        std::string_view                  id,
        std::span<const std::string_view> labels,
        uint32_t&                         activeIndex,
        std::span<const UiIconId>         icons = {}
    );
    bool dropdown(
        handle::UiContext&                ui,
        std::string_view                  id,
        std::span<const std::string_view> options,
        uint32_t&                         selectedIndex,
        SizeSpec                          width = SizeSpec::fill()
    );

    [[nodiscard]] ViewportSlotResult viewportSlot(
        handle::UiContext& ui,
        std::string_view   id,
        uint64_t           textureHandleId,
        SizeSpec           width  = SizeSpec::fill(),
        SizeSpec           height = SizeSpec::fill()
    );

    [[nodiscard]] PixelCanvasResult pixelCanvas(
        handle::UiContext& ui,
        std::string_view   id,
        uint64_t           textureHandleId,
        uint32_t           gridWidth,
        uint32_t           gridHeight,
        SizeSpec           width  = SizeSpec::fixed(160.0f),
        SizeSpec           height = SizeSpec::fixed(160.0f)
    );

    void beginGraphCanvas(handle::UiContext& ui, std::string_view id, const GraphCanvasDesc& desc = {});
    [[nodiscard]] GraphNodeResult graphNode(
        handle::UiContext& ui,
        std::string_view   id,
        std::string_view   title,
        aru::math::Vec2&   position,
        aru::math::Vec2    size = {180.0f, 80.0f}
    );
    [[nodiscard]] GraphNodeResult graphNode(
        handle::UiContext&   ui,
        std::string_view     id,
        std::string_view     title,
        aru::math::Vec2&     position,
        aru::math::Vec2      size,
        const GraphNodeDesc& desc
    );
    void graphEdge(handle::UiContext& ui, aru::math::Vec2 fromPos, aru::math::Vec2 toPos);
    void endGraphCanvas(handle::UiContext& ui);
}
