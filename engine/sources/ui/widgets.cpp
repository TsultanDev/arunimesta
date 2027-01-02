module;
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

module aru.ui;

import aru.core;
import :Types;
import :Theme;
import :Layout;
import :Context;
import :Widgets;

namespace aru::ui {
    namespace {
        [[nodiscard]] float maxFloat(float a, float b) noexcept {
            return (a > b) ? a : b;
        }

        [[nodiscard]] float minFloat(float a, float b) noexcept {
            return (a < b) ? a : b;
        }

        [[nodiscard]] aru::math::Rect bezierBounds(
            aru::math::Vec2 p0,
            aru::math::Vec2 p1,
            aru::math::Vec2 p2,
            aru::math::Vec2 p3
        ) noexcept {
            const float minX = minFloat(minFloat(p0.x, p1.x), minFloat(p2.x, p3.x));
            const float minY = minFloat(minFloat(p0.y, p1.y), minFloat(p2.y, p3.y));
            const float maxX = maxFloat(maxFloat(p0.x, p1.x), maxFloat(p2.x, p3.x));
            const float maxY = maxFloat(maxFloat(p0.y, p1.y), maxFloat(p2.y, p3.y));
            return {minX, minY, maxX - minX, maxY - minY};
        }
    }

    struct UiContextAccess {
        [[nodiscard]] static UiContext& raw(handle::UiContext& ui) noexcept {
            return ui.ctx;
        }

        [[nodiscard]] static LayoutTree& layout(UiContext& ctx) noexcept {
            return ctx.layoutTree;
        }

        [[nodiscard]] static const aru::windowing::InputState& input(UiContext& ctx) noexcept {
            return ctx.inputState;
        }

        [[nodiscard]] static bool hasMousePosition(const UiContext& ctx) noexcept {
            return ctx.hasCursorPosition;
        }

        [[nodiscard]] static WidgetId& activeId(UiContext& ctx) noexcept {
            return ctx.currentActiveId;
        }

        [[nodiscard]] static WidgetId& focusedId(UiContext& ctx) noexcept {
            return ctx.currentFocusedId;
        }

        [[nodiscard]] static WidgetId& hoveredId(UiContext& ctx) noexcept {
            return ctx.currentHoveredId;
        }

        [[nodiscard]] static bool& textInputActiveThisFrame(UiContext& ctx) noexcept {
            return ctx.textInputActiveThisFrame;
        }

        [[nodiscard]] static bool registerLeftClickAndCheckDouble(UiContext& ctx, WidgetId id) noexcept {
            constexpr float doubleClickWindow = 0.35f;
            if (id.isValid() && ctx.lastLeftClickWidgetId == id && ctx.timeSinceLastLeftClick <= doubleClickWindow) {
                ctx.lastLeftClickWidgetId  = {};
                ctx.timeSinceLastLeftClick = 10.0f;
                return true;
            }
            ctx.lastLeftClickWidgetId  = id;
            ctx.timeSinceLastLeftClick = 0.0f;
            return false;
        }

        [[nodiscard]] static const aru::math::Rect& viewport(UiContext& ctx) noexcept {
            return ctx.currentViewport;
        }

        [[nodiscard]] static std::vector<CachedWidgetRect>& extraRects(UiContext& ctx) noexcept {
            return ctx.extraFrameRects;
        }

        [[nodiscard]] static std::vector<ActiveGraphCanvas>& graphCanvases(UiContext& ctx) noexcept {
            return ctx.activeGraphCanvases;
        }

        [[nodiscard]] static std::vector<DeferredDrawItem>& popupDraws(UiContext& ctx) noexcept {
            return ctx.popupDraws;
        }

        [[nodiscard]] static std::span<const uint32_t> textInputCodepoints(handle::UiContext& ui) noexcept {
            return ui.textInputCodepoints();
        }

        [[nodiscard]] static WidgetId& openMenuId(UiContext& ctx) noexcept {
            return ctx.openMenuId;
        }

        [[nodiscard]] static aru::math::Rect& openMenuRect(UiContext& ctx) noexcept {
            return ctx.openMenuRect;
        }

        [[nodiscard]] static aru::math::Rect& openMenuTriggerRect(UiContext& ctx) noexcept {
            return ctx.openMenuTriggerRect;
        }

        [[nodiscard]] static bool& menuBarActive(UiContext& ctx) noexcept {
            return ctx.menuBarActive;
        }

        [[nodiscard]] static bool& menuInteractedThisFrame(UiContext& ctx) noexcept {
            return ctx.menuInteractedThisFrame;
        }

        [[nodiscard]] static bool& menuOpenedThisFrame(UiContext& ctx) noexcept {
            return ctx.menuOpenedThisFrame;
        }

        [[nodiscard]] static bool& closeMenuAtEndOfFrame(UiContext& ctx) noexcept {
            return ctx.closeMenuAtEndOfFrame;
        }

        [[nodiscard]] static std::optional<ActiveMenuPopup>& activeMenuPopup(UiContext& ctx) noexcept {
            return ctx.activeMenuPopup;
        }

        [[nodiscard]] static bool isZeroColor(Color color) noexcept {
            return color.r == 0.0f && color.g == 0.0f && color.b == 0.0f && color.a == 0.0f;
        }

        [[nodiscard]] static WidgetId& openDropdownId(UiContext& ctx) noexcept {
            return ctx.openDropdownId;
        }

        [[nodiscard]] static aru::math::Rect& openDropdownRect(UiContext& ctx) noexcept {
            return ctx.openDropdownRect;
        }

        [[nodiscard]] static aru::math::Rect& openDropdownTriggerRect(UiContext& ctx) noexcept {
            return ctx.openDropdownTriggerRect;
        }

        [[nodiscard]] static bool& dropdownInteractedThisFrame(UiContext& ctx) noexcept {
            return ctx.dropdownInteractedThisFrame;
        }

        [[nodiscard]] static bool& dropdownOpenedThisFrame(UiContext& ctx) noexcept {
            return ctx.dropdownOpenedThisFrame;
        }

        [[nodiscard]] static bool& closeDropdownAtEndOfFrame(UiContext& ctx) noexcept {
            return ctx.closeDropdownAtEndOfFrame;
        }

        [[nodiscard]] static uint32_t& overlayLayerDepth(UiContext& ctx) noexcept {
            return ctx.overlayLayerDepth;
        }

        [[nodiscard]] static bool& hasOverlayBlocker(UiContext& ctx) noexcept {
            return ctx.hasOverlayBlocker;
        }

        [[nodiscard]] static aru::math::Rect& overlayBlockerRect(UiContext& ctx) noexcept {
            return ctx.overlayBlockerRect;
        }

        [[nodiscard]] static bool prevHasOverlayBlocker(const UiContext& ctx) noexcept {
            return ctx.prevHasOverlayBlocker;
        }

        [[nodiscard]] static const aru::math::Rect& prevOverlayBlockerRect(const UiContext& ctx) noexcept {
            return ctx.prevOverlayBlockerRect;
        }

        [[nodiscard]] static std::string& pendingTooltipText(UiContext& ctx) noexcept {
            return ctx.pendingTooltipText;
        }

        [[nodiscard]] static aru::math::Vec2& pendingTooltipPos(UiContext& ctx) noexcept {
            return ctx.pendingTooltipPos;
        }

        [[nodiscard]] static WidgetId makeId(handle::UiContext& ui, std::string_view label) noexcept {
            return makeWidgetId(label, ui.currentScopeId());
        }

        [[nodiscard]] static aru::math::Vec2 mousePos(handle::UiContext& ui) noexcept {
            const aru::windowing::InputState& in = raw(ui).inputState;
            return {static_cast<float>(in.mouseX()), static_cast<float>(in.mouseY())};
        }

        [[nodiscard]] static const CachedWidgetRect* findCached(handle::UiContext& ui, WidgetId id) noexcept {
            if (!id.isValid()) {
                return nullptr;
            }
            for (const CachedWidgetRect& entry : raw(ui).prevFrameRects) {
                if (entry.id == id) {
                    return &entry;
                }
            }
            return nullptr;
        }

        [[nodiscard]] static bool hitTestWidget(handle::UiContext& ui, WidgetId id, aru::math::Rect& outRect) noexcept {
            const CachedWidgetRect* cached = findCached(ui, id);
            if (cached == nullptr) {
                outRect = {};
                return false;
            }
            outRect = cached->rect;
            if (!hasMousePosition(raw(ui))) {
                return false;
            }
            const aru::math::Vec2 m = mousePos(ui);
            if (raw(ui).openMenuId.isValid() && !raw(ui).menuBarActive &&
                id != raw(ui).openMenuId && raw(ui).openMenuRect.contains(m)) {
                return false;
            }
            if (raw(ui).openDropdownId.isValid() &&
                id != raw(ui).openDropdownId && raw(ui).openDropdownRect.contains(m)) {
                return false;
            }
            if (raw(ui).overlayLayerDepth == 0u &&
                raw(ui).prevHasOverlayBlocker && raw(ui).prevOverlayBlockerRect.contains(m)) {
                return false;
            }
            const aru::math::Rect hitRect = cached->clipRect.intersect(cached->rect);
            const bool            hovered = hitRect.contains(m);
            if (hovered) {
                raw(ui).currentHoveredId = id;
            }
            return hovered;
        }

        static void registerFocusable(handle::UiContext& ui, WidgetId id) noexcept {
            if (id.isValid()) {
                raw(ui).focusablesThisFrame.push_back(id);
            }
        }

        static void appendText(handle::UiContext& ui, std::string_view text, DeferredDrawItem& item) noexcept {
            UiContext& ctx  = raw(ui);
            item.textOffset = static_cast<uint32_t>(ctx.frameTextBuffer.size());
            item.textLength = static_cast<uint32_t>(text.size());
            ctx.frameTextBuffer.append(text);
        }

        static void emitDraw(handle::UiContext& ui, const DeferredDrawItem& item) noexcept {
            UiContext& ctx = raw(ui);
            if (ctx.overlayLayerDepth > 0u) {
                ctx.overlayDraws.push_back(item);
            }
            else {
                ctx.deferredDraws.push_back(item);
            }
        }

        static uint32_t emitOverlayDraw(handle::UiContext& ui, const DeferredDrawItem& item) noexcept {
            std::vector<DeferredDrawItem>& popups = raw(ui).popupDraws;
            const uint32_t                 index  = static_cast<uint32_t>(popups.size());
            popups.push_back(item);
            return index;
        }

        [[nodiscard]] static SplitterState& getSplitterState(handle::UiContext& ui, WidgetId id, float initialRatio) noexcept {
            UiContext& ctx = raw(ui);
            for (SplitterState& state : ctx.splitterStates) {
                if (state.id == id) {
                    return state;
                }
            }
            ctx.splitterStates.push_back({id, initialRatio, true});
            return ctx.splitterStates.back();
        }

        [[nodiscard]] static TabBarState& getTabBarState(handle::UiContext& ui, WidgetId id, uint32_t initialIndex) noexcept {
            UiContext& ctx = raw(ui);
            for (TabBarState& state : ctx.tabBarStates) {
                if (state.id == id) {
                    return state;
                }
            }
            ctx.tabBarStates.push_back({id, initialIndex});
            return ctx.tabBarStates.back();
        }

        [[nodiscard]] static ScrollState& getScrollState(handle::UiContext& ui, WidgetId id) noexcept {
            UiContext& ctx = raw(ui);
            for (ScrollState& state : ctx.scrollStates) {
                if (state.id == id) {
                    return state;
                }
            }
            ctx.scrollStates.push_back({id});
            return ctx.scrollStates.back();
        }

        [[nodiscard]] static GraphCanvasState& getGraphCanvasState(handle::UiContext& ui, WidgetId id, const GraphCanvasDesc& desc) noexcept {
            UiContext& ctx = raw(ui);
            for (GraphCanvasState& state : ctx.graphCanvasStates) {
                if (state.id == id) {
                    return state;
                }
            }
            const float initialZoom = (desc.defaultZoom > aru::math::epsilon) ? desc.defaultZoom : 1.0f;
            GraphCanvasState state{};
            state.id   = id;
            state.pan  = desc.defaultPan;
            state.zoom = initialZoom;
            ctx.graphCanvasStates.push_back(state);
            return ctx.graphCanvasStates.back();
        }

        [[nodiscard]] static GraphCanvasState* findGraphCanvasState(handle::UiContext& ui, WidgetId id) noexcept {
            for (GraphCanvasState& state : raw(ui).graphCanvasStates) {
                if (state.id == id) {
                    return &state;
                }
            }
            return nullptr;
        }
    };

    void beginPanel(handle::UiContext& ui, std::string_view idText, const PanelDesc& desc) {
        UiContext&         ctx   = UiContextAccess::raw(ui);
        const ThemeTokens& theme = ui.theme();
        const WidgetId     id    = UiContextAccess::makeId(ui, idText);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = desc.direction;
        layoutDesc.width         = desc.width;
        layoutDesc.height        = desc.height;
        layoutDesc.padding       = desc.padding;
        layoutDesc.gap           = desc.gap;
        layoutDesc.crossAlign    = desc.crossAlign;
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).beginNode(layoutDesc);
        const float    radius  = desc.sharpCorners ? 0.0f : theme.radiusSm;

        if (desc.drawBackground) {
            Color bgColor = theme.bgPanel;
            switch (desc.surface) {
                case PanelSurface::Elevated:
                    bgColor = theme.bgElevated;
                    break;
                case PanelSurface::TopBar:
                    bgColor = theme.bgTopBar;
                    break;
                case PanelSurface::Canvas:
                    bgColor = theme.bgCanvas;
                    break;
                case PanelSurface::Segmented:
                    bgColor = theme.bgSegmented;
                    break;
                case PanelSurface::Panel:
                default:
                    bgColor = desc.elevated ? theme.bgElevated : theme.bgPanel;
                    break;
            }
            DeferredDrawItem bg{};
            bg.kind            = (radius > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
            bg.layoutNodeIndex = nodeIdx;
            bg.color           = bgColor;
            bg.cornerRadius    = radius;
            UiContextAccess::emitDraw(ui, bg);
        }

        if (desc.drawBorder) {
            DeferredDrawItem border{};
            border.kind            = DrawPrimitiveKind::Border;
            border.layoutNodeIndex = nodeIdx;
            border.color           = theme.borderSubtle;
            border.cornerRadius    = radius;
            border.thickness       = theme.strokeThin;
            UiContextAccess::emitDraw(ui, border);
        }

        ui.pushId(idText);
    }

    void endPanel(handle::UiContext& ui) {
        UiContext& ctx = UiContextAccess::raw(ui);
        ui.popId();
        (void)UiContextAccess::layout(ctx).endNode();
    }

    void panelHeader(handle::UiContext& ui, std::string_view title, UiIconId iconId, std::string_view rightMeta) {
        UiContext&         ctx     = UiContextAccess::raw(ui);
        const ThemeTokens& theme   = ui.theme();
        const WidgetId     id      = UiContextAccess::makeId(ui, title);
        constexpr float    headerH = 28.0f;

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = combineWidgetId(id, 0xA1u);
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = SizeSpec::fill();
        layoutDesc.height        = SizeSpec::fixed(headerH);
        layoutDesc.padding       = aru::math::EdgeInsets::symmetric(theme.space2, 0.0f);
        layoutDesc.gap           = 6.0f;
        layoutDesc.crossAlign    = LayoutAlign::Center;
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).beginNode(layoutDesc);

        DeferredDrawItem bg{};
        bg.kind            = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        bg.layoutNodeIndex = nodeIdx;
        bg.color           = theme.bgPanelHeader;
        bg.cornerRadius    = theme.radiusSm;
        UiContextAccess::emitDraw(ui, bg);

        DeferredDrawItem border{};
        border.kind            = DrawPrimitiveKind::Border;
        border.layoutNodeIndex = nodeIdx;
        border.color           = theme.borderSubtle;
        border.cornerRadius    = theme.radiusSm;
        border.thickness       = theme.strokeThin;
        UiContextAccess::emitDraw(ui, border);

        if (iconId != UiIconId::None) {
            icon(ui, iconId, 14.0f, theme.accentPrimary);
        }
        labelStyled(ui, title, UiFontStyle::Heading, theme.textPrimary);

        if (!rightMeta.empty()) {
            spacer(ui);
            labelStyled(ui, rightMeta, UiFontStyle::MonoSmall, theme.textSecondary);
        }

        (void)UiContextAccess::layout(ctx).endNode();
    }

    void label(handle::UiContext& ui, std::string_view text) {
        UiContext&            ctx      = UiContextAccess::raw(ui);
        const ThemeTokens&    theme    = ui.theme();
        const aru::math::Vec2 textSize = theme.fontUiBody.measureText(text);
        const float           height   = maxFloat(textSize.y, theme.fontUiBody.lineHeight);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = UiContextAccess::makeId(ui, text);
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = SizeSpec::fit();
        layoutDesc.height        = SizeSpec::fixed(height);
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc, {textSize.x, height});

        DeferredDrawItem draw{};
        draw.kind            = DrawPrimitiveKind::TextGlyph;
        draw.layoutNodeIndex = nodeIdx;
        draw.color           = theme.textPrimary;
        UiContextAccess::appendText(ui, text, draw);
        UiContextAccess::emitDraw(ui, draw);
    }

    void labelStyled(handle::UiContext& ui, std::string_view text, UiFontStyle fontStyle, Color color) {
        UiContext&            ctx      = UiContextAccess::raw(ui);
        const ThemeTokens&    theme    = ui.theme();
        const TextMetrics&    metrics  = theme.fontMetrics(fontStyle);
        const aru::math::Vec2 textSize = metrics.measureText(text);
        const float           height   = maxFloat(textSize.y, metrics.lineHeight);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = UiContextAccess::makeId(ui, text);
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = SizeSpec::fit();
        layoutDesc.height        = SizeSpec::fixed(height);
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc, {textSize.x, height});

        DeferredDrawItem draw{};
        draw.kind            = DrawPrimitiveKind::TextGlyph;
        draw.layoutNodeIndex = nodeIdx;
        draw.color           = color;
        draw.fontStyle       = fontStyle;
        UiContextAccess::appendText(ui, text, draw);
        UiContextAccess::emitDraw(ui, draw);
    }

    void icon(handle::UiContext& ui, UiIconId iconId, float size, Color color) {
        UiContext&         ctx   = UiContextAccess::raw(ui);
        const ThemeTokens& theme = ui.theme();
        const float        safeS = maxFloat(size, 1.0f);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = SizeSpec::fixed(safeS);
        layoutDesc.height        = SizeSpec::fixed(safeS);
        layoutDesc.clipsChildren = false;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc, {safeS, safeS});
        if (iconId == UiIconId::None) {
            return;
        }

        DeferredDrawItem iconDraw{};
        iconDraw.kind            = DrawPrimitiveKind::Icon;
        iconDraw.layoutNodeIndex = nodeIdx;
        iconDraw.color           = UiContextAccess::isZeroColor(color) ? theme.textPrimary : color;
        iconDraw.iconId          = iconId;
        iconDraw.thickness       = 1.5f;
        UiContextAccess::emitDraw(ui, iconDraw);
    }

    void tooltip(handle::UiContext& ui, std::string_view text) {
        UiContext& ctx = UiContextAccess::raw(ui);
        if (text.empty() || !UiContextAccess::hasMousePosition(ctx)) {
            return;
        }
        UiContextAccess::pendingTooltipText(ctx).assign(text);
        UiContextAccess::pendingTooltipPos(ctx) = UiContextAccess::mousePos(ui) + aru::math::Vec2{14.0f, 18.0f};
    }

    void badge(handle::UiContext& ui, std::string_view text, Color tint, UiIconId iconId) {
        UiContext&         ctx     = UiContextAccess::raw(ui);
        const ThemeTokens& theme   = ui.theme();
        const TextMetrics& metrics = theme.fontMetrics(UiFontStyle::MonoSmall);
        const float        badgeH  = maxFloat(metrics.lineHeight + 4.0f, 18.0f);

        LayoutNodeDesc rowDesc{};
        rowDesc.direction     = LayoutDirection::Row;
        rowDesc.width         = SizeSpec::fit();
        rowDesc.height        = SizeSpec::fixed(badgeH);
        rowDesc.padding       = aru::math::EdgeInsets::symmetric(6.0f, 2.0f);
        rowDesc.gap           = 4.0f;
        rowDesc.crossAlign    = LayoutAlign::Center;
        rowDesc.clipsChildren = true;

        const uint32_t rowIdx = UiContextAccess::layout(ctx).beginNode(rowDesc);

        DeferredDrawItem bg{};
        bg.kind            = DrawPrimitiveKind::RoundedRect;
        bg.layoutNodeIndex = rowIdx;
        bg.color           = tint.withAlpha(0.18f);
        bg.cornerRadius    = theme.radiusPill;
        UiContextAccess::emitDraw(ui, bg);

        DeferredDrawItem border{};
        border.kind            = DrawPrimitiveKind::Border;
        border.layoutNodeIndex = rowIdx;
        border.color           = tint.withAlpha(0.65f);
        border.cornerRadius    = theme.radiusPill;
        border.thickness       = theme.strokeThin;
        UiContextAccess::emitDraw(ui, border);

        if (iconId != UiIconId::None) {
            constexpr float iconSz = 11.0f;
            LayoutNodeDesc  iconDesc{};
            iconDesc.width         = SizeSpec::fixed(iconSz);
            iconDesc.height        = SizeSpec::fixed(iconSz);
            iconDesc.clipsChildren = false;
            const uint32_t iconIdx = UiContextAccess::layout(ctx).addLeaf(iconDesc, {iconSz, iconSz});

            DeferredDrawItem iconDraw{};
            iconDraw.kind            = DrawPrimitiveKind::Icon;
            iconDraw.layoutNodeIndex = iconIdx;
            iconDraw.clipNodeIndex   = rowIdx;
            iconDraw.color           = tint;
            iconDraw.iconId          = iconId;
            iconDraw.thickness       = 1.4f;
            UiContextAccess::emitDraw(ui, iconDraw);
        }

        const aru::math::Vec2 textSize = metrics.measureText(text);
        LayoutNodeDesc        textDesc{};
        textDesc.width         = SizeSpec::fit();
        textDesc.height        = SizeSpec::fixed(maxFloat(textSize.y, metrics.lineHeight));
        textDesc.clipsChildren = true;
        const uint32_t textIdx = UiContextAccess::layout(ctx).addLeaf(textDesc, textSize);

        DeferredDrawItem textDraw{};
        textDraw.kind            = DrawPrimitiveKind::TextGlyph;
        textDraw.layoutNodeIndex = textIdx;
        textDraw.clipNodeIndex   = rowIdx;
        textDraw.color           = tint;
        textDraw.fontStyle       = UiFontStyle::MonoSmall;
        UiContextAccess::appendText(ui, text, textDraw);
        UiContextAccess::emitDraw(ui, textDraw);

        (void)UiContextAccess::layout(ctx).endNode();
    }

    void beginScrollRegion(handle::UiContext& ui, std::string_view idText, const ScrollRegionDesc& desc) {
        UiContext&                        ctx        = UiContextAccess::raw(ui);
        const aru::windowing::InputState& in         = UiContextAccess::input(ctx);
        const WidgetId                    id         = UiContextAccess::makeId(ui, idText);
        const WidgetId                    thumbId    = combineWidgetId(id, 0x5C80u);
        ScrollState&                      scroll     = UiContextAccess::getScrollState(ui, id);
        constexpr float                   scrollbarW = 6.0f;

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);

        const bool  scrollable = scroll.lastContentHeight > scroll.lastViewportHeight + 1.0f;
        const float maxScroll  = scrollable ? (scroll.lastContentHeight - scroll.lastViewportHeight) : 0.0f;

        if (hovered && in.scrollDeltaY() != 0.0f && scrollable) {
            scroll.scrollY -= in.scrollDeltaY() * 28.0f;
        }

        if (scrollable && cachedRect.width > scrollbarW + 4.0f && cachedRect.height > 8.0f) {
            const aru::math::Rect trackRect{
                cachedRect.right() - scrollbarW - 2.0f,
                cachedRect.y + 2.0f,
                scrollbarW,
                maxFloat(0.0f, cachedRect.height - 4.0f)
            };
            const float ratio     = aru::math::clamp(scroll.lastViewportHeight / scroll.lastContentHeight, 0.05f, 1.0f);
            const float thumbH    = maxFloat(20.0f, trackRect.height * ratio);
            const float travel    = maxFloat(0.0f, trackRect.height - thumbH);
            const float curThumbT = (maxScroll > aru::math::epsilon) ? aru::math::clamp(scroll.scrollY / maxScroll, 0.0f, 1.0f) : 0.0f;
            const aru::math::Rect thumbRect{trackRect.x, trackRect.y + travel * curThumbT, trackRect.width, thumbH};

            const aru::math::Vec2 m = UiContextAccess::mousePos(ui);
            if (UiContextAccess::hasMousePosition(ctx) && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
                if (thumbRect.contains(m)) {
                    scroll.draggingThumb    = true;
                    scroll.dragStartMouseY  = m.y;
                    scroll.dragStartScrollY = scroll.scrollY;
                    UiContextAccess::activeId(ctx) = thumbId;
                }
                else if (trackRect.contains(m) && travel > aru::math::epsilon) {
                    const float targetT     = aru::math::clamp((m.y - trackRect.y - thumbH * 0.5f) / travel, 0.0f, 1.0f);
                    scroll.scrollY          = targetT * maxScroll;
                    scroll.draggingThumb    = true;
                    scroll.dragStartMouseY  = m.y;
                    scroll.dragStartScrollY = scroll.scrollY;
                    UiContextAccess::activeId(ctx) = thumbId;
                }
            }

            if (scroll.draggingThumb) {
                if (in.isMouseButtonDown(aru::windowing::MouseButton::Left) && travel > aru::math::epsilon) {
                    const float deltaY = m.y - scroll.dragStartMouseY;
                    scroll.scrollY     = scroll.dragStartScrollY + (deltaY / travel) * maxScroll;
                }
                else {
                    scroll.draggingThumb = false;
                    if (UiContextAccess::activeId(ctx) == thumbId) {
                        UiContextAccess::activeId(ctx) = {};
                    }
                }
            }
        }
        else if (scroll.draggingThumb) {
            scroll.draggingThumb = false;
            if (UiContextAccess::activeId(ctx) == thumbId) {
                UiContextAccess::activeId(ctx) = {};
            }
        }

        scroll.scrollY       = aru::math::clamp(scroll.scrollY, 0.0f, maxScroll);
        scroll.visualScrollY = ui.animations().animateFloat(
            combineWidgetId(id, 0x5C99u),
            scroll.scrollY,
            ui.theme().springSnappy
        );

        aru::math::EdgeInsets pad = desc.padding;
        if (scrollable) {
            pad.right += scrollbarW + 4.0f;
        }

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = LayoutDirection::Column;
        layoutDesc.width         = desc.width;
        layoutDesc.height        = desc.height;
        layoutDesc.padding       = pad;
        layoutDesc.gap           = desc.gap;
        layoutDesc.crossAlign    = LayoutAlign::Stretch;
        layoutDesc.clipsChildren = true;
        layoutDesc.scrollableY   = true;
        layoutDesc.scrollOffsetY = scroll.visualScrollY;

        (void)UiContextAccess::layout(ctx).beginNode(layoutDesc);
        ui.pushId(idText);
    }

    void endScrollRegion(handle::UiContext& ui) {
        UiContext&         ctx        = UiContextAccess::raw(ui);
        const ThemeTokens& theme      = ui.theme();
        const WidgetId     id         = ui.currentScopeId();
        const WidgetId     thumbId    = combineWidgetId(id, 0x5C80u);
        constexpr float    scrollbarW = 6.0f;

        uint32_t       scrollNodeIdx = aru::base::invalid_index;
        const uint32_t totalNodes    = UiContextAccess::layout(ctx).nodeCount();
        for (uint32_t i = totalNodes; i > 0u; --i) {
            const LayoutNode* candidate = UiContextAccess::layout(ctx).node(i - 1u);
            if (candidate != nullptr && candidate->desc.id == id) {
                scrollNodeIdx = i - 1u;
                break;
            }
        }

        const ScrollState&      scroll = UiContextAccess::getScrollState(ui, id);
        const CachedWidgetRect* cached = UiContextAccess::findCached(ui, id);
        if (cached != nullptr && scroll.lastContentHeight > scroll.lastViewportHeight + 1.0f &&
            cached->rect.width > scrollbarW + 4.0f && cached->rect.height > 8.0f) {
            const float           maxScroll = scroll.lastContentHeight - scroll.lastViewportHeight;
            const aru::math::Rect trackRect{
                cached->rect.right() - scrollbarW - 2.0f,
                cached->rect.y + 2.0f,
                scrollbarW,
                maxFloat(0.0f, cached->rect.height - 4.0f)
            };
            const float ratio     = aru::math::clamp(scroll.lastViewportHeight / scroll.lastContentHeight, 0.05f, 1.0f);
            const float thumbH    = maxFloat(20.0f, trackRect.height * ratio);
            const float travel    = maxFloat(0.0f, trackRect.height - thumbH);
            const float thumbT    = (maxScroll > aru::math::epsilon) ? aru::math::clamp(scroll.scrollY / maxScroll, 0.0f, 1.0f) : 0.0f;
            const aru::math::Rect thumbRect{trackRect.x, trackRect.y + travel * thumbT, trackRect.width, thumbH};
            const bool            thumbHot = scroll.draggingThumb || (UiContextAccess::activeId(ctx) == thumbId) ||
                                             (UiContextAccess::hasMousePosition(ctx) && trackRect.contains(UiContextAccess::mousePos(ui)));

            DeferredDrawItem track{};
            track.kind              = DrawPrimitiveKind::RoundedRect;
            track.clipNodeIndex     = scrollNodeIdx;
            track.useExplicitBounds = true;
            track.explicitBounds    = trackRect;
            track.color             = theme.bgInput.withAlpha(0.55f);
            track.cornerRadius      = theme.radiusPill;
            UiContextAccess::emitDraw(ui, track);

            DeferredDrawItem thumb{};
            thumb.kind              = DrawPrimitiveKind::RoundedRect;
            thumb.clipNodeIndex     = scrollNodeIdx;
            thumb.useExplicitBounds = true;
            thumb.explicitBounds    = thumbRect;
            thumb.color             = thumbHot ? theme.accentPrimary : theme.borderStrong;
            thumb.cornerRadius      = theme.radiusPill;
            UiContextAccess::emitDraw(ui, thumb);
        }

        ui.popId();
        (void)UiContextAccess::layout(ctx).endNode();
    }

    void beginOverlayPanel(handle::UiContext& ui, std::string_view idText, aru::math::Rect rect, const PanelDesc& desc) {
        UiContext&            ctx   = UiContextAccess::raw(ui);
        const ThemeTokens&    theme = ui.theme();
        const WidgetId        id    = UiContextAccess::makeId(ui, idText);
        const aru::math::Rect vp    = UiContextAccess::viewport(ctx);

        const float minX = vp.x + 4.0f;
        const float minY = vp.y + 4.0f;
        const float maxX = maxFloat(minX, vp.right() - rect.width - 4.0f);
        const float maxY = maxFloat(minY, vp.bottom() - rect.height - 4.0f);
        const float appearT = ui.animations().animateAppear(
            combineWidgetId(id, 0xA990u),
            theme.motionFast,
            EasingKind::EaseOutCubic
        );
        const float slideY = (1.0f - appearT) * 10.0f;

        const aru::math::Rect clampedRect{
            aru::math::clamp(rect.x, minX, maxX),
            aru::math::clamp(rect.y, minY, maxY),
            rect.width,
            rect.height
        };
        const aru::math::Rect animatedRect{
            clampedRect.x,
            aru::math::clamp(clampedRect.y + slideY, minY, maxY),
            clampedRect.width,
            clampedRect.height
        };

        ++UiContextAccess::overlayLayerDepth(ctx);
        if (desc.blocksInput) {
            UiContextAccess::hasOverlayBlocker(ctx)  = true;
            UiContextAccess::overlayBlockerRect(ctx) = clampedRect;
        }

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = desc.direction;
        layoutDesc.width         = SizeSpec::fixed(animatedRect.width);
        layoutDesc.height        = SizeSpec::fixed(animatedRect.height);
        layoutDesc.padding       = desc.padding;
        layoutDesc.gap           = desc.gap;
        layoutDesc.crossAlign    = desc.crossAlign;
        layoutDesc.clipsChildren = true;
        layoutDesc.isFloating    = true;
        layoutDesc.floatingRect  = animatedRect;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).beginNode(layoutDesc);

        DeferredDrawItem shadow{};
        shadow.kind            = DrawPrimitiveKind::SoftShadow;
        shadow.layoutNodeIndex = nodeIdx;
        shadow.clipNodeIndex   = 0u;
        shadow.color           = theme.shadowColor.withAlpha(theme.shadowColor.a * appearT);
        shadow.cornerRadius    = theme.radiusMd;
        shadow.p0              = {0.0f, 6.0f};
        shadow.p1              = {16.0f, 0.0f};
        UiContextAccess::emitDraw(ui, shadow);

        if (desc.drawBackground) {
            DeferredDrawItem bg{};
            bg.kind            = (theme.radiusMd > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
            bg.layoutNodeIndex = nodeIdx;
            const Color baseBg = desc.elevated ? theme.bgElevated : theme.bgPanel;
            bg.color           = baseBg.withAlpha(baseBg.a * appearT);
            bg.cornerRadius    = theme.radiusMd;
            UiContextAccess::emitDraw(ui, bg);
        }

        if (desc.drawBorder) {
            DeferredDrawItem border{};
            border.kind            = DrawPrimitiveKind::Border;
            border.layoutNodeIndex = nodeIdx;
            border.color           = theme.borderStrong.withAlpha(theme.borderStrong.a * appearT);
            border.cornerRadius    = theme.radiusMd;
            border.thickness       = theme.strokeThin;
            UiContextAccess::emitDraw(ui, border);
        }

        ui.pushId(idText);
    }

    void endOverlayPanel(handle::UiContext& ui) {
        UiContext& ctx = UiContextAccess::raw(ui);
        ui.popId();
        (void)UiContextAccess::layout(ctx).endNode();
        if (UiContextAccess::overlayLayerDepth(ctx) > 0u) {
            --UiContextAccess::overlayLayerDepth(ctx);
        }
    }

    bool shouldCloseOverlay(handle::UiContext& ui, aru::math::Rect overlayRect, aru::math::Rect anchorRect) noexcept {
        UiContext&                        ctx = UiContextAccess::raw(ui);
        const aru::windowing::InputState& in  = UiContextAccess::input(ctx);
        if (in.isKeyPressed(aru::windowing::KeyCode::Escape)) {
            return true;
        }
        if (in.isMouseButtonPressed(aru::windowing::MouseButton::Left) && UiContextAccess::hasMousePosition(ctx)) {
            const aru::math::Vec2 m          = UiContextAccess::mousePos(ui);
            const bool            inOverlay  = overlayRect.contains(m);
            const bool            inAnchor   = !anchorRect.empty() && anchorRect.contains(m);
            const bool            inDropdown = UiContextAccess::openDropdownId(ctx).isValid() &&
                                               UiContextAccess::openDropdownRect(ctx).contains(m);
            return !inOverlay && !inAnchor && !inDropdown;
        }
        return false;
    }

    void separatorVertical(handle::UiContext& ui, float height) {
        UiContext&         ctx   = UiContextAccess::raw(ui);
        const ThemeTokens& theme = ui.theme();

        LayoutNodeDesc layoutDesc{};
        layoutDesc.direction     = LayoutDirection::Column;
        layoutDesc.width         = SizeSpec::fixed(theme.strokeThin);
        layoutDesc.height        = SizeSpec::fixed(height);
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc, {theme.strokeThin, height});

        DeferredDrawItem line{};
        line.kind            = DrawPrimitiveKind::Rect;
        line.layoutNodeIndex = nodeIdx;
        line.color           = theme.borderSubtle;
        UiContextAccess::emitDraw(ui, line);
    }

    void separatorHorizontal(handle::UiContext& ui) {
        UiContext&         ctx   = UiContextAccess::raw(ui);
        const ThemeTokens& theme = ui.theme();

        LayoutNodeDesc layoutDesc{};
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = SizeSpec::fill();
        layoutDesc.height        = SizeSpec::fixed(theme.strokeThin);
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc, {1.0f, theme.strokeThin});

        DeferredDrawItem line{};
        line.kind            = DrawPrimitiveKind::Rect;
        line.layoutNodeIndex = nodeIdx;
        line.color           = theme.borderSubtle;
        UiContextAccess::emitDraw(ui, line);
    }

    void spacer(handle::UiContext& ui, SizeSpec width, SizeSpec height) {
        UiContext& ctx = UiContextAccess::raw(ui);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = width;
        layoutDesc.height        = height;
        layoutDesc.clipsChildren = false;

        (void)UiContextAccess::layout(ctx).addLeaf(layoutDesc, {0.0f, 0.0f});
    }

    void beginMenuBar(handle::UiContext& ui, std::string_view idText) {
        UiContext&         ctx       = UiContextAccess::raw(ui);
        const ThemeTokens& theme     = ui.theme();
        const WidgetId     id        = UiContextAccess::makeId(ui, idText);
        constexpr float    barHeight = 28.0f;

        UiContextAccess::menuBarActive(ctx) = true;

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = SizeSpec::fill();
        layoutDesc.height        = SizeSpec::fixed(barHeight);
        layoutDesc.padding       = aru::math::EdgeInsets::symmetric(theme.space2, 2.0f);
        layoutDesc.gap           = theme.space1;
        layoutDesc.crossAlign    = LayoutAlign::Center;
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).beginNode(layoutDesc);

        DeferredDrawItem bg{};
        bg.kind            = DrawPrimitiveKind::Rect;
        bg.layoutNodeIndex = nodeIdx;
        bg.color           = theme.bgTopBar;
        UiContextAccess::emitDraw(ui, bg);

        DeferredDrawItem bottomLine{};
        bottomLine.kind            = DrawPrimitiveKind::Rect;
        bottomLine.layoutNodeIndex = nodeIdx;
        bottomLine.boundsInset     = {0.0f, barHeight - theme.strokeThin, 0.0f, 0.0f};
        bottomLine.color           = theme.borderSubtle;
        UiContextAccess::emitDraw(ui, bottomLine);

        ui.pushId(idText);
    }

    void endMenuBar(handle::UiContext& ui) {
        UiContext& ctx = UiContextAccess::raw(ui);
        ui.popId();
        (void)UiContextAccess::layout(ctx).endNode();
        UiContextAccess::menuBarActive(ctx) = false;
    }

    bool beginMenu(handle::UiContext& ui, std::string_view labelText) {
        UiContext&                        ctx      = UiContextAccess::raw(ui);
        const ThemeTokens&                theme    = ui.theme();
        const aru::windowing::InputState& in       = UiContextAccess::input(ctx);
        const WidgetId                    id       = UiContextAccess::makeId(ui, labelText);
        const aru::math::Vec2             textSize = theme.fontUiBody.measureText(labelText);
        constexpr float                   trigH    = 24.0f;
        const aru::math::Vec2             intrinsic{textSize.x + theme.space2 * 2.0f, trigH};

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = SizeSpec::fit();
        layoutDesc.height        = SizeSpec::fixed(trigH);
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc, intrinsic);

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);
        const bool      wasOpen = (UiContextAccess::openMenuId(ctx) == id);

        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            UiContextAccess::menuInteractedThisFrame(ctx) = true;
            if (wasOpen) {
                UiContextAccess::closeMenuAtEndOfFrame(ctx) = true;
            }
            else {
                UiContextAccess::openDropdownId(ctx)          = {};
                UiContextAccess::openDropdownRect(ctx)        = {};
                UiContextAccess::openDropdownTriggerRect(ctx) = {};
                UiContextAccess::openMenuId(ctx)              = id;
                UiContextAccess::openMenuTriggerRect(ctx)     = cachedRect;
                UiContextAccess::menuOpenedThisFrame(ctx)     = true;
                UiContextAccess::closeMenuAtEndOfFrame(ctx)   = false;
            }
        }
        else if (hovered && UiContextAccess::openMenuId(ctx).isValid() && !wasOpen && !UiContextAccess::closeMenuAtEndOfFrame(ctx)) {
            UiContextAccess::openMenuId(ctx)              = id;
            UiContextAccess::openMenuTriggerRect(ctx)     = cachedRect;
            UiContextAccess::menuInteractedThisFrame(ctx) = true;
            UiContextAccess::menuOpenedThisFrame(ctx)     = true;
        }

        const bool isOpen = (UiContextAccess::openMenuId(ctx) == id) && !UiContextAccess::closeMenuAtEndOfFrame(ctx);

        if (isOpen || hovered) {
            DeferredDrawItem bg{};
            bg.kind            = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
            bg.layoutNodeIndex = nodeIdx;
            bg.color           = isOpen ? theme.accentMuted : theme.bgElevated;
            bg.cornerRadius    = theme.radiusSm;
            UiContextAccess::emitDraw(ui, bg);
        }

        if (isOpen) {
            DeferredDrawItem border{};
            border.kind            = DrawPrimitiveKind::Border;
            border.layoutNodeIndex = nodeIdx;
            border.color           = theme.accentPrimary;
            border.cornerRadius    = theme.radiusSm;
            border.thickness       = theme.strokeThin;
            UiContextAccess::emitDraw(ui, border);
        }

        DeferredDrawItem textDraw{};
        textDraw.kind            = DrawPrimitiveKind::TextGlyph;
        textDraw.layoutNodeIndex = nodeIdx;
        textDraw.boundsInset     = aru::math::EdgeInsets::symmetric(theme.space2, theme.space1);
        textDraw.color           = theme.textPrimary;
        UiContextAccess::appendText(ui, labelText, textDraw);
        UiContextAccess::emitDraw(ui, textDraw);

        if (!isOpen) {
            return false;
        }

        const aru::math::Rect triggerRect = (cachedRect.width > 0.0f) ? cachedRect : UiContextAccess::openMenuTriggerRect(ctx);
        if (triggerRect.width <= 0.0f && triggerRect.height <= 0.0f) {
            return false;
        }

        constexpr float        defaultPopupWidth = 220.0f;
        const float            appearT           = ui.animations().animateAppear(combineWidgetId(id, 0xD001u), theme.motionFast, EasingKind::EaseOutCubic);
        const float            slideY            = (1.0f - appearT) * 8.0f;
        const aru::math::Rect& vp                = UiContextAccess::viewport(ctx);
        float                  popupX            = triggerRect.x;
        const float            popupY            = triggerRect.bottom() + 2.0f + slideY;
        if (popupX + defaultPopupWidth > vp.right()) {
            popupX = maxFloat(vp.x, vp.right() - defaultPopupWidth);
        }

        const aru::math::Rect initialPopupRect{popupX, popupY, defaultPopupWidth, theme.space1 * 2.0f};

        DeferredDrawItem popupShadow{};
        popupShadow.kind              = DrawPrimitiveKind::SoftShadow;
        popupShadow.useExplicitBounds = true;
        popupShadow.explicitBounds    = initialPopupRect;
        popupShadow.color             = theme.shadowColor.withAlpha(theme.shadowColor.a * appearT);
        popupShadow.cornerRadius      = theme.radiusSm;
        popupShadow.p0                = {0.0f, 4.0f};
        popupShadow.p1                = {12.0f, 0.0f};
        (void)UiContextAccess::emitOverlayDraw(ui, popupShadow);

        DeferredDrawItem popupBg{};
        popupBg.kind              = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        popupBg.useExplicitBounds = true;
        popupBg.explicitBounds    = initialPopupRect;
        popupBg.color             = theme.bgElevated.withAlpha(theme.bgElevated.a * appearT);
        popupBg.cornerRadius      = theme.radiusSm;
        const uint32_t bgIdx      = UiContextAccess::emitOverlayDraw(ui, popupBg);

        DeferredDrawItem popupBorder{};
        popupBorder.kind              = DrawPrimitiveKind::Border;
        popupBorder.useExplicitBounds = true;
        popupBorder.explicitBounds    = initialPopupRect;
        popupBorder.color             = theme.borderStrong.withAlpha(theme.borderStrong.a * appearT);
        popupBorder.cornerRadius      = theme.radiusSm;
        popupBorder.thickness         = theme.strokeThin;
        const uint32_t borderIdx      = UiContextAccess::emitOverlayDraw(ui, popupBorder);

        ActiveMenuPopup popup{};
        popup.id                                  = id;
        popup.popupRect                           = initialPopupRect;
        popup.cursorY                             = popupY + theme.space1;
        popup.itemIndex                           = 0u;
        popup.itemWidth                           = defaultPopupWidth;
        popup.bgOverlayIndex                      = bgIdx;
        popup.borderOverlayIndex                  = borderIdx;
        popup.appearT                             = appearT;
        UiContextAccess::activeMenuPopup(ctx)     = popup;
        UiContextAccess::openMenuTriggerRect(ctx) = triggerRect;

        return true;
    }

    bool menuItem(handle::UiContext& ui, std::string_view labelText, std::string_view shortcut) {
        UiContext& ctx = UiContextAccess::raw(ui);
        if (!UiContextAccess::activeMenuPopup(ctx).has_value()) {
            return false;
        }

        ActiveMenuPopup&                  popup        = *UiContextAccess::activeMenuPopup(ctx);
        const ThemeTokens&                theme        = ui.theme();
        const aru::windowing::InputState& in           = UiContextAccess::input(ctx);
        const aru::math::Vec2             labelSize    = theme.fontUiBody.measureText(labelText);
        const aru::math::Vec2             shortcutSize = shortcut.empty() ? aru::math::Vec2{} : theme.fontUiBody.measureText(shortcut);
        const float                       neededWidth  = labelSize.x + (shortcut.empty() ? 0.0f : (shortcutSize.x + theme.space4)) + theme.space4 * 2.0f;
        if (neededWidth > popup.itemWidth) {
            popup.itemWidth       = neededWidth;
            popup.popupRect.width = neededWidth;
        }

        constexpr float       rowHeight = 24.0f;
        const aru::math::Rect rowRect{popup.popupRect.x, popup.cursorY, popup.itemWidth, rowHeight};
        popup.cursorY += rowHeight;
        ++popup.itemIndex;

        const bool hovered = UiContextAccess::hasMousePosition(ctx) && rowRect.contains(UiContextAccess::mousePos(ui));
        if (hovered) {
            UiContextAccess::hoveredId(ctx) = combineWidgetId(popup.id, static_cast<uint64_t>(popup.itemIndex));

            DeferredDrawItem highlight{};
            highlight.kind              = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
            highlight.useExplicitBounds = true;
            highlight.explicitBounds    = {rowRect.x + 2.0f, rowRect.y, maxFloat(0.0f, rowRect.width - 4.0f), rowRect.height};
            highlight.color             = theme.accentPrimary.withAlpha(theme.accentPrimary.a * popup.appearT);
            highlight.cornerRadius      = theme.radiusSm;
            (void)UiContextAccess::emitOverlayDraw(ui, highlight);
        }

        DeferredDrawItem labelDraw{};
        labelDraw.kind              = DrawPrimitiveKind::TextGlyph;
        labelDraw.useExplicitBounds = true;
        labelDraw.explicitBounds    = rowRect;
        labelDraw.boundsInset       = {theme.space2, 4.0f, theme.space2, 4.0f};
        const Color baseLabelCol    = hovered ? theme.textOnAccent : theme.textPrimary;
        labelDraw.color             = baseLabelCol.withAlpha(baseLabelCol.a * popup.appearT);
        UiContextAccess::appendText(ui, labelText, labelDraw);
        (void)UiContextAccess::emitOverlayDraw(ui, labelDraw);

        if (!shortcut.empty()) {
            DeferredDrawItem shortcutDraw{};
            shortcutDraw.kind              = DrawPrimitiveKind::TextGlyph;
            shortcutDraw.useExplicitBounds = true;
            shortcutDraw.explicitBounds    = {
                rowRect.right() - theme.space2 - shortcutSize.x,
                rowRect.y + 4.0f,
                shortcutSize.x,
                shortcutSize.y
            };
            const Color baseScCol = hovered ? theme.textOnAccent : theme.textMuted;
            shortcutDraw.color    = baseScCol.withAlpha(baseScCol.a * popup.appearT);
            UiContextAccess::appendText(ui, shortcut, shortcutDraw);
            (void)UiContextAccess::emitOverlayDraw(ui, shortcutDraw);
        }

        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            UiContextAccess::menuInteractedThisFrame(ctx) = true;
            UiContextAccess::closeMenuAtEndOfFrame(ctx)   = true;
            return true;
        }
        return false;
    }

    void menuSeparator(handle::UiContext& ui) {
        UiContext& ctx = UiContextAccess::raw(ui);
        if (!UiContextAccess::activeMenuPopup(ctx).has_value()) {
            return;
        }

        ActiveMenuPopup&   popup     = *UiContextAccess::activeMenuPopup(ctx);
        const ThemeTokens& theme     = ui.theme();
        constexpr float    sepBlockH = 9.0f;

        DeferredDrawItem line{};
        line.kind              = DrawPrimitiveKind::Rect;
        line.useExplicitBounds = true;
        line.explicitBounds    = {
            popup.popupRect.x + theme.space2,
            popup.cursorY + 4.0f,
            maxFloat(0.0f, popup.itemWidth - theme.space2 * 2.0f),
            theme.strokeThin
        };
        line.color = theme.borderSubtle;
        (void)UiContextAccess::emitOverlayDraw(ui, line);

        popup.cursorY += sepBlockH;
    }

    void endMenu(handle::UiContext& ui) {
        UiContext& ctx = UiContextAccess::raw(ui);
        if (!UiContextAccess::activeMenuPopup(ctx).has_value()) {
            return;
        }

        ActiveMenuPopup popup = *UiContextAccess::activeMenuPopup(ctx);
        UiContextAccess::activeMenuPopup(ctx).reset();

        const ThemeTokens& theme = ui.theme();
        popup.popupRect.width    = popup.itemWidth;
        popup.popupRect.height   = (popup.cursorY - popup.popupRect.y) + theme.space1;

        std::vector<DeferredDrawItem>& overlays = UiContextAccess::popupDraws(ctx);
        if (popup.bgOverlayIndex > 0u && popup.bgOverlayIndex <= overlays.size() &&
            overlays[popup.bgOverlayIndex - 1u].kind == DrawPrimitiveKind::SoftShadow) {
            overlays[popup.bgOverlayIndex - 1u].explicitBounds = popup.popupRect;
        }
        if (popup.bgOverlayIndex < overlays.size()) {
            overlays[popup.bgOverlayIndex].explicitBounds = popup.popupRect;
        }
        if (popup.borderOverlayIndex < overlays.size()) {
            overlays[popup.borderOverlayIndex].explicitBounds = popup.popupRect;
        }
        for (size_t i = static_cast<size_t>(popup.borderOverlayIndex) + 1u; i < overlays.size(); ++i) {
            DeferredDrawItem& item = overlays[i];
            if (!item.useExplicitBounds) {
                continue;
            }
            if (item.kind == DrawPrimitiveKind::RoundedRect) {
                item.explicitBounds.width = maxFloat(0.0f, popup.itemWidth - 4.0f);
            }
            else if (item.kind == DrawPrimitiveKind::Rect) {
                if (item.explicitBounds.height <= theme.strokeThin + 0.5f) {
                    item.explicitBounds.width = maxFloat(0.0f, popup.itemWidth - theme.space2 * 2.0f);
                }
                else {
                    item.explicitBounds.width = maxFloat(0.0f, popup.itemWidth - 4.0f);
                }
            }
            else if (item.kind == DrawPrimitiveKind::TextGlyph && item.boundsInset.left == 0.0f) {
                item.explicitBounds.x = popup.popupRect.x + popup.itemWidth - theme.space2 - item.explicitBounds.width;
            }
        }

        UiContextAccess::openMenuRect(ctx) = popup.popupRect;

        const aru::windowing::InputState& in = UiContextAccess::input(ctx);
        if (UiContextAccess::hasMousePosition(ctx) &&
            in.isMouseButtonPressed(aru::windowing::MouseButton::Left) &&
            popup.popupRect.contains(UiContextAccess::mousePos(ui))) {
            UiContextAccess::menuInteractedThisFrame(ctx) = true;
        }
    }

    bool collapsingHeader(handle::UiContext& ui, std::string_view title, bool& open) {
        UiContext&                        ctx       = UiContextAccess::raw(ui);
        const ThemeTokens&                theme     = ui.theme();
        const aru::windowing::InputState& in        = UiContextAccess::input(ctx);
        const WidgetId                    id        = UiContextAccess::makeId(ui, title);
        const TextMetrics&                metrics   = theme.fontMetrics(UiFontStyle::Heading);
        constexpr float                   barHeight = 26.0f;
        constexpr float                   iconSize  = 12.0f;

        UiContextAccess::registerFocusable(ui, id);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = SizeSpec::fill();
        layoutDesc.height        = SizeSpec::fixed(barHeight);
        layoutDesc.padding       = aru::math::EdgeInsets::symmetric(theme.space2, 0.0f);
        layoutDesc.gap           = theme.space1;
        layoutDesc.crossAlign    = LayoutAlign::Center;
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).beginNode(layoutDesc, {80.0f, barHeight});

        LayoutNodeDesc iconDesc{};
        iconDesc.width         = SizeSpec::fixed(iconSize);
        iconDesc.height        = SizeSpec::fixed(iconSize);
        iconDesc.clipsChildren = false;
        const uint32_t iconIdx = UiContextAccess::layout(ctx).addLeaf(iconDesc, {iconSize, iconSize});

        const aru::math::Vec2 titleSize = metrics.measureText(title);
        LayoutNodeDesc        textDesc{};
        textDesc.width         = SizeSpec::fill();
        textDesc.height        = SizeSpec::fixed(maxFloat(titleSize.y, metrics.lineHeight));
        textDesc.clipsChildren = true;
        const uint32_t textIdx = UiContextAccess::layout(ctx).addLeaf(textDesc, titleSize);

        (void)UiContextAccess::layout(ctx).endNode();

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);

        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            UiContextAccess::activeId(ctx)  = id;
            UiContextAccess::focusedId(ctx) = id;
        }

        if (UiContextAccess::activeId(ctx) == id && in.isMouseButtonReleased(aru::windowing::MouseButton::Left)) {
            if (hovered) {
                open = !open;
            }
            UiContextAccess::activeId(ctx) = {};
        }

        const bool focused = (UiContextAccess::focusedId(ctx) == id);
        if (focused && (in.isKeyPressed(aru::windowing::KeyCode::Enter) || in.isKeyPressed(aru::windowing::KeyCode::Space))) {
            open = !open;
        }

        DeferredDrawItem bg{};
        bg.kind            = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        bg.layoutNodeIndex = nodeIdx;
        bg.color           = hovered ? theme.bgElevated : theme.bgPanelHeader;
        bg.cornerRadius    = theme.radiusSm;
        UiContextAccess::emitDraw(ui, bg);

        DeferredDrawItem border{};
        border.kind            = DrawPrimitiveKind::Border;
        border.layoutNodeIndex = nodeIdx;
        border.color           = focused ? theme.borderFocus : (hovered ? theme.borderStrong : theme.borderSubtle);
        border.cornerRadius    = theme.radiusSm;
        border.thickness       = focused ? theme.strokeFocus : theme.strokeThin;
        UiContextAccess::emitDraw(ui, border);

        const float rotT = ui.animations().animateFloat(
            combineWidgetId(id, 0xC4E0u),
            open ? 1.0f : 0.0f,
            theme.springSnappy
        );
        DeferredDrawItem chevron{};
        chevron.kind            = DrawPrimitiveKind::Icon;
        chevron.layoutNodeIndex = iconIdx;
        chevron.clipNodeIndex   = nodeIdx;
        chevron.color           = hovered ? theme.textPrimary : theme.textSecondary;
        if (open && ui.reducedMotion()) {
            chevron.iconId = UiIconId::ChevronDown;
        }
        else {
            chevron.iconId = UiIconId::ChevronRight;
            chevron.p0.x   = rotT * 1.5707963f;
        }
        chevron.thickness       = 1.6f;
        UiContextAccess::emitDraw(ui, chevron);

        DeferredDrawItem textDraw{};
        textDraw.kind            = DrawPrimitiveKind::TextGlyph;
        textDraw.layoutNodeIndex = textIdx;
        textDraw.clipNodeIndex   = nodeIdx;
        textDraw.color           = theme.textPrimary;
        textDraw.fontStyle       = UiFontStyle::Heading;
        UiContextAccess::appendText(ui, title, textDraw);
        UiContextAccess::emitDraw(ui, textDraw);

        return open;
    }

    bool searchBox(handle::UiContext& ui, std::string_view idText, std::string_view placeholder, std::string& text, size_t maxLength) {
        UiContext&                        ctx       = UiContextAccess::raw(ui);
        const ThemeTokens&                theme     = ui.theme();
        const aru::windowing::InputState& in        = UiContextAccess::input(ctx);
        const WidgetId                    id        = UiContextAccess::makeId(ui, idText);
        constexpr float                   boxHeight = 26.0f;
        constexpr float                   iconSize  = 13.0f;

        UiContextAccess::registerFocusable(ui, id);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = SizeSpec::fill();
        layoutDesc.height        = SizeSpec::fixed(boxHeight);
        layoutDesc.padding       = aru::math::EdgeInsets::symmetric(theme.space2, 0.0f);
        layoutDesc.gap           = 6.0f;
        layoutDesc.crossAlign    = LayoutAlign::Center;
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).beginNode(layoutDesc, {120.0f, boxHeight});

        LayoutNodeDesc iconDesc{};
        iconDesc.width         = SizeSpec::fixed(iconSize);
        iconDesc.height        = SizeSpec::fixed(iconSize);
        iconDesc.clipsChildren = false;
        const uint32_t iconIdx = UiContextAccess::layout(ctx).addLeaf(iconDesc, {iconSize, iconSize});

        LayoutNodeDesc textDesc{};
        textDesc.width         = SizeSpec::fill();
        textDesc.height        = SizeSpec::fixed(theme.fontUiBody.lineHeight);
        textDesc.clipsChildren = true;
        const uint32_t textIdx = UiContextAccess::layout(ctx).addLeaf(textDesc, {40.0f, theme.fontUiBody.lineHeight});

        (void)UiContextAccess::layout(ctx).endNode();

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);

        if (in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            if (hovered) {
                UiContextAccess::focusedId(ctx) = id;
            }
            else if (UiContextAccess::focusedId(ctx) == id) {
                UiContextAccess::focusedId(ctx) = {};
            }
        }

        bool changed = false;
        bool focused = (UiContextAccess::focusedId(ctx) == id);

        const bool hasClearBtn = !text.empty() && cachedRect.width > 42.0f;
        const aru::math::Rect clearRect{
            cachedRect.right() - 22.0f,
            cachedRect.y + 2.0f,
            20.0f,
            maxFloat(0.0f, cachedRect.height - 4.0f)
        };
        const bool clearHovered = hasClearBtn && UiContextAccess::hasMousePosition(ctx) &&
                                  clearRect.contains(UiContextAccess::mousePos(ui));
        if (clearHovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            text.clear();
            changed                         = true;
            UiContextAccess::focusedId(ctx) = id;
            focused                         = true;
        }

        if (focused) {
            for (const uint32_t codepoint : UiContextAccess::textInputCodepoints(ui)) {
                if (codepoint >= 0x20u && codepoint <= 0x7Eu && text.size() < maxLength) {
                    text.push_back(static_cast<char>(codepoint));
                    changed = true;
                }
            }
            if (in.isKeyPressed(aru::windowing::KeyCode::Backspace) && !text.empty()) {
                text.pop_back();
                changed = true;
            }
            if (in.isKeyPressed(aru::windowing::KeyCode::Escape)) {
                if (!text.empty()) {
                    text.clear();
                    changed = true;
                }
                else {
                    UiContextAccess::focusedId(ctx) = {};
                    focused                         = false;
                }
            }
            if (focused) {
                UiContextAccess::textInputActiveThisFrame(ctx) = true;
            }
        }

        DeferredDrawItem bg{};
        bg.kind            = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        bg.layoutNodeIndex = nodeIdx;
        bg.color           = theme.bgInput;
        bg.cornerRadius    = theme.radiusSm;
        UiContextAccess::emitDraw(ui, bg);

        DeferredDrawItem border{};
        border.kind            = DrawPrimitiveKind::Border;
        border.layoutNodeIndex = nodeIdx;
        border.color           = focused ? theme.borderFocus : (hovered ? theme.borderStrong : theme.borderSubtle);
        border.cornerRadius    = theme.radiusSm;
        border.thickness       = focused ? theme.strokeFocus : theme.strokeThin;
        UiContextAccess::emitDraw(ui, border);

        DeferredDrawItem searchIcon{};
        searchIcon.kind            = DrawPrimitiveKind::Icon;
        searchIcon.layoutNodeIndex = iconIdx;
        searchIcon.clipNodeIndex   = nodeIdx;
        searchIcon.color           = focused ? theme.accentPrimary : theme.textMuted;
        searchIcon.iconId          = UiIconId::Search;
        searchIcon.thickness       = 1.5f;
        UiContextAccess::emitDraw(ui, searchIcon);

        const bool             showPlaceholder = text.empty();
        const std::string_view display         = showPlaceholder ? placeholder : std::string_view{text};

        DeferredDrawItem textDraw{};
        textDraw.kind            = DrawPrimitiveKind::TextGlyph;
        textDraw.layoutNodeIndex = textIdx;
        textDraw.clipNodeIndex   = nodeIdx;
        textDraw.color           = showPlaceholder ? theme.textMuted : theme.textPrimary;
        UiContextAccess::appendText(ui, display, textDraw);
        UiContextAccess::emitDraw(ui, textDraw);

        if (hasClearBtn) {
            if (clearHovered) {
                DeferredDrawItem clearBg{};
                clearBg.kind              = DrawPrimitiveKind::RoundedRect;
                clearBg.clipNodeIndex     = nodeIdx;
                clearBg.useExplicitBounds = true;
                clearBg.explicitBounds    = clearRect;
                clearBg.color             = theme.bgElevated;
                clearBg.cornerRadius      = theme.radiusSm;
                UiContextAccess::emitDraw(ui, clearBg);
            }
            DeferredDrawItem clearText{};
            clearText.kind              = DrawPrimitiveKind::TextGlyph;
            clearText.clipNodeIndex     = nodeIdx;
            clearText.useExplicitBounds = true;
            clearText.explicitBounds    = clearRect;
            clearText.color             = clearHovered ? theme.textPrimary : theme.textMuted;
            clearText.fontStyle         = UiFontStyle::MonoSmall;
            clearText.textAlign         = TextAlign::Center;
            UiContextAccess::appendText(ui, "x", clearText);
            UiContextAccess::emitDraw(ui, clearText);
        }

        return changed;
    }

    ButtonResult button(handle::UiContext& ui, std::string_view text) {
        return button(ui, text, ButtonDesc{});
    }

    ButtonResult button(handle::UiContext& ui, std::string_view text, const ButtonDesc& desc) {
        UiContext&                        ctx      = UiContextAccess::raw(ui);
        const ThemeTokens&                theme    = ui.theme();
        const aru::windowing::InputState& in       = UiContextAccess::input(ctx);
        const WidgetId                    id       = UiContextAccess::makeId(ui, text);
        const TextMetrics&                metrics  = theme.fontMetrics(desc.fontStyle);
        const bool                        hasIcon  = (desc.icon != UiIconId::None);
        constexpr float                   iconSize = 14.0f;
        const float                       padX     = desc.alignLeft ? theme.space2 : 10.0f;
        const float                       padY     = 4.0f;

        UiContextAccess::registerFocusable(ui, id);

        uint32_t nodeIdx = aru::base::invalid_index;
        uint32_t barIdx  = aru::base::invalid_index;
        uint32_t iconIdx = aru::base::invalid_index;
        uint32_t textIdx = aru::base::invalid_index;

        if (desc.iconOnly) {
            const float btnH = maxFloat(iconSize + theme.space2, 24.0f);
            const float btnW = maxFloat(iconSize + theme.space2 * 1.5f, 26.0f);

            LayoutNodeDesc layoutDesc{};
            layoutDesc.id            = id;
            layoutDesc.direction     = LayoutDirection::Row;
            layoutDesc.width         = desc.width;
            layoutDesc.height        = SizeSpec::fixed(btnH);
            layoutDesc.clipsChildren = true;

            nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc, {btnW, btnH});
        }
        else if (hasIcon) {
            const aru::math::Vec2 textSize = metrics.measureText(text);
            const float           btnH     = maxFloat(maxFloat(textSize.y, metrics.lineHeight), iconSize) + padY * 2.0f;

            LayoutNodeDesc layoutDesc{};
            layoutDesc.id            = id;
            layoutDesc.direction     = LayoutDirection::Row;
            layoutDesc.width         = desc.width;
            layoutDesc.height        = SizeSpec::fixed(btnH);
            layoutDesc.padding       = aru::math::EdgeInsets::symmetric(desc.accentBarLeft ? 4.0f : padX, padY);
            layoutDesc.gap           = 6.0f;
            layoutDesc.crossAlign    = LayoutAlign::Center;
            layoutDesc.clipsChildren = true;

            nodeIdx = UiContextAccess::layout(ctx).beginNode(layoutDesc, {0.0f, btnH});

            if (desc.accentBarLeft) {
                constexpr float barW = 3.0f;
                const float     barH = maxFloat(btnH - 8.0f, 12.0f);
                LayoutNodeDesc  barDesc{};
                barDesc.width         = SizeSpec::fixed(barW);
                barDesc.height        = SizeSpec::fixed(barH);
                barDesc.clipsChildren = false;
                barIdx                = UiContextAccess::layout(ctx).addLeaf(barDesc, {barW, barH});
            }

            LayoutNodeDesc iconDesc{};
            iconDesc.width         = SizeSpec::fixed(iconSize);
            iconDesc.height        = SizeSpec::fixed(iconSize);
            iconDesc.clipsChildren = false;
            iconIdx                = UiContextAccess::layout(ctx).addLeaf(iconDesc, {iconSize, iconSize});

            LayoutNodeDesc textDesc{};
            textDesc.width         = SizeSpec::fit();
            textDesc.height        = SizeSpec::fixed(maxFloat(textSize.y, metrics.lineHeight));
            textDesc.clipsChildren = true;
            textIdx                = UiContextAccess::layout(ctx).addLeaf(textDesc, textSize);

            (void)UiContextAccess::layout(ctx).endNode();
        }
        else {
            const aru::math::Vec2 textSize = metrics.measureText(text);
            const aru::math::Vec2 intrinsic{
                textSize.x + padX * 2.0f,
                maxFloat(textSize.y, metrics.lineHeight) + padY * 2.0f
            };

            LayoutNodeDesc layoutDesc{};
            layoutDesc.id            = id;
            layoutDesc.direction     = LayoutDirection::Row;
            layoutDesc.width         = desc.width;
            layoutDesc.height        = SizeSpec::fixed(intrinsic.y);
            layoutDesc.clipsChildren = true;

            nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc, intrinsic);
        }

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);

        if (hovered && !desc.tooltip.empty()) {
            tooltip(ui, desc.tooltip);
        }

        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            UiContextAccess::activeId(ctx)  = id;
            UiContextAccess::focusedId(ctx) = id;
        }

        bool       clicked = false;
        const bool held    = (UiContextAccess::activeId(ctx) == id) && in.isMouseButtonDown(aru::windowing::MouseButton::Left);

        if (UiContextAccess::activeId(ctx) == id && in.isMouseButtonReleased(aru::windowing::MouseButton::Left)) {
            if (hovered) {
                clicked = true;
            }
            UiContextAccess::activeId(ctx) = {};
        }

        const bool focused     = (UiContextAccess::focusedId(ctx) == id);
        if (focused && (in.isKeyPressed(aru::windowing::KeyCode::Enter) || in.isKeyPressed(aru::windowing::KeyCode::Space))) {
            clicked = true;
        }

        const bool isGhost     = (desc.tone == ButtonTone::Ghost);
        const bool isPrimary   = (desc.tone == ButtonTone::Primary);
        const bool isSecondary = (desc.tone == ButtonTone::Secondary);
        const bool drawBg      = !isGhost || hovered || held || desc.selected;
        const bool drawBorder  = !isGhost || hovered || held || desc.selected || focused;

        if (drawBg) {
            Color bgColor = theme.bgInput;
            if (desc.accentBarLeft) {
                if (held) {
                    bgColor = theme.accentPrimary.withAlpha(0.28f);
                }
                else if (desc.selected) {
                    bgColor = theme.accentPrimary.withAlpha(0.18f);
                }
                else if (hovered) {
                    bgColor = theme.bgElevated;
                }
            }
            else if (held || desc.selected) {
                bgColor = isSecondary ? theme.accentSecondary : theme.accentPrimary;
            }
            else if (isGhost) {
                bgColor = theme.bgElevated;
            }
            else if (isPrimary) {
                bgColor = hovered ? theme.accentHover : theme.accentPrimary;
            }
            else if (isSecondary) {
                bgColor = hovered ? theme.accentSecondary : theme.accentMuted;
            }
            else {
                bgColor = hovered ? theme.bgElevated : theme.bgInput;
            }

            DeferredDrawItem bg{};
            bg.kind            = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
            bg.layoutNodeIndex = nodeIdx;
            bg.color           = ui.animations().animateColor(combineWidgetId(id, 0xB600u), bgColor, theme.springSnappy);
            bg.cornerRadius    = theme.radiusSm;
            UiContextAccess::emitDraw(ui, bg);
        }

        if (drawBorder) {
            Color borderColor = theme.borderSubtle;
            if (desc.accentBarLeft && desc.selected) {
                borderColor = theme.accentPrimary.withAlpha(0.55f);
            }
            else if (desc.selected) {
                borderColor = isSecondary ? theme.accentSecondary : theme.accentHover;
            }
            else if (focused) {
                borderColor = theme.borderFocus;
            }
            else if (hovered) {
                borderColor = theme.borderStrong;
            }

            DeferredDrawItem border{};
            border.kind            = DrawPrimitiveKind::Border;
            border.layoutNodeIndex = nodeIdx;
            border.color           = borderColor;
            border.cornerRadius    = theme.radiusSm;
            border.thickness       = (focused || (desc.selected && !desc.accentBarLeft)) ? theme.strokeFocus : theme.strokeThin;
            UiContextAccess::emitDraw(ui, border);
        }

        Color textColor = theme.textPrimary;
        if (desc.accentBarLeft) {
            if (desc.selected) {
                textColor = theme.textPrimary;
            }
            else if (desc.muted) {
                textColor = theme.textMuted;
            }
            else {
                textColor = hovered ? theme.textPrimary : theme.textSecondary;
            }
        }
        else if (held || desc.selected || (isPrimary && !isGhost)) {
            textColor = theme.textOnAccent;
        }
        else if (desc.muted) {
            textColor = theme.textMuted;
        }

        if (barIdx != aru::base::invalid_index && desc.selected) {
            DeferredDrawItem barDraw{};
            barDraw.kind            = (theme.radiusPill > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
            barDraw.layoutNodeIndex = barIdx;
            barDraw.clipNodeIndex   = nodeIdx;
            barDraw.color           = theme.accentPrimary;
            barDraw.cornerRadius    = theme.radiusPill;
            UiContextAccess::emitDraw(ui, barDraw);
        }

        if (desc.iconOnly) {
            if (hasIcon) {
                DeferredDrawItem iconDraw{};
                iconDraw.kind              = DrawPrimitiveKind::Icon;
                iconDraw.layoutNodeIndex   = nodeIdx;
                iconDraw.clipNodeIndex     = nodeIdx;
                iconDraw.centerAtFractionX = true;
                iconDraw.fractionX         = 0.5f;
                iconDraw.fixedSizeX        = iconSize;
                iconDraw.fixedSizeY        = iconSize;
                iconDraw.color             = textColor;
                iconDraw.iconId            = desc.icon;
                iconDraw.thickness         = 1.5f;
                UiContextAccess::emitDraw(ui, iconDraw);
            }
        }
        else if (hasIcon) {
            DeferredDrawItem iconDraw{};
            iconDraw.kind            = DrawPrimitiveKind::Icon;
            iconDraw.layoutNodeIndex = iconIdx;
            iconDraw.clipNodeIndex   = nodeIdx;
            iconDraw.color           = textColor;
            iconDraw.iconId          = desc.icon;
            iconDraw.thickness       = 1.5f;
            UiContextAccess::emitDraw(ui, iconDraw);

            DeferredDrawItem textDraw{};
            textDraw.kind            = DrawPrimitiveKind::TextGlyph;
            textDraw.layoutNodeIndex = textIdx;
            textDraw.clipNodeIndex   = nodeIdx;
            textDraw.color           = textColor;
            textDraw.fontStyle       = desc.fontStyle;
            UiContextAccess::appendText(ui, text, textDraw);
            UiContextAccess::emitDraw(ui, textDraw);
        }
        else {
            DeferredDrawItem textDraw{};
            textDraw.kind            = DrawPrimitiveKind::TextGlyph;
            textDraw.layoutNodeIndex = nodeIdx;
            textDraw.boundsInset     = aru::math::EdgeInsets::symmetric(padX, 0.0f);
            textDraw.color           = textColor;
            textDraw.fontStyle       = desc.fontStyle;
            textDraw.textAlign       = desc.alignLeft ? TextAlign::Left : TextAlign::Center;
            UiContextAccess::appendText(ui, text, textDraw);
            UiContextAccess::emitDraw(ui, textDraw);
        }

        bool doubleClicked = false;
        if (clicked) {
            doubleClicked = UiContextAccess::registerLeftClickAndCheckDouble(ctx, id);
        }

        return {clicked, hovered, held, cachedRect, doubleClicked};
    }

    ButtonResult colorSwatch(handle::UiContext& ui, std::string_view idText, Color swatchColor, const ColorSwatchDesc& desc) {
        UiContext&                        ctx   = UiContextAccess::raw(ui);
        const ThemeTokens&                theme = ui.theme();
        const aru::windowing::InputState& in    = UiContextAccess::input(ctx);
        const WidgetId                    id    = UiContextAccess::makeId(ui, idText);
        const float                       h     = maxFloat(desc.height, 14.0f);

        UiContextAccess::registerFocusable(ui, id);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = desc.width;
        layoutDesc.height        = SizeSpec::fixed(h);
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc, {24.0f, h});

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);

        if (hovered && !desc.tooltip.empty()) {
            tooltip(ui, desc.tooltip);
        }

        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            UiContextAccess::activeId(ctx)  = id;
            UiContextAccess::focusedId(ctx) = id;
        }

        bool       clicked = false;
        const bool held    = (UiContextAccess::activeId(ctx) == id) && in.isMouseButtonDown(aru::windowing::MouseButton::Left);
        if (UiContextAccess::activeId(ctx) == id && in.isMouseButtonReleased(aru::windowing::MouseButton::Left)) {
            if (hovered) {
                clicked = true;
            }
            UiContextAccess::activeId(ctx) = {};
        }

        const bool focused = (UiContextAccess::focusedId(ctx) == id);
        if (focused && (in.isKeyPressed(aru::windowing::KeyCode::Enter) || in.isKeyPressed(aru::windowing::KeyCode::Space))) {
            clicked = true;
        }

        DeferredDrawItem frame{};
        frame.kind            = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        frame.layoutNodeIndex = nodeIdx;
        frame.color           = theme.bgCanvas;
        frame.cornerRadius    = theme.radiusSm;
        UiContextAccess::emitDraw(ui, frame);

        const float insetPx = desc.selected ? 3.0f : 2.0f;
        const float innerR  = maxFloat(theme.radiusSm - 1.0f, 0.0f);
        DeferredDrawItem fill{};
        fill.kind            = (innerR > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        fill.layoutNodeIndex = nodeIdx;
        fill.boundsInset     = aru::math::EdgeInsets::uniform(insetPx);
        fill.color           = swatchColor;
        fill.cornerRadius    = innerR;
        UiContextAccess::emitDraw(ui, fill);

        DeferredDrawItem border{};
        border.kind            = DrawPrimitiveKind::Border;
        border.layoutNodeIndex = nodeIdx;
        border.color           = (desc.selected || focused) ? theme.borderFocus : (hovered ? theme.borderStrong : theme.borderSubtle);
        border.cornerRadius    = theme.radiusSm;
        border.thickness       = (desc.selected || focused) ? theme.strokeFocus : theme.strokeThin;
        UiContextAccess::emitDraw(ui, border);

        return {clicked, hovered, held, cachedRect};
    }

    bool toggle(handle::UiContext& ui, std::string_view text, bool& value) {
        UiContext&                        ctx      = UiContextAccess::raw(ui);
        const ThemeTokens&                theme    = ui.theme();
        const aru::windowing::InputState& in       = UiContextAccess::input(ctx);
        const WidgetId                    id       = UiContextAccess::makeId(ui, text);
        const aru::math::Vec2             textSize = theme.fontUiBody.measureText(text);
        const float                       boxSize  = theme.fontUiBody.lineHeight;
        const float                       rowH     = maxFloat(textSize.y, boxSize) + theme.space1 * 2.0f;

        UiContextAccess::registerFocusable(ui, id);

        LayoutNodeDesc rowDesc{};
        rowDesc.id            = id;
        rowDesc.direction     = LayoutDirection::Row;
        rowDesc.width         = SizeSpec::fit();
        rowDesc.height        = SizeSpec::fixed(rowH);
        rowDesc.padding       = aru::math::EdgeInsets::symmetric(theme.space1, theme.space1);
        rowDesc.gap           = theme.space2;
        rowDesc.crossAlign    = LayoutAlign::Center;
        rowDesc.clipsChildren = true;

        (void)UiContextAccess::layout(ctx).beginNode(rowDesc);

        LayoutNodeDesc boxDesc{};
        boxDesc.width         = SizeSpec::fixed(boxSize);
        boxDesc.height        = SizeSpec::fixed(boxSize);
        boxDesc.clipsChildren = true;
        const uint32_t boxIdx = UiContextAccess::layout(ctx).addLeaf(boxDesc, {boxSize, boxSize});

        LayoutNodeDesc textDesc{};
        textDesc.width         = SizeSpec::fit();
        textDesc.height        = SizeSpec::fixed(maxFloat(textSize.y, theme.fontUiBody.lineHeight));
        textDesc.clipsChildren = true;
        const uint32_t textIdx = UiContextAccess::layout(ctx).addLeaf(textDesc, textSize);

        (void)UiContextAccess::layout(ctx).endNode();

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);

        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            UiContextAccess::activeId(ctx)  = id;
            UiContextAccess::focusedId(ctx) = id;
        }

        bool changed = false;
        if (UiContextAccess::activeId(ctx) == id && in.isMouseButtonReleased(aru::windowing::MouseButton::Left)) {
            if (hovered) {
                value   = !value;
                changed = true;
            }
            UiContextAccess::activeId(ctx) = {};
        }

        const bool focused = (UiContextAccess::focusedId(ctx) == id);
        if (focused && (in.isKeyPressed(aru::windowing::KeyCode::Enter) || in.isKeyPressed(aru::windowing::KeyCode::Space))) {
            value   = !value;
            changed = true;
        }

        DeferredDrawItem boxBg{};
        boxBg.kind            = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        boxBg.layoutNodeIndex = boxIdx;
        boxBg.color           = value ? theme.accentPrimary : theme.bgInput;
        boxBg.cornerRadius    = theme.radiusSm;
        UiContextAccess::emitDraw(ui, boxBg);

        DeferredDrawItem boxBorder{};
        boxBorder.kind            = DrawPrimitiveKind::Border;
        boxBorder.layoutNodeIndex = boxIdx;
        boxBorder.color           = focused ? theme.borderFocus : (hovered ? theme.borderStrong : theme.borderSubtle);
        boxBorder.cornerRadius    = theme.radiusSm;
        boxBorder.thickness       = focused ? theme.strokeFocus : theme.strokeThin;
        UiContextAccess::emitDraw(ui, boxBorder);

        if (value) {
            DeferredDrawItem checkIcon{};
            checkIcon.kind            = DrawPrimitiveKind::Icon;
            checkIcon.layoutNodeIndex = boxIdx;
            checkIcon.boundsInset     = aru::math::EdgeInsets::uniform(2.0f);
            checkIcon.color           = theme.textOnAccent;
            checkIcon.iconId          = UiIconId::Check;
            checkIcon.thickness       = 1.8f;
            UiContextAccess::emitDraw(ui, checkIcon);
        }

        DeferredDrawItem labelDraw{};
        labelDraw.kind            = DrawPrimitiveKind::TextGlyph;
        labelDraw.layoutNodeIndex = textIdx;
        labelDraw.color           = theme.textPrimary;
        UiContextAccess::appendText(ui, text, labelDraw);
        UiContextAccess::emitDraw(ui, labelDraw);

        return changed;
    }

    bool sliderFloat(handle::UiContext& ui, std::string_view text, float& value, float minVal, float maxVal) {
        UiContext&                        ctx   = UiContextAccess::raw(ui);
        const ThemeTokens&                theme = ui.theme();
        const aru::windowing::InputState& in    = UiContextAccess::input(ctx);
        const WidgetId                    id    = UiContextAccess::makeId(ui, text);
        const float                       rowH  = theme.fontUiBody.lineHeight + theme.space2 * 2.0f;

        UiContextAccess::registerFocusable(ui, id);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = SizeSpec::fill();
        layoutDesc.height        = SizeSpec::fixed(rowH);
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc, {120.0f, rowH});

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);

        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            UiContextAccess::activeId(ctx)  = id;
            UiContextAccess::focusedId(ctx) = id;
        }

        bool        changed = false;
        const float range   = maxVal - minVal;
        if (UiContextAccess::activeId(ctx) == id && in.isMouseButtonDown(aru::windowing::MouseButton::Left)) {
            if (cachedRect.width > aru::math::epsilon && range > 0.0f) {
                const aru::math::Vec2 m      = UiContextAccess::mousePos(ui);
                const float           t      = aru::math::clamp((m.x - cachedRect.x) / cachedRect.width, 0.0f, 1.0f);
                const float           newVal = aru::math::lerp(minVal, maxVal, t);
                if (newVal != value) {
                    value   = newVal;
                    changed = true;
                }
            }
            else if (range <= 0.0f && value != minVal) {
                value   = minVal;
                changed = true;
            }
        }

        if (UiContextAccess::activeId(ctx) == id && in.isMouseButtonReleased(aru::windowing::MouseButton::Left)) {
            UiContextAccess::activeId(ctx) = {};
        }

        const float normalized = (range > 0.0f) ? aru::math::clamp((value - minVal) / range, 0.0f, 1.0f) : 0.0f;
        const bool  focused    = (UiContextAccess::focusedId(ctx) == id);

        DeferredDrawItem track{};
        track.kind            = DrawPrimitiveKind::Rect;
        track.layoutNodeIndex = nodeIdx;
        track.color           = theme.bgInput;
        UiContextAccess::emitDraw(ui, track);

        DeferredDrawItem fill{};
        fill.kind             = DrawPrimitiveKind::Rect;
        fill.layoutNodeIndex  = nodeIdx;
        fill.useFractionWidth = true;
        fill.fractionWidth    = normalized;
        fill.color            = theme.accentPrimary;
        UiContextAccess::emitDraw(ui, fill);

        DeferredDrawItem border{};
        border.kind            = DrawPrimitiveKind::Border;
        border.layoutNodeIndex = nodeIdx;
        border.color           = focused ? theme.borderFocus : (hovered ? theme.borderStrong : theme.borderSubtle);
        border.thickness       = focused ? theme.strokeFocus : theme.strokeThin;
        UiContextAccess::emitDraw(ui, border);

        DeferredDrawItem textDraw{};
        textDraw.kind            = DrawPrimitiveKind::TextGlyph;
        textDraw.layoutNodeIndex = nodeIdx;
        textDraw.boundsInset     = aru::math::EdgeInsets::symmetric(theme.space2, theme.space2);
        textDraw.color           = theme.textPrimary;
        UiContextAccess::appendText(ui, text, textDraw);
        UiContextAccess::emitDraw(ui, textDraw);

        return changed;
    }

    bool sliderFloatRow(
        handle::UiContext& ui,
        std::string_view   labelText,
        float&             value,
        float              minVal,
        float              maxVal,
        std::string_view   formattedValue,
        Color              accentColor
    ) {
        UiContext&                        ctx        = UiContextAccess::raw(ui);
        const ThemeTokens&                theme      = ui.theme();
        const aru::windowing::InputState& in         = UiContextAccess::input(ctx);
        const WidgetId                    rowId      = UiContextAccess::makeId(ui, labelText);
        const WidgetId                    trackId    = combineWidgetId(rowId, 1u);
        const bool                        hasAccent  = !UiContextAccess::isZeroColor(accentColor);
        const Color                       fillColor  = hasAccent ? accentColor : theme.accentPrimary;
        constexpr float                   rowHeight  = 24.0f;
        constexpr float                   labelWidth = 64.0f;
        constexpr float                   readoutW   = 54.0f;
        constexpr float                   readoutH   = 22.0f;
        constexpr float                   thumbSize  = 12.0f;
        constexpr float                   trackPadX  = thumbSize * 0.5f;

        LayoutNodeDesc rowDesc{};
        rowDesc.id            = rowId;
        rowDesc.direction     = LayoutDirection::Row;
        rowDesc.width         = SizeSpec::fill();
        rowDesc.height        = SizeSpec::fixed(rowHeight);
        rowDesc.gap           = 6.0f;
        rowDesc.crossAlign    = LayoutAlign::Center;
        rowDesc.clipsChildren = true;

        const uint32_t rowIdx = UiContextAccess::layout(ctx).beginNode(rowDesc);

        uint32_t axisIdx = aru::base::invalid_index;
        if (hasAccent) {
            constexpr float axisW = 3.0f;
            constexpr float axisH = 14.0f;
            LayoutNodeDesc  axisDesc{};
            axisDesc.width         = SizeSpec::fixed(axisW);
            axisDesc.height        = SizeSpec::fixed(axisH);
            axisDesc.clipsChildren = false;
            axisIdx                = UiContextAccess::layout(ctx).addLeaf(axisDesc, {axisW, axisH});
        }

        LayoutNodeDesc labelDesc{};
        labelDesc.direction     = LayoutDirection::Row;
        labelDesc.width         = SizeSpec::fixed(hasAccent ? (labelWidth - 9.0f) : labelWidth);
        labelDesc.height        = SizeSpec::fixed(rowHeight);
        labelDesc.clipsChildren = true;
        const uint32_t labelIdx = UiContextAccess::layout(ctx).addLeaf(labelDesc, {hasAccent ? (labelWidth - 9.0f) : labelWidth, rowHeight});

        UiContextAccess::registerFocusable(ui, trackId);

        LayoutNodeDesc trackDesc{};
        trackDesc.id            = trackId;
        trackDesc.direction     = LayoutDirection::Row;
        trackDesc.width         = SizeSpec::fill();
        trackDesc.height        = SizeSpec::fixed(rowHeight);
        trackDesc.clipsChildren = false;
        const uint32_t trackIdx = UiContextAccess::layout(ctx).addLeaf(trackDesc, {60.0f, rowHeight});

        LayoutNodeDesc readoutDesc{};
        readoutDesc.direction     = LayoutDirection::Row;
        readoutDesc.width         = SizeSpec::fixed(readoutW);
        readoutDesc.height        = SizeSpec::fixed(readoutH);
        readoutDesc.clipsChildren = true;
        const uint32_t readoutIdx = UiContextAccess::layout(ctx).addLeaf(readoutDesc, {readoutW, readoutH});

        (void)UiContextAccess::layout(ctx).endNode();

        aru::math::Rect cachedTrack{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, trackId, cachedTrack);

        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            UiContextAccess::activeId(ctx)  = trackId;
            UiContextAccess::focusedId(ctx) = trackId;
        }

        bool        changed = false;
        const float range   = maxVal - minVal;
        const bool  active  = (UiContextAccess::activeId(ctx) == trackId);
        if (active && in.isMouseButtonDown(aru::windowing::MouseButton::Left)) {
            if (cachedTrack.width > aru::math::epsilon && range > 0.0f) {
                const float usableW   = cachedTrack.width - thumbSize;
                const float spanW     = (usableW > aru::math::epsilon) ? usableW : cachedTrack.width;
                const bool  shiftDown = in.isKeyDown(aru::windowing::KeyCode::LeftShift) ||
                                        in.isKeyDown(aru::windowing::KeyCode::RightShift);
                float newVal = value;
                if (shiftDown) {
                    const float dx = static_cast<float>(in.mouseDeltaX());
                    newVal         = aru::math::clamp(value + (dx / spanW) * range * 0.15f, minVal, maxVal);
                }
                else {
                    const aru::math::Vec2 m      = UiContextAccess::mousePos(ui);
                    const float           startX = (usableW > aru::math::epsilon) ? (cachedTrack.x + trackPadX) : cachedTrack.x;
                    const float           t      = aru::math::clamp((m.x - startX) / spanW, 0.0f, 1.0f);
                    newVal                       = aru::math::clamp(aru::math::lerp(minVal, maxVal, t), minVal, maxVal);
                }
                if (newVal != value) {
                    value   = newVal;
                    changed = true;
                }
            }
            else if (range <= 0.0f && value != minVal) {
                value   = minVal;
                changed = true;
            }
        }

        if (active && in.isMouseButtonReleased(aru::windowing::MouseButton::Left)) {
            UiContextAccess::activeId(ctx) = {};
        }

        const float normalized = (range > 0.0f) ? aru::math::clamp((value - minVal) / range, 0.0f, 1.0f) : 0.0f;
        const bool  focused    = (UiContextAccess::focusedId(ctx) == trackId);

        if (axisIdx != aru::base::invalid_index) {
            DeferredDrawItem axisBar{};
            axisBar.kind            = (theme.radiusPill > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
            axisBar.layoutNodeIndex = axisIdx;
            axisBar.clipNodeIndex   = rowIdx;
            axisBar.color           = fillColor;
            axisBar.cornerRadius    = theme.radiusPill;
            UiContextAccess::emitDraw(ui, axisBar);
        }

        DeferredDrawItem labelDraw{};
        labelDraw.kind            = DrawPrimitiveKind::TextGlyph;
        labelDraw.layoutNodeIndex = labelIdx;
        labelDraw.boundsInset     = {};
        labelDraw.color           = theme.textSecondary;
        UiContextAccess::appendText(ui, labelText, labelDraw);
        UiContextAccess::emitDraw(ui, labelDraw);

        DeferredDrawItem trackBg{};
        trackBg.kind            = DrawPrimitiveKind::RoundedRect;
        trackBg.layoutNodeIndex = trackIdx;
        trackBg.clipNodeIndex   = rowIdx;
        trackBg.boundsInset     = aru::math::EdgeInsets::symmetric(trackPadX, 9.0f);
        trackBg.color           = theme.bgInput;
        trackBg.cornerRadius    = theme.radiusPill;
        UiContextAccess::emitDraw(ui, trackBg);

        DeferredDrawItem trackFill{};
        trackFill.kind             = DrawPrimitiveKind::RoundedRect;
        trackFill.layoutNodeIndex  = trackIdx;
        trackFill.clipNodeIndex    = rowIdx;
        trackFill.boundsInset      = aru::math::EdgeInsets::symmetric(trackPadX, 9.0f);
        trackFill.useFractionWidth = true;
        trackFill.fractionWidth    = normalized;
        trackFill.color            = fillColor;
        trackFill.cornerRadius     = theme.radiusPill;
        UiContextAccess::emitDraw(ui, trackFill);

        DeferredDrawItem thumb{};
        thumb.kind              = DrawPrimitiveKind::RoundedRect;
        thumb.layoutNodeIndex   = trackIdx;
        thumb.clipNodeIndex     = rowIdx;
        thumb.boundsInset       = aru::math::EdgeInsets::symmetric(trackPadX, 0.0f);
        thumb.centerAtFractionX = true;
        thumb.fractionX         = normalized;
        thumb.fixedSizeX        = thumbSize;
        thumb.fixedSizeY        = thumbSize;
        thumb.color             = (active || hovered || focused) ? theme.accentHover : theme.textPrimary;
        thumb.cornerRadius      = theme.radiusPill;
        UiContextAccess::emitDraw(ui, thumb);

        DeferredDrawItem thumbBorder{};
        thumbBorder.kind              = DrawPrimitiveKind::Border;
        thumbBorder.layoutNodeIndex   = trackIdx;
        thumbBorder.clipNodeIndex     = rowIdx;
        thumbBorder.boundsInset       = aru::math::EdgeInsets::symmetric(trackPadX, 0.0f);
        thumbBorder.centerAtFractionX = true;
        thumbBorder.fractionX         = normalized;
        thumbBorder.fixedSizeX        = thumbSize;
        thumbBorder.fixedSizeY        = thumbSize;
        thumbBorder.color             = (active || hovered || focused) ? theme.borderFocus : theme.bgCanvas;
        thumbBorder.cornerRadius      = theme.radiusPill;
        thumbBorder.thickness         = 1.5f;
        UiContextAccess::emitDraw(ui, thumbBorder);

        DeferredDrawItem readoutBg{};
        readoutBg.kind            = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        readoutBg.layoutNodeIndex = readoutIdx;
        readoutBg.color           = theme.bgInput;
        readoutBg.cornerRadius    = theme.radiusSm;
        UiContextAccess::emitDraw(ui, readoutBg);

        DeferredDrawItem readoutBorder{};
        readoutBorder.kind            = DrawPrimitiveKind::Border;
        readoutBorder.layoutNodeIndex = readoutIdx;
        readoutBorder.color           = focused ? theme.borderFocus : theme.borderSubtle;
        readoutBorder.cornerRadius    = theme.radiusSm;
        readoutBorder.thickness       = theme.strokeThin;
        UiContextAccess::emitDraw(ui, readoutBorder);

        DeferredDrawItem readoutText{};
        readoutText.kind            = DrawPrimitiveKind::TextGlyph;
        readoutText.layoutNodeIndex = readoutIdx;
        readoutText.boundsInset     = aru::math::EdgeInsets::symmetric(theme.space1, 0.0f);
        readoutText.color           = theme.textPrimary;
        readoutText.fontStyle       = UiFontStyle::MonoSmall;
        readoutText.textAlign       = TextAlign::Center;
        UiContextAccess::appendText(ui, formattedValue, readoutText);
        UiContextAccess::emitDraw(ui, readoutText);

        return changed;
    }

    bool splitter(handle::UiContext& ui, std::string_view idText, LayoutDirection direction, float& ratio, float minRatio, float maxRatio) {
        UiContext&                        ctx        = UiContextAccess::raw(ui);
        const ThemeTokens&                theme      = ui.theme();
        const aru::windowing::InputState& in         = UiContextAccess::input(ctx);
        const WidgetId                    id         = UiContextAccess::makeId(ui, idText);
        const float                       barThick   = maxFloat(4.0f, theme.space1 + theme.strokeMedium);
        const float                       safeMin    = aru::math::clamp(minRatio, 0.0f, 1.0f);
        const float                       safeMax    = aru::math::clamp(maxRatio, safeMin, 1.0f);
        SplitterState&                    state      = UiContextAccess::getSplitterState(ui, id, aru::math::clamp(ratio, safeMin, safeMax));

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = direction;
        layoutDesc.width         = (direction == LayoutDirection::Row) ? SizeSpec::fixed(barThick) : SizeSpec::fill();
        layoutDesc.height        = (direction == LayoutDirection::Row) ? SizeSpec::fill() : SizeSpec::fixed(barThick);
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc, {barThick, barThick});

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);

        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            UiContextAccess::activeId(ctx) = id;
        }

        bool changed = false;
        if (UiContextAccess::activeId(ctx) == id && in.isMouseButtonDown(aru::windowing::MouseButton::Left)) {
            aru::math::Rect   parentRect   = UiContextAccess::viewport(ctx);
            const LayoutNode* splitterNode = UiContextAccess::layout(ctx).node(nodeIdx);
            const LayoutNode* parentNode   = (splitterNode != nullptr) ? UiContextAccess::layout(ctx).node(splitterNode->parent) : nullptr;
            if (parentNode != nullptr && parentNode->desc.id.isValid()) {
                if (const CachedWidgetRect* cachedParent = UiContextAccess::findCached(ui, parentNode->desc.id); cachedParent != nullptr) {
                    parentRect = cachedParent->rect;
                }
            }

            const aru::math::Vec2 m    = UiContextAccess::mousePos(ui);
            const float           span = (direction == LayoutDirection::Row) ? parentRect.width : parentRect.height;
            if (span > aru::math::epsilon) {
                const float offset   = (direction == LayoutDirection::Row) ? (m.x - parentRect.x) : (m.y - parentRect.y);
                const float newRatio = aru::math::clamp(offset / span, safeMin, safeMax);
                if (newRatio != state.ratio) {
                    state.ratio = newRatio;
                    changed     = true;
                }
            }
        }

        if (UiContextAccess::activeId(ctx) == id && in.isMouseButtonReleased(aru::windowing::MouseButton::Left)) {
            UiContextAccess::activeId(ctx) = {};
        }

        ratio = aru::math::clamp(state.ratio, safeMin, safeMax);

        const bool isDragging = (UiContextAccess::activeId(ctx) == id);

        DeferredDrawItem track{};
        track.kind            = DrawPrimitiveKind::Rect;
        track.layoutNodeIndex = nodeIdx;
        track.color           = theme.bgCanvas;
        UiContextAccess::emitDraw(ui, track);

        const float insetPx = isDragging ? maxFloat((barThick - 3.0f) * 0.5f, 1.0f)
                                         : (hovered ? maxFloat((barThick - 2.0f) * 0.5f, 1.5f)
                                                    : maxFloat((barThick - 1.0f) * 0.5f, 2.0f));
        DeferredDrawItem line{};
        line.kind            = DrawPrimitiveKind::Rect;
        line.layoutNodeIndex = nodeIdx;
        line.boundsInset     = (direction == LayoutDirection::Row)
            ? aru::math::EdgeInsets::symmetric(insetPx, 0.0f)
            : aru::math::EdgeInsets::symmetric(0.0f, insetPx);
        const Color targetLineColor = isDragging ? theme.accentPrimary
                                                 : (hovered ? theme.borderFocus.withAlpha(0.75f) : theme.borderSubtle);
        line.color = ui.animations().animateColor(combineWidgetId(id, 0x5910u), targetLineColor, theme.springSnappy);
        UiContextAccess::emitDraw(ui, line);

        return changed;
    }

    bool tabBar(handle::UiContext& ui, std::string_view idText, std::span<const std::string_view> labels, uint32_t& activeIndex) {
        UiContext&                        ctx     = UiContextAccess::raw(ui);
        const ThemeTokens&                theme   = ui.theme();
        const aru::windowing::InputState& in      = UiContextAccess::input(ctx);
        const WidgetId                    id      = UiContextAccess::makeId(ui, idText);
        const TextMetrics&                metrics = theme.fontMetrics(UiFontStyle::Heading);
        const float                       barH    = maxFloat(metrics.lineHeight + theme.space1 * 2.0f, 30.0f);

        if (labels.empty()) {
            activeIndex = 0u;
            return false;
        }

        const uint32_t maxIndex = static_cast<uint32_t>(labels.size() - 1u);
        TabBarState&   state    = UiContextAccess::getTabBarState(ui, id, (activeIndex > maxIndex) ? maxIndex : activeIndex);
        if (state.activeIndex > maxIndex) {
            state.activeIndex = maxIndex;
        }

        LayoutNodeDesc barDesc{};
        barDesc.id            = id;
        barDesc.direction     = LayoutDirection::Row;
        barDesc.width         = SizeSpec::fill();
        barDesc.height        = SizeSpec::fixed(barH);
        barDesc.gap           = theme.space1;
        barDesc.clipsChildren = true;

        const uint32_t barIdx = UiContextAccess::layout(ctx).beginNode(barDesc);

        DeferredDrawItem barBg{};
        barBg.kind            = DrawPrimitiveKind::Rect;
        barBg.layoutNodeIndex = barIdx;
        barBg.color           = theme.bgPanel;
        UiContextAccess::emitDraw(ui, barBg);

        DeferredDrawItem barBaseline{};
        barBaseline.kind            = DrawPrimitiveKind::Rect;
        barBaseline.layoutNodeIndex = barIdx;
        barBaseline.boundsInset     = {0.0f, barH - theme.strokeThin, 0.0f, 0.0f};
        barBaseline.color           = theme.borderSubtle;
        UiContextAccess::emitDraw(ui, barBaseline);

        const WidgetId          preActiveTabId   = combineWidgetId(id, static_cast<uint64_t>(state.activeIndex) + 1u);
        const CachedWidgetRect* preActiveCached  = UiContextAccess::findCached(ui, preActiveTabId);
        const bool              useGlidingTabBar = !ui.reducedMotion() && (preActiveCached != nullptr);

        bool changed = false;
        for (uint32_t i = 0u; i < static_cast<uint32_t>(labels.size()); ++i) {
            const std::string_view tabLabel = labels[i];
            const WidgetId         tabId    = combineWidgetId(id, static_cast<uint64_t>(i) + 1u);
            const aru::math::Vec2  textSize = metrics.measureText(tabLabel);
            const aru::math::Vec2  intrinsic{textSize.x + theme.space3 * 2.0f, barH};

            UiContextAccess::registerFocusable(ui, tabId);

            LayoutNodeDesc tabDesc{};
            tabDesc.id            = tabId;
            tabDesc.direction     = LayoutDirection::Row;
            tabDesc.width         = SizeSpec::fit();
            tabDesc.height        = SizeSpec::fixed(barH);
            tabDesc.clipsChildren = true;

            const uint32_t tabIdx = UiContextAccess::layout(ctx).addLeaf(tabDesc, intrinsic);

            aru::math::Rect cachedTab{};
            const bool      hovered = UiContextAccess::hitTestWidget(ui, tabId, cachedTab);

            if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
                UiContextAccess::activeId(ctx)  = tabId;
                UiContextAccess::focusedId(ctx) = tabId;
            }
            if (UiContextAccess::activeId(ctx) == tabId && in.isMouseButtonReleased(aru::windowing::MouseButton::Left)) {
                if (hovered && state.activeIndex != i) {
                    state.activeIndex = i;
                    changed           = true;
                }
                UiContextAccess::activeId(ctx) = {};
            }

            const bool focused = (UiContextAccess::focusedId(ctx) == tabId);
            if (focused && (in.isKeyPressed(aru::windowing::KeyCode::Enter) || in.isKeyPressed(aru::windowing::KeyCode::Space))) {
                if (state.activeIndex != i) {
                    state.activeIndex = i;
                    changed           = true;
                }
            }

            const bool isActive = (state.activeIndex == i);

            if (isActive || hovered) {
                DeferredDrawItem tabBg{};
                tabBg.kind            = DrawPrimitiveKind::Rect;
                tabBg.layoutNodeIndex = tabIdx;
                tabBg.color           = isActive ? theme.bgElevated : theme.bgElevated.withAlpha(0.55f);
                UiContextAccess::emitDraw(ui, tabBg);
            }

            if (isActive && !useGlidingTabBar) {
                DeferredDrawItem indicator{};
                indicator.kind            = DrawPrimitiveKind::Rect;
                indicator.layoutNodeIndex = tabIdx;
                indicator.boundsInset     = {0.0f, barH - 2.0f, 0.0f, 0.0f};
                indicator.color           = theme.accentPrimary;
                UiContextAccess::emitDraw(ui, indicator);
            }

            if (focused) {
                DeferredDrawItem focusBorder{};
                focusBorder.kind            = DrawPrimitiveKind::Border;
                focusBorder.layoutNodeIndex = tabIdx;
                focusBorder.color           = theme.borderFocus;
                focusBorder.thickness       = theme.strokeFocus;
                UiContextAccess::emitDraw(ui, focusBorder);
            }

            DeferredDrawItem tabText{};
            tabText.kind            = DrawPrimitiveKind::TextGlyph;
            tabText.layoutNodeIndex = tabIdx;
            tabText.boundsInset     = aru::math::EdgeInsets::symmetric(theme.space3, 0.0f);
            tabText.color           = isActive ? theme.textPrimary : theme.textSecondary;
            tabText.fontStyle       = UiFontStyle::Heading;
            tabText.textAlign       = TextAlign::Center;
            UiContextAccess::appendText(ui, tabLabel, tabText);
            UiContextAccess::emitDraw(ui, tabText);
        }

        if (useGlidingTabBar) {
            const WidgetId          activeTabId  = combineWidgetId(id, static_cast<uint64_t>(state.activeIndex) + 1u);
            const CachedWidgetRect* activeCached = UiContextAccess::findCached(ui, activeTabId);
            const aru::math::Rect&  srcRect      = (activeCached != nullptr) ? activeCached->rect : preActiveCached->rect;
            const aru::math::Rect   targetLineRect{
                srcRect.x,
                srcRect.bottom() - 2.0f,
                srcRect.width,
                2.0f
            };
            const SharedElementSnapshot snap = ui.animations().animateSharedElement(
                combineWidgetId(id, 0x7AB0u),
                targetLineRect,
                0.0f,
                theme.accentPrimary,
                theme.springSnappy
            );
            if (snap.valid) {
                DeferredDrawItem gliding{};
                gliding.kind              = DrawPrimitiveKind::Rect;
                gliding.clipNodeIndex     = barIdx;
                gliding.useExplicitBounds = true;
                gliding.explicitBounds    = snap.rect;
                gliding.color             = snap.color;
                UiContextAccess::emitDraw(ui, gliding);
            }
        }

        (void)UiContextAccess::layout(ctx).endNode();
        activeIndex = state.activeIndex;
        return changed;
    }

    bool segmentedControl(
        handle::UiContext&                ui,
        std::string_view                  idText,
        std::span<const std::string_view> labels,
        uint32_t&                         activeIndex,
        std::span<const UiIconId>         icons
    ) {
        if (labels.empty()) {
            activeIndex = 0u;
            return false;
        }

        UiContext&                        ctx      = UiContextAccess::raw(ui);
        const ThemeTokens&                theme    = ui.theme();
        const aru::windowing::InputState& in       = UiContextAccess::input(ctx);
        const WidgetId                    id       = UiContextAccess::makeId(ui, idText);
        constexpr float                   barH     = 28.0f;
        constexpr float                   iconSize = 13.0f;
        const uint32_t                    maxIndex = static_cast<uint32_t>(labels.size() - 1u);
        if (activeIndex > maxIndex) {
            activeIndex = maxIndex;
        }

        LayoutNodeDesc barDesc{};
        barDesc.id            = id;
        barDesc.direction     = LayoutDirection::Row;
        barDesc.width         = SizeSpec::fit();
        barDesc.height        = SizeSpec::fixed(barH);
        barDesc.padding       = aru::math::EdgeInsets::uniform(2.0f);
        barDesc.gap           = 2.0f;
        barDesc.crossAlign    = LayoutAlign::Center;
        barDesc.clipsChildren = true;

        const uint32_t barIdx = UiContextAccess::layout(ctx).beginNode(barDesc);

        DeferredDrawItem barBg{};
        barBg.kind            = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        barBg.layoutNodeIndex = barIdx;
        barBg.color           = theme.bgSegmented;
        barBg.cornerRadius    = theme.radiusSm;
        UiContextAccess::emitDraw(ui, barBg);

        DeferredDrawItem barBorder{};
        barBorder.kind            = DrawPrimitiveKind::Border;
        barBorder.layoutNodeIndex = barIdx;
        barBorder.color           = theme.borderSubtle;
        barBorder.cornerRadius    = theme.radiusSm;
        barBorder.thickness       = theme.strokeThin;
        UiContextAccess::emitDraw(ui, barBorder);

        const WidgetId          preActiveSegId   = combineWidgetId(id, static_cast<uint64_t>(activeIndex) + 1u);
        const CachedWidgetRect* preActiveSegRect = UiContextAccess::findCached(ui, preActiveSegId);
        const bool              useGlidingPill   = !ui.reducedMotion() && (preActiveSegRect != nullptr);
        if (useGlidingPill) {
            const SharedElementSnapshot pillSnap = ui.animations().animateSharedElement(
                combineWidgetId(id, 0x5E60u),
                preActiveSegRect->rect,
                theme.radiusSm,
                theme.accentPrimary,
                theme.springSnappy
            );
            if (pillSnap.valid) {
                DeferredDrawItem glidingPill{};
                glidingPill.clipNodeIndex     = barIdx;
                glidingPill.useExplicitBounds = true;
                glidingPill.explicitBounds    = pillSnap.rect;
                glidingPill.cornerRadius      = pillSnap.cornerRadius;
                if (pillSnap.cornerRadius > 0.0f) {
                    glidingPill.kind        = DrawPrimitiveKind::GradientRoundedRect;
                    glidingPill.color       = pillSnap.color;
                    glidingPill.colorBottom = {
                        pillSnap.color.r * 0.80f,
                        pillSnap.color.g * 0.80f,
                        pillSnap.color.b * 0.80f,
                        pillSnap.color.a
                    };
                    glidingPill.p0 = {pillSnap.cornerRadius, pillSnap.cornerRadius};
                    glidingPill.p1 = {pillSnap.cornerRadius, pillSnap.cornerRadius};
                }
                else {
                    glidingPill.kind  = DrawPrimitiveKind::Rect;
                    glidingPill.color = pillSnap.color;
                }
                UiContextAccess::emitDraw(ui, glidingPill);
            }
        }

        ui.pushId(idText);
        bool changed = false;

        for (uint32_t i = 0u; i < static_cast<uint32_t>(labels.size()); ++i) {
            const std::string_view itemLabel = labels[i];
            const UiIconId         itemIcon  = (i < icons.size()) ? icons[i] : UiIconId::None;
            const WidgetId         itemId    = combineWidgetId(id, static_cast<uint64_t>(i) + 1u);
            const aru::math::Vec2  textSize  = theme.fontUiBody.measureText(itemLabel);
            constexpr float        segH      = barH - 4.0f;

            UiContextAccess::registerFocusable(ui, itemId);

            LayoutNodeDesc itemDesc{};
            itemDesc.id            = itemId;
            itemDesc.direction     = LayoutDirection::Row;
            itemDesc.width         = SizeSpec::fit();
            itemDesc.height        = SizeSpec::fixed(segH);
            itemDesc.padding       = aru::math::EdgeInsets::symmetric(theme.space2, 0.0f);
            itemDesc.gap           = 5.0f;
            itemDesc.crossAlign    = LayoutAlign::Center;
            itemDesc.clipsChildren = true;

            const uint32_t itemIdx = UiContextAccess::layout(ctx).beginNode(itemDesc, {0.0f, segH});
            uint32_t       iconIdx = aru::base::invalid_index;
            if (itemIcon != UiIconId::None) {
                LayoutNodeDesc iconDesc{};
                iconDesc.width         = SizeSpec::fixed(iconSize);
                iconDesc.height        = SizeSpec::fixed(iconSize);
                iconDesc.clipsChildren = false;
                iconIdx                = UiContextAccess::layout(ctx).addLeaf(iconDesc, {iconSize, iconSize});
            }

            LayoutNodeDesc textDesc{};
            textDesc.width         = SizeSpec::fit();
            textDesc.height        = SizeSpec::fixed(maxFloat(textSize.y, theme.fontUiBody.lineHeight));
            textDesc.clipsChildren = true;
            const uint32_t textIdx = UiContextAccess::layout(ctx).addLeaf(textDesc, textSize);

            (void)UiContextAccess::layout(ctx).endNode();

            aru::math::Rect cachedItem{};
            const bool      hovered = UiContextAccess::hitTestWidget(ui, itemId, cachedItem);

            if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
                UiContextAccess::activeId(ctx)  = itemId;
                UiContextAccess::focusedId(ctx) = itemId;
            }
            if (UiContextAccess::activeId(ctx) == itemId && in.isMouseButtonReleased(aru::windowing::MouseButton::Left)) {
                if (hovered && activeIndex != i) {
                    activeIndex = i;
                    changed     = true;
                }
                UiContextAccess::activeId(ctx) = {};
            }

            const bool focused = (UiContextAccess::focusedId(ctx) == itemId);
            if (focused && (in.isKeyPressed(aru::windowing::KeyCode::Enter) || in.isKeyPressed(aru::windowing::KeyCode::Space))) {
                if (activeIndex != i) {
                    activeIndex = i;
                    changed     = true;
                }
            }

            const bool isActive = (activeIndex == i);

            if (isActive && !useGlidingPill) {
                DeferredDrawItem activeBg{};
                activeBg.layoutNodeIndex = itemIdx;
                activeBg.clipNodeIndex   = barIdx;
                activeBg.cornerRadius    = theme.radiusSm;
                if (theme.radiusSm > 0.0f) {
                    activeBg.kind        = DrawPrimitiveKind::GradientRoundedRect;
                    activeBg.color       = theme.accentPrimary;
                    activeBg.colorBottom = {
                        theme.accentPrimary.r * 0.80f,
                        theme.accentPrimary.g * 0.80f,
                        theme.accentPrimary.b * 0.80f,
                        theme.accentPrimary.a
                    };
                    activeBg.p0          = {theme.radiusSm, theme.radiusSm};
                    activeBg.p1          = {theme.radiusSm, theme.radiusSm};
                }
                else {
                    activeBg.kind  = DrawPrimitiveKind::Rect;
                    activeBg.color = theme.accentPrimary;
                }
                UiContextAccess::emitDraw(ui, activeBg);
            }
            else if (hovered) {
                DeferredDrawItem hoverBg{};
                hoverBg.kind            = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
                hoverBg.layoutNodeIndex = itemIdx;
                hoverBg.clipNodeIndex   = barIdx;
                hoverBg.color           = theme.bgElevated;
                hoverBg.cornerRadius    = theme.radiusSm;
                UiContextAccess::emitDraw(ui, hoverBg);
            }

            if (focused) {
                DeferredDrawItem focusBorder{};
                focusBorder.kind            = DrawPrimitiveKind::Border;
                focusBorder.layoutNodeIndex = itemIdx;
                focusBorder.clipNodeIndex   = barIdx;
                focusBorder.color           = theme.borderFocus;
                focusBorder.cornerRadius    = theme.radiusSm;
                focusBorder.thickness       = theme.strokeFocus;
                UiContextAccess::emitDraw(ui, focusBorder);
            }

            const Color contentColor = isActive ? theme.textOnAccent : (hovered ? theme.textPrimary : theme.textSecondary);
            if (iconIdx != aru::base::invalid_index) {
                DeferredDrawItem iconDraw{};
                iconDraw.kind            = DrawPrimitiveKind::Icon;
                iconDraw.layoutNodeIndex = iconIdx;
                iconDraw.clipNodeIndex   = itemIdx;
                iconDraw.color           = contentColor;
                iconDraw.iconId          = itemIcon;
                iconDraw.thickness       = 1.5f;
                UiContextAccess::emitDraw(ui, iconDraw);
            }

            DeferredDrawItem textDraw{};
            textDraw.kind            = DrawPrimitiveKind::TextGlyph;
            textDraw.layoutNodeIndex = textIdx;
            textDraw.clipNodeIndex   = itemIdx;
            textDraw.color           = contentColor;
            UiContextAccess::appendText(ui, itemLabel, textDraw);
            UiContextAccess::emitDraw(ui, textDraw);
        }

        ui.popId();
        (void)UiContextAccess::layout(ctx).endNode();
        return changed;
    }

    bool dropdown(
        handle::UiContext&                ui,
        std::string_view                  idText,
        std::span<const std::string_view> options,
        uint32_t&                         selectedIndex,
        SizeSpec                          width
    ) {
        UiContext&                        ctx      = UiContextAccess::raw(ui);
        const ThemeTokens&                theme    = ui.theme();
        const aru::windowing::InputState& in       = UiContextAccess::input(ctx);
        const WidgetId                    id       = UiContextAccess::makeId(ui, idText);
        constexpr float                   trigH    = 26.0f;
        constexpr float                   iconSize = 12.0f;

        if (!options.empty() && selectedIndex >= static_cast<uint32_t>(options.size())) {
            selectedIndex = static_cast<uint32_t>(options.size() - 1u);
        }
        else if (options.empty()) {
            selectedIndex = 0u;
        }

        UiContextAccess::registerFocusable(ui, id);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = width;
        layoutDesc.height        = SizeSpec::fixed(trigH);
        layoutDesc.padding       = aru::math::EdgeInsets::symmetric(theme.space2, 0.0f);
        layoutDesc.gap           = theme.space1;
        layoutDesc.crossAlign    = LayoutAlign::Center;
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).beginNode(layoutDesc, {100.0f, trigH});

        const std::string_view selectedText = options.empty() ? std::string_view{} : options[selectedIndex];
        LayoutNodeDesc         textDesc{};
        textDesc.width         = SizeSpec::fill();
        textDesc.height        = SizeSpec::fixed(theme.fontUiBody.lineHeight);
        textDesc.clipsChildren = true;
        const uint32_t textIdx = UiContextAccess::layout(ctx).addLeaf(textDesc, {40.0f, theme.fontUiBody.lineHeight});

        LayoutNodeDesc iconDesc{};
        iconDesc.width         = SizeSpec::fixed(iconSize);
        iconDesc.height        = SizeSpec::fixed(iconSize);
        iconDesc.clipsChildren = false;
        const uint32_t iconIdx = UiContextAccess::layout(ctx).addLeaf(iconDesc, {iconSize, iconSize});

        (void)UiContextAccess::layout(ctx).endNode();

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);
        const bool      wasOpen = (UiContextAccess::openDropdownId(ctx) == id);

        if (hovered && !options.empty() && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            UiContextAccess::focusedId(ctx)                   = id;
            UiContextAccess::dropdownInteractedThisFrame(ctx) = true;
            if (wasOpen) {
                UiContextAccess::closeDropdownAtEndOfFrame(ctx) = true;
            }
            else {
                UiContextAccess::openMenuId(ctx)                = {};
                UiContextAccess::openMenuRect(ctx)              = {};
                UiContextAccess::openMenuTriggerRect(ctx)       = {};
                UiContextAccess::openDropdownId(ctx)            = id;
                UiContextAccess::openDropdownTriggerRect(ctx)   = cachedRect;
                UiContextAccess::dropdownOpenedThisFrame(ctx)   = true;
                UiContextAccess::closeDropdownAtEndOfFrame(ctx) = false;
            }
        }

        const bool focused = (UiContextAccess::focusedId(ctx) == id);
        if (focused && !options.empty() && (in.isKeyPressed(aru::windowing::KeyCode::Enter) || in.isKeyPressed(aru::windowing::KeyCode::Space))) {
            UiContextAccess::dropdownInteractedThisFrame(ctx) = true;
            if (wasOpen) {
                UiContextAccess::closeDropdownAtEndOfFrame(ctx) = true;
            }
            else {
                UiContextAccess::openMenuId(ctx)                = {};
                UiContextAccess::openMenuRect(ctx)              = {};
                UiContextAccess::openMenuTriggerRect(ctx)       = {};
                UiContextAccess::openDropdownId(ctx)            = id;
                UiContextAccess::openDropdownTriggerRect(ctx)   = cachedRect;
                UiContextAccess::dropdownOpenedThisFrame(ctx)   = true;
                UiContextAccess::closeDropdownAtEndOfFrame(ctx) = false;
            }
        }

        const bool isOpen = (UiContextAccess::openDropdownId(ctx) == id) && !UiContextAccess::closeDropdownAtEndOfFrame(ctx);

        DeferredDrawItem bg{};
        bg.kind            = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        bg.layoutNodeIndex = nodeIdx;
        bg.color           = (isOpen || hovered) ? theme.bgElevated : theme.bgInput;
        bg.cornerRadius    = theme.radiusSm;
        UiContextAccess::emitDraw(ui, bg);

        DeferredDrawItem border{};
        border.kind            = DrawPrimitiveKind::Border;
        border.layoutNodeIndex = nodeIdx;
        border.color           = (isOpen || focused) ? theme.borderFocus : (hovered ? theme.borderStrong : theme.borderSubtle);
        border.cornerRadius    = theme.radiusSm;
        border.thickness       = (isOpen || focused) ? theme.strokeFocus : theme.strokeThin;
        UiContextAccess::emitDraw(ui, border);

        if (!selectedText.empty()) {
            DeferredDrawItem textDraw{};
            textDraw.kind            = DrawPrimitiveKind::TextGlyph;
            textDraw.layoutNodeIndex = textIdx;
            textDraw.clipNodeIndex   = nodeIdx;
            textDraw.color           = theme.textPrimary;
            UiContextAccess::appendText(ui, selectedText, textDraw);
            UiContextAccess::emitDraw(ui, textDraw);
        }

        DeferredDrawItem chevron{};
        chevron.kind            = DrawPrimitiveKind::Icon;
        chevron.layoutNodeIndex = iconIdx;
        chevron.clipNodeIndex   = nodeIdx;
        chevron.color           = isOpen ? theme.accentPrimary : theme.textSecondary;
        chevron.iconId          = UiIconId::ChevronDown;
        chevron.thickness       = 1.5f;
        UiContextAccess::emitDraw(ui, chevron);

        if (!isOpen || options.empty()) {
            return false;
        }

        const aru::math::Rect triggerRect = (cachedRect.width > 0.0f) ? cachedRect : UiContextAccess::openDropdownTriggerRect(ctx);
        if (triggerRect.width <= 0.0f && triggerRect.height <= 0.0f) {
            return false;
        }

        constexpr float rowHeight = 24.0f;
        float           popupW    = triggerRect.width;
        for (const std::string_view option : options) {
            const float needed = theme.fontUiBody.measureText(option).x + theme.space4 * 2.0f;
            popupW             = maxFloat(popupW, needed);
        }
        const float            popupH = static_cast<float>(options.size()) * rowHeight + theme.space1 * 2.0f;
        const aru::math::Rect& vp     = UiContextAccess::viewport(ctx);
        float                  popupX = triggerRect.x;
        float                  popupY = triggerRect.bottom() + 2.0f;
        if (popupX + popupW > vp.right()) {
            popupX = maxFloat(vp.x, vp.right() - popupW);
        }
        if (popupY + popupH > vp.bottom() && triggerRect.y - popupH - 2.0f >= vp.y) {
            popupY = triggerRect.y - popupH - 2.0f;
        }

        const float appearT = ui.animations().animateAppear(
            combineWidgetId(id, 0xD001u),
            theme.motionFast,
            EasingKind::EaseOutCubic
        );
        const float slideY = (1.0f - appearT) * 8.0f;

        const aru::math::Rect popupRect{popupX, popupY + slideY, popupW, popupH};
        UiContextAccess::openDropdownRect(ctx)        = popupRect;
        UiContextAccess::openDropdownTriggerRect(ctx) = triggerRect;

        DeferredDrawItem popupShadow{};
        popupShadow.kind              = DrawPrimitiveKind::SoftShadow;
        popupShadow.useExplicitBounds = true;
        popupShadow.explicitBounds    = popupRect;
        popupShadow.color             = theme.shadowColor.withAlpha(theme.shadowColor.a * appearT);
        popupShadow.cornerRadius      = theme.radiusSm;
        popupShadow.p0                = {0.0f, 4.0f};
        popupShadow.p1                = {12.0f, 0.0f};
        (void)UiContextAccess::emitOverlayDraw(ui, popupShadow);

        DeferredDrawItem popupBg{};
        popupBg.kind              = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        popupBg.useExplicitBounds = true;
        popupBg.explicitBounds    = popupRect;
        popupBg.color             = theme.bgElevated.withAlpha(theme.bgElevated.a * appearT);
        popupBg.cornerRadius      = theme.radiusSm;
        (void)UiContextAccess::emitOverlayDraw(ui, popupBg);

        DeferredDrawItem popupBorder{};
        popupBorder.kind              = DrawPrimitiveKind::Border;
        popupBorder.useExplicitBounds = true;
        popupBorder.explicitBounds    = popupRect;
        popupBorder.color             = theme.borderStrong.withAlpha(theme.borderStrong.a * appearT);
        popupBorder.cornerRadius      = theme.radiusSm;
        popupBorder.thickness         = theme.strokeThin;
        (void)UiContextAccess::emitOverlayDraw(ui, popupBorder);

        bool                  changed   = false;
        const bool            hasMouse  = UiContextAccess::hasMousePosition(ctx);
        const aru::math::Vec2 m         = UiContextAccess::mousePos(ui);
        const bool            leftPress = in.isMouseButtonPressed(aru::windowing::MouseButton::Left);

        if (hasMouse && leftPress && popupRect.contains(m)) {
            UiContextAccess::dropdownInteractedThisFrame(ctx) = true;
        }

        for (uint32_t i = 0u; i < static_cast<uint32_t>(options.size()); ++i) {
            const aru::math::Rect rowRect{popupX, popupRect.y + theme.space1 + static_cast<float>(i) * rowHeight, popupW, rowHeight};
            const bool            rowHovered  = hasMouse && rowRect.contains(m);
            const bool            rowSelected = (i == selectedIndex);

            if (rowHovered) {
                UiContextAccess::hoveredId(ctx) = combineWidgetId(id, static_cast<uint64_t>(i) + 100u);
            }

            if (rowHovered || rowSelected) {
                DeferredDrawItem rowBg{};
                rowBg.kind              = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
                rowBg.useExplicitBounds = true;
                rowBg.explicitBounds    = {rowRect.x + 2.0f, rowRect.y, maxFloat(0.0f, rowRect.width - 4.0f), rowRect.height};
                const Color baseRowCol  = rowHovered ? theme.accentPrimary : theme.accentMuted;
                rowBg.color             = baseRowCol.withAlpha(baseRowCol.a * appearT);
                rowBg.cornerRadius      = theme.radiusSm;
                (void)UiContextAccess::emitOverlayDraw(ui, rowBg);
            }

            DeferredDrawItem optText{};
            optText.kind              = DrawPrimitiveKind::TextGlyph;
            optText.useExplicitBounds = true;
            optText.explicitBounds    = rowRect;
            optText.boundsInset       = {theme.space2, 4.0f, theme.space2, 4.0f};
            const Color baseOptCol    = rowHovered ? theme.textOnAccent : theme.textPrimary;
            optText.color             = baseOptCol.withAlpha(baseOptCol.a * appearT);
            UiContextAccess::appendText(ui, options[i], optText);
            (void)UiContextAccess::emitOverlayDraw(ui, optText);

            if (rowHovered && leftPress) {
                if (selectedIndex != i) {
                    selectedIndex = i;
                    changed       = true;
                }
                UiContextAccess::dropdownInteractedThisFrame(ctx) = true;
                UiContextAccess::closeDropdownAtEndOfFrame(ctx)   = true;
            }
        }

        return changed;
    }

    ViewportSlotResult viewportSlot(
        handle::UiContext& ui,
        std::string_view   idText,
        uint64_t           textureHandleId,
        SizeSpec           width,
        SizeSpec           height
    ) {
        UiContext&                        ctx   = UiContextAccess::raw(ui);
        const ThemeTokens&                theme = ui.theme();
        const aru::windowing::InputState& in    = UiContextAccess::input(ctx);
        const WidgetId                    id    = UiContextAccess::makeId(ui, idText);

        UiContextAccess::registerFocusable(ui, id);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = LayoutDirection::Column;
        layoutDesc.width         = width;
        layoutDesc.height        = height;
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc);

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);

        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            UiContextAccess::focusedId(ctx) = id;
        }

        const bool focused = (UiContextAccess::focusedId(ctx) == id);

        DeferredDrawItem draw{};
        draw.kind             = DrawPrimitiveKind::ViewportTexture;
        draw.layoutNodeIndex  = nodeIdx;
        draw.color            = {1.0f, 1.0f, 1.0f, 1.0f};
        draw.resourceHandleId = textureHandleId;
        UiContextAccess::emitDraw(ui, draw);

        if (focused) {
            DeferredDrawItem border{};
            border.kind            = DrawPrimitiveKind::Border;
            border.layoutNodeIndex = nodeIdx;
            border.color           = theme.borderFocus;
            border.thickness       = theme.strokeFocus;
            UiContextAccess::emitDraw(ui, border);
        }

        const aru::math::Vec2 m          = UiContextAccess::mousePos(ui);
        const aru::math::Vec2 localMouse = m - cachedRect.position();
        return {cachedRect, hovered, focused, localMouse};
    }

    PixelCanvasResult pixelCanvas(
        handle::UiContext& ui,
        std::string_view   idText,
        uint64_t           textureHandleId,
        uint32_t           gridWidth,
        uint32_t           gridHeight,
        SizeSpec           width,
        SizeSpec           height
    ) {
        UiContext&                        ctx   = UiContextAccess::raw(ui);
        const ThemeTokens&                theme = ui.theme();
        const aru::windowing::InputState& in    = UiContextAccess::input(ctx);
        const WidgetId                    id    = UiContextAccess::makeId(ui, idText);

        UiContextAccess::registerFocusable(ui, id);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = LayoutDirection::Column;
        layoutDesc.width         = width;
        layoutDesc.height        = height;
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc);

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);

        bool pressed = false;
        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            UiContextAccess::activeId(ctx)  = id;
            UiContextAccess::focusedId(ctx) = id;
            pressed                         = true;
        }

        const bool isActive = (UiContextAccess::activeId(ctx) == id);
        const bool held     = isActive && in.isMouseButtonDown(aru::windowing::MouseButton::Left);
        bool       released = false;

        if (isActive && in.isMouseButtonReleased(aru::windowing::MouseButton::Left)) {
            released                       = true;
            UiContextAccess::activeId(ctx) = {};
        }

        const WidgetId rightActiveId = combineWidgetId(id, 0x524Du);
        bool           rightPressed  = false;
        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Right)) {
            UiContextAccess::activeId(ctx)  = rightActiveId;
            UiContextAccess::focusedId(ctx) = id;
            rightPressed                    = true;
        }

        const bool isRightActive = (UiContextAccess::activeId(ctx) == rightActiveId);
        const bool rightHeld     = isRightActive && in.isMouseButtonDown(aru::windowing::MouseButton::Right);
        bool       rightReleased = false;
        if (isRightActive && in.isMouseButtonReleased(aru::windowing::MouseButton::Right)) {
            rightReleased                  = true;
            UiContextAccess::activeId(ctx) = {};
        }

        const bool focused      = (UiContextAccess::focusedId(ctx) == id);
        const bool hasValidGrid = cachedRect.width > 0.0f && cachedRect.height > 0.0f && gridWidth > 0u && gridHeight > 0u;
        const bool pixelValid   = hasValidGrid && UiContextAccess::hasMousePosition(ctx) &&
                                  (hovered || pressed || held || released || rightPressed || rightHeld || rightReleased);

        uint32_t pixelX = 0u;
        uint32_t pixelY = 0u;
        if (pixelValid) {
            const aru::math::Vec2 m     = UiContextAccess::mousePos(ui);
            const float           normX = (m.x - cachedRect.x) / cachedRect.width;
            const float           normY = (m.y - cachedRect.y) / cachedRect.height;

            const auto clampIndex = [](float norm, uint32_t gridSize) noexcept -> uint32_t {
                if (!std::isfinite(norm)) {
                    return 0u;
                }
                const float scaled = std::floor(norm * static_cast<float>(gridSize));
                if (scaled <= 0.0f) {
                    return 0u;
                }
                const uint32_t maxIdx = gridSize - 1u;
                if (scaled >= static_cast<float>(maxIdx)) {
                    return maxIdx;
                }
                return static_cast<uint32_t>(scaled);
            };

            pixelX = clampIndex(normX, gridWidth);
            pixelY = clampIndex(normY, gridHeight);
        }

        DeferredDrawItem bg{};
        bg.kind            = DrawPrimitiveKind::DotGrid;
        bg.layoutNodeIndex = nodeIdx;
        bg.color           = theme.bgCanvas;
        bg.p0              = {0.0f, 0.0f};
        bg.p1              = {8.0f, 0.0f};
        bg.p2              = {theme.bgElevated.r, theme.bgElevated.g};
        bg.p3              = {theme.bgElevated.b, 1.0f};
        UiContextAccess::emitDraw(ui, bg);

        if (textureHandleId != 0u) {
            DeferredDrawItem tex{};
            tex.kind             = DrawPrimitiveKind::ViewportTexture;
            tex.layoutNodeIndex  = nodeIdx;
            tex.color            = {1.0f, 1.0f, 1.0f, 1.0f};
            tex.p0               = {0.0f, 0.0f};
            tex.p1               = {1.0f, 1.0f};
            tex.resourceHandleId = textureHandleId;
            UiContextAccess::emitDraw(ui, tex);
        }

        DeferredDrawItem border{};
        border.kind            = DrawPrimitiveKind::Border;
        border.layoutNodeIndex = nodeIdx;
        border.color           = focused ? theme.borderFocus : (hovered ? theme.borderStrong : theme.borderSubtle);
        border.thickness       = focused ? theme.strokeFocus : theme.strokeThin;
        UiContextAccess::emitDraw(ui, border);

        if (hovered && pixelValid) {
            const float cellW = cachedRect.width / static_cast<float>(gridWidth);
            const float cellH = cachedRect.height / static_cast<float>(gridHeight);

            DeferredDrawItem hoverBorder{};
            hoverBorder.kind              = DrawPrimitiveKind::Border;
            hoverBorder.layoutNodeIndex   = nodeIdx;
            hoverBorder.clipNodeIndex     = nodeIdx;
            hoverBorder.useExplicitBounds = true;
            hoverBorder.explicitBounds    = {
                cachedRect.x + static_cast<float>(pixelX) * cellW,
                cachedRect.y + static_cast<float>(pixelY) * cellH,
                cellW,
                cellH
            };
            hoverBorder.color             = theme.accentHover;
            hoverBorder.thickness         = theme.strokeThin;
            UiContextAccess::emitDraw(ui, hoverBorder);
        }

        return {cachedRect, hovered, pressed, held, released, pixelX, pixelY, pixelValid, rightPressed, rightHeld, rightReleased};
    }

    void beginGraphCanvas(handle::UiContext& ui, std::string_view idText, const GraphCanvasDesc& desc) {
        UiContext&                        ctx   = UiContextAccess::raw(ui);
        const ThemeTokens&                theme = ui.theme();
        const aru::windowing::InputState& in    = UiContextAccess::input(ctx);
        const WidgetId                    id    = UiContextAccess::makeId(ui, idText);

        GraphCanvasState& state = UiContextAccess::getGraphCanvasState(ui, id, desc);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = LayoutDirection::Column;
        layoutDesc.width         = desc.width;
        layoutDesc.height        = desc.height;
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).beginNode(layoutDesc);

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);
        const aru::math::Vec2 origin = (cachedRect.width > 0.0f || cachedRect.height > 0.0f)
            ? cachedRect.position()
            : UiContextAccess::viewport(ctx).position();

        const aru::math::Vec2 m = UiContextAccess::mousePos(ui);
        if (ui.deltaSeconds() > 0.0f) {
            state.timeSinceLastEmptyClick = minFloat(10.0f, state.timeSinceLastEmptyClick + ui.deltaSeconds());
        }
        if (hovered && in.scrollDeltaY() != 0.0f) {
            state.zoom = aru::math::clamp(state.zoom + in.scrollDeltaY() * 0.1f, 0.25f, 4.0f);
        }

        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Middle)) {
            state.panning        = true;
            state.panStartMouse  = m;
            state.panStartOffset = state.pan;
            UiContextAccess::activeId(ctx)  = id;
        }

        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Right)) {
            state.rightPressActive = true;
            state.rightPressMouse  = m;
            state.rightDragged     = false;
        }
        if (state.rightPressActive && in.isMouseButtonDown(aru::windowing::MouseButton::Right)) {
            const aru::math::Vec2 delta = m - state.rightPressMouse;
            if (!state.rightDragged && (std::abs(delta.x) > 4.0f || std::abs(delta.y) > 4.0f)) {
                state.rightDragged   = true;
                state.panning        = true;
                state.panStartMouse  = state.rightPressMouse;
                state.panStartOffset = state.pan;
                UiContextAccess::activeId(ctx) = id;
            }
        }

        if (state.panning) {
            if (in.isMouseButtonDown(aru::windowing::MouseButton::Left) ||
                in.isMouseButtonDown(aru::windowing::MouseButton::Middle) ||
                in.isMouseButtonDown(aru::windowing::MouseButton::Right)) {
                state.pan = state.panStartOffset + (m - state.panStartMouse);
            }
            else {
                state.panning = false;
                if (UiContextAccess::activeId(ctx) == id) {
                    UiContextAccess::activeId(ctx) = {};
                }
            }
        }

        const bool leftPressed = hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left);
        UiContextAccess::graphCanvases(ctx).push_back({id, nodeIdx, origin, hovered, leftPressed, false, false, false});

        DeferredDrawItem bg{};
        bg.kind            = DrawPrimitiveKind::DotGrid;
        bg.layoutNodeIndex = nodeIdx;
        bg.color           = theme.bgCanvas;
        bg.p0              = {0.0f, 0.0f};
        bg.p1              = {8.0f, 0.0f};
        bg.p2              = {theme.bgElevated.r, theme.bgElevated.g};
        bg.p3              = {theme.bgElevated.b, 1.0f};
        UiContextAccess::emitDraw(ui, bg);

        DeferredDrawItem grid{};
        grid.kind            = DrawPrimitiveKind::DotGrid;
        grid.layoutNodeIndex = nodeIdx;
        grid.color           = theme.borderSubtle;
        grid.p0              = state.pan;
        grid.p1              = {20.0f * state.zoom, 1.25f};
        UiContextAccess::emitDraw(ui, grid);

        DeferredDrawItem border{};
        border.kind            = DrawPrimitiveKind::Border;
        border.layoutNodeIndex = nodeIdx;
        border.color           = theme.borderSubtle;
        border.thickness       = theme.strokeThin;
        UiContextAccess::emitDraw(ui, border);

        ui.pushId(idText);
    }

    GraphNodeResult graphNode(
        handle::UiContext& ui,
        std::string_view   idText,
        std::string_view   title,
        aru::math::Vec2&   position,
        aru::math::Vec2    size
    ) {
        return graphNode(ui, idText, title, position, size, GraphNodeDesc{});
    }

    GraphNodeResult graphNode(
        handle::UiContext&   ui,
        std::string_view     idText,
        std::string_view     title,
        aru::math::Vec2&     position,
        aru::math::Vec2      size,
        const GraphNodeDesc& desc
    ) {
        UiContext& ctx = UiContextAccess::raw(ui);
        if (UiContextAccess::graphCanvases(ctx).empty()) {
            return {};
        }

        ActiveGraphCanvas& canvas = UiContextAccess::graphCanvases(ctx).back();
        GraphCanvasState*  state  = UiContextAccess::findGraphCanvasState(ui, canvas.id);
        if (state == nullptr) {
            return {};
        }

        const ThemeTokens&                theme    = ui.theme();
        const aru::windowing::InputState& in       = UiContextAccess::input(ctx);
        const WidgetId                    nodeId   = UiContextAccess::makeId(ui, idText);
        const float                       safeZoom = (state->zoom > aru::math::epsilon) ? state->zoom : 1.0f;
        const aru::math::Vec2             m        = UiContextAccess::mousePos(ui);

        auto computeScreenRect = [&]() noexcept -> aru::math::Rect {
            const aru::math::Vec2 pos = canvas.origin + state->pan + position * safeZoom;
            const aru::math::Vec2 sz  = size * safeZoom;
            return {pos.x, pos.y, sz.x, sz.y};
        };

        aru::math::Rect screenRect = computeScreenRect();

        aru::math::Rect clipRect = UiContextAccess::viewport(ctx);
        if (const CachedWidgetRect* cachedCanvas = UiContextAccess::findCached(ui, canvas.id); cachedCanvas != nullptr) {
            clipRect = cachedCanvas->clipRect;
        }
        const bool blockedByOverlay = (UiContextAccess::overlayLayerDepth(ctx) == 0u) && (
            (UiContextAccess::openMenuId(ctx).isValid() && !UiContextAccess::menuBarActive(ctx) &&
             UiContextAccess::openMenuRect(ctx).contains(m)) ||
            (UiContextAccess::openDropdownId(ctx).isValid() &&
             UiContextAccess::openDropdownRect(ctx).contains(m)) ||
            (UiContextAccess::prevHasOverlayBlocker(ctx) &&
             UiContextAccess::prevOverlayBlockerRect(ctx).contains(m))
        );

        const float portHitRadius = maxFloat(10.0f * safeZoom, 9.0f);
        const float portCenterY   = screenRect.y + screenRect.height * 0.5f;
        const auto  hitPort       = [&](float centerX) noexcept -> bool {
            if (!UiContextAccess::hasMousePosition(ctx) || blockedByOverlay) {
                return false;
            }
            const float dx = m.x - centerX;
            const float dy = m.y - portCenterY;
            return (dx * dx + dy * dy) <= (portHitRadius * portHitRadius);
        };
        const bool outputPortHovered = desc.hasOutputPort && hitPort(screenRect.right());
        const bool inputPortHovered  = desc.hasInputPort && hitPort(screenRect.x);
        const bool hovered           = UiContextAccess::hasMousePosition(ctx) && !blockedByOverlay &&
                                       (clipRect.intersect(screenRect).contains(m) || outputPortHovered || inputPortHovered);
        if (hovered) {
            UiContextAccess::hoveredId(ctx) = nodeId;
        }

        UiContextAccess::registerFocusable(ui, nodeId);

        const bool leftPressed  = in.isMouseButtonPressed(aru::windowing::MouseButton::Left);
        const bool rightPressed = in.isMouseButtonPressed(aru::windowing::MouseButton::Right);

        bool outputPortPressed      = false;
        bool outputPortRightClicked = false;
        bool inputPortRightClicked  = false;
        bool rightClicked           = false;
        bool clicked                = false;
        bool doubleClicked          = false;

        if (outputPortHovered && leftPressed && !canvas.nodeClaimedLeftPress) {
            outputPortPressed              = true;
            canvas.nodeClaimedLeftPress    = true;
            UiContextAccess::focusedId(ctx) = nodeId;
        }
        else if (hovered && leftPressed && !canvas.nodeClaimedLeftPress) {
            clicked                         = true;
            doubleClicked                   = UiContextAccess::registerLeftClickAndCheckDouble(ctx, nodeId);
            canvas.nodeClaimedLeftPress     = true;
            state->draggingNodeId           = nodeId;
            state->dragStartMouse           = m;
            state->dragStartNodePos         = position;
            UiContextAccess::activeId(ctx)  = nodeId;
            UiContextAccess::focusedId(ctx) = nodeId;
        }

        if (outputPortHovered && rightPressed && !canvas.nodeClaimedRightPress) {
            outputPortRightClicked       = true;
            canvas.nodeClaimedRightPress = true;
            state->rightPressActive      = false;
        }
        else if (inputPortHovered && rightPressed && !canvas.nodeClaimedRightPress) {
            inputPortRightClicked        = true;
            canvas.nodeClaimedRightPress = true;
            state->rightPressActive      = false;
        }
        else if (hovered && rightPressed && !canvas.nodeClaimedRightPress) {
            rightClicked                 = true;
            canvas.nodeClaimedRightPress = true;
            state->rightPressActive      = false;
        }

        bool dragged = false;
        if (state->draggingNodeId == nodeId) {
            if (in.isMouseButtonDown(aru::windowing::MouseButton::Left)) {
                const aru::math::Vec2 newPos = state->dragStartNodePos + (m - state->dragStartMouse) / safeZoom;
                if (newPos != position) {
                    position   = newPos;
                    dragged    = true;
                    screenRect = computeScreenRect();
                }
            }
            else {
                state->draggingNodeId = {};
                if (UiContextAccess::activeId(ctx) == nodeId) {
                    UiContextAccess::activeId(ctx) = {};
                }
            }
        }

        UiContextAccess::extraRects(ctx).push_back({nodeId, screenRect, clipRect});

        const bool  selected    = (UiContextAccess::focusedId(ctx) == nodeId) || desc.selected;
        const bool  isLinkSrc   = desc.linkingSource;
        const Color headerColor = desc.useCustomHeaderColor ? desc.headerColor : theme.accentPrimary;
        const Color headerColorBottom = !UiContextAccess::isZeroColor(desc.headerColorBottom)
            ? desc.headerColorBottom
            : (desc.useCustomHeaderColor
                ? Color{headerColor.r * 0.78f, headerColor.g * 0.78f, headerColor.b * 0.78f, headerColor.a}
                : theme.accentMuted);
        const float           headerH = minFloat(screenRect.height, 26.0f * safeZoom);
        const aru::math::Rect headerRect{screenRect.x, screenRect.y, screenRect.width, headerH};

        if (isLinkSrc || selected) {
            DeferredDrawItem glow{};
            glow.kind              = DrawPrimitiveKind::SoftShadow;
            glow.clipNodeIndex     = canvas.layoutNodeIndex;
            glow.useExplicitBounds = true;
            glow.explicitBounds    = screenRect;
            glow.color             = isLinkSrc ? theme.accentSecondary.withAlpha(0.65f) : theme.accentPrimary.withAlpha(0.45f);
            glow.cornerRadius      = theme.radiusMd;
            glow.p0                = {0.0f, 0.0f};
            glow.p1                = {10.0f, 2.0f};
            UiContextAccess::emitDraw(ui, glow);
        }

        DeferredDrawItem shadow{};
        shadow.kind              = DrawPrimitiveKind::SoftShadow;
        shadow.clipNodeIndex     = canvas.layoutNodeIndex;
        shadow.useExplicitBounds = true;
        shadow.explicitBounds    = screenRect;
        shadow.color             = theme.shadowColor;
        shadow.cornerRadius      = theme.radiusMd;
        shadow.p0                = {0.0f, 4.0f};
        shadow.p1                = {12.0f, 0.0f};
        UiContextAccess::emitDraw(ui, shadow);

        DeferredDrawItem bg{};
        bg.kind              = (theme.radiusMd > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        bg.clipNodeIndex     = canvas.layoutNodeIndex;
        bg.useExplicitBounds = true;
        bg.explicitBounds    = screenRect;
        bg.color             = theme.bgElevated;
        bg.cornerRadius      = theme.radiusMd;
        UiContextAccess::emitDraw(ui, bg);

        if (headerH > 0.0f) {
            DeferredDrawItem headerBg{};
            headerBg.kind              = DrawPrimitiveKind::GradientRoundedRect;
            headerBg.clipNodeIndex     = canvas.layoutNodeIndex;
            headerBg.useExplicitBounds = true;
            headerBg.explicitBounds    = headerRect;
            headerBg.color             = headerColor;
            headerBg.colorBottom       = headerColorBottom;
            headerBg.cornerRadius      = theme.radiusMd;
            headerBg.p0                = {theme.radiusMd, theme.radiusMd};
            headerBg.p1                = {0.0f, 0.0f};
            UiContextAccess::emitDraw(ui, headerBg);

            DeferredDrawItem divider{};
            divider.kind              = DrawPrimitiveKind::Rect;
            divider.clipNodeIndex     = canvas.layoutNodeIndex;
            divider.useExplicitBounds = true;
            divider.explicitBounds    = {screenRect.x, screenRect.y + headerH, screenRect.width, theme.strokeThin};
            divider.color             = theme.borderSubtle;
            UiContextAccess::emitDraw(ui, divider);
        }

        DeferredDrawItem border{};
        border.kind              = DrawPrimitiveKind::Border;
        border.clipNodeIndex     = canvas.layoutNodeIndex;
        border.useExplicitBounds = true;
        border.explicitBounds    = screenRect;
        border.color             = isLinkSrc ? theme.accentSecondary : (selected ? theme.borderFocus : (hovered ? theme.accentHover : theme.borderStrong));
        border.cornerRadius      = theme.radiusMd;
        border.thickness         = (selected || isLinkSrc) ? theme.strokeFocus : theme.strokeThin;
        UiContextAccess::emitDraw(ui, border);

        float titleInsetLeft = theme.space2;
        if (desc.headerIcon != UiIconId::None && headerH > 6.0f) {
            const float iconSz = minFloat(13.0f * safeZoom, headerH - 4.0f);
            DeferredDrawItem headerIconDraw{};
            headerIconDraw.kind              = DrawPrimitiveKind::Icon;
            headerIconDraw.clipNodeIndex     = canvas.layoutNodeIndex;
            headerIconDraw.useExplicitBounds = true;
            headerIconDraw.explicitBounds    = {
                headerRect.x + theme.space2,
                headerRect.y + (headerH - iconSz) * 0.5f,
                iconSz,
                iconSz
            };
            headerIconDraw.color             = theme.textOnAccent;
            headerIconDraw.iconId            = desc.headerIcon;
            headerIconDraw.thickness         = 1.5f;
            UiContextAccess::emitDraw(ui, headerIconDraw);
            titleInsetLeft += iconSz + 5.0f * safeZoom;
        }

        DeferredDrawItem titleDraw{};
        titleDraw.kind              = DrawPrimitiveKind::TextGlyph;
        titleDraw.clipNodeIndex     = canvas.layoutNodeIndex;
        titleDraw.useExplicitBounds = true;
        titleDraw.explicitBounds    = headerRect;
        titleDraw.boundsInset       = {titleInsetLeft, 0.0f, theme.space2, 0.0f};
        titleDraw.color             = theme.textOnAccent;
        titleDraw.fontStyle         = UiFontStyle::Heading;
        UiContextAccess::appendText(ui, title, titleDraw);
        UiContextAccess::emitDraw(ui, titleDraw);

        if (!desc.subtitle.empty() && screenRect.height > headerH + 8.0f) {
            DeferredDrawItem subtitleDraw{};
            subtitleDraw.kind              = DrawPrimitiveKind::TextGlyph;
            subtitleDraw.clipNodeIndex     = canvas.layoutNodeIndex;
            subtitleDraw.useExplicitBounds = true;
            subtitleDraw.explicitBounds    = {screenRect.x, screenRect.y + headerH, screenRect.width, screenRect.height - headerH};
            subtitleDraw.boundsInset       = {theme.space2, 0.0f, theme.space2, 0.0f};
            subtitleDraw.color             = theme.textSecondary;
            subtitleDraw.fontStyle         = UiFontStyle::MonoSmall;
            UiContextAccess::appendText(ui, desc.subtitle, subtitleDraw);
            UiContextAccess::emitDraw(ui, subtitleDraw);
        }

        auto emitPortDot = [&](float centerX, bool highlightCore, bool portHovered) noexcept {
            const float           dotDiameter = (portHovered ? 14.0f : 11.0f) * safeZoom;
            const float           dotRadius   = dotDiameter * 0.5f;
            const float           dotY        = screenRect.y + screenRect.height * 0.5f - dotRadius;
            const aru::math::Rect portRect{centerX - dotRadius, dotY, dotDiameter, dotDiameter};

            DeferredDrawItem portFill{};
            portFill.kind              = DrawPrimitiveKind::RoundedRect;
            portFill.clipNodeIndex     = canvas.layoutNodeIndex;
            portFill.useExplicitBounds = true;
            portFill.explicitBounds    = portRect;
            portFill.color             = theme.bgCanvas;
            portFill.cornerRadius      = theme.radiusPill;
            UiContextAccess::emitDraw(ui, portFill);

            DeferredDrawItem portBorder{};
            portBorder.kind              = DrawPrimitiveKind::Border;
            portBorder.clipNodeIndex     = canvas.layoutNodeIndex;
            portBorder.useExplicitBounds = true;
            portBorder.explicitBounds    = portRect;
            portBorder.color             = portHovered ? theme.accentHover : (highlightCore ? theme.accentSecondary : headerColor);
            portBorder.cornerRadius      = theme.radiusPill;
            portBorder.thickness         = theme.strokeMedium;
            UiContextAccess::emitDraw(ui, portBorder);

            const float innerInset = 2.5f * safeZoom;
            if (dotDiameter > innerInset * 2.0f) {
                DeferredDrawItem portCore{};
                portCore.kind              = DrawPrimitiveKind::RoundedRect;
                portCore.clipNodeIndex     = canvas.layoutNodeIndex;
                portCore.useExplicitBounds = true;
                portCore.explicitBounds    = {
                    portRect.x + innerInset,
                    portRect.y + innerInset,
                    portRect.width - innerInset * 2.0f,
                    portRect.height - innerInset * 2.0f
                };
                portCore.color             = (highlightCore || portHovered) ? theme.textOnAccent : headerColor;
                portCore.cornerRadius      = theme.radiusPill;
                UiContextAccess::emitDraw(ui, portCore);
            }
        };

        if (desc.hasInputPort) {
            emitPortDot(screenRect.x, false, inputPortHovered);
        }
        if (desc.hasOutputPort) {
            emitPortDot(screenRect.right(), isLinkSrc, outputPortHovered);
        }

        const aru::math::Vec2 outputPortWorldPos{position.x + size.x, position.y + size.y * 0.5f};
        const aru::math::Vec2 inputPortWorldPos{position.x, position.y + size.y * 0.5f};
        return {
            screenRect,
            selected,
            dragged,
            clicked,
            hovered,
            rightClicked,
            doubleClicked,
            outputPortHovered,
            inputPortHovered,
            outputPortPressed,
            outputPortRightClicked,
            inputPortRightClicked,
            outputPortWorldPos,
            inputPortWorldPos
        };
    }

    void graphEdge(handle::UiContext& ui, aru::math::Vec2 fromPos, aru::math::Vec2 toPos, Color edgeColor) {
        UiContext& ctx = UiContextAccess::raw(ui);
        if (UiContextAccess::graphCanvases(ctx).empty()) {
            return;
        }

        const ActiveGraphCanvas& canvas = UiContextAccess::graphCanvases(ctx).back();
        const GraphCanvasState*  state  = UiContextAccess::findGraphCanvasState(ui, canvas.id);
        if (state == nullptr) {
            return;
        }

        const ThemeTokens&    theme       = ui.theme();
        const Color           activeColor = UiContextAccess::isZeroColor(edgeColor) ? theme.accentPrimary : edgeColor;
        const float           safeZoom    = (state->zoom > aru::math::epsilon) ? state->zoom : 1.0f;
        const aru::math::Vec2 s0          = canvas.origin + state->pan + fromPos * safeZoom;
        const aru::math::Vec2 s1          = canvas.origin + state->pan + toPos * safeZoom;
        const float           dx          = maxFloat(40.0f * safeZoom, std::abs(s1.x - s0.x) * 0.5f);

        const aru::math::Vec2 p0 = s0;
        const aru::math::Vec2 p1 = {s0.x + dx, s0.y};
        const aru::math::Vec2 p2 = {s1.x - dx, s1.y};
        const aru::math::Vec2 p3 = s1;

        const aru::math::Vec2 shadowOff{0.0f, 2.0f};
        DeferredDrawItem      shadowEdge{};
        shadowEdge.kind              = DrawPrimitiveKind::BezierEdge;
        shadowEdge.clipNodeIndex     = canvas.layoutNodeIndex;
        shadowEdge.useExplicitBounds = true;
        shadowEdge.explicitBounds    = bezierBounds(p0 + shadowOff, p1 + shadowOff, p2 + shadowOff, p3 + shadowOff);
        shadowEdge.color             = theme.bgCanvas.withAlpha(0.75f);
        shadowEdge.thickness         = 3.8f;
        shadowEdge.p0                = p0 + shadowOff;
        shadowEdge.p1                = p1 + shadowOff;
        shadowEdge.p2                = p2 + shadowOff;
        shadowEdge.p3                = p3 + shadowOff;
        UiContextAccess::emitDraw(ui, shadowEdge);

        DeferredDrawItem edge{};
        edge.kind              = DrawPrimitiveKind::BezierEdge;
        edge.clipNodeIndex     = canvas.layoutNodeIndex;
        edge.useExplicitBounds = true;
        edge.explicitBounds    = bezierBounds(p0, p1, p2, p3);
        edge.color             = activeColor;
        edge.thickness         = 2.2f;
        edge.p0                = p0;
        edge.p1                = p1;
        edge.p2                = p2;
        edge.p3                = p3;
        UiContextAccess::emitDraw(ui, edge);
    }

    GraphCanvasResult endGraphCanvas(handle::UiContext& ui) {
        GraphCanvasResult result{};
        UiContext&        ctx = UiContextAccess::raw(ui);
        if (UiContextAccess::graphCanvases(ctx).empty()) {
            return result;
        }

        const ActiveGraphCanvas           canvas = UiContextAccess::graphCanvases(ctx).back();
        const aru::windowing::InputState& in     = UiContextAccess::input(ctx);
        const aru::math::Vec2             m      = UiContextAccess::mousePos(ui);
        UiContextAccess::graphCanvases(ctx).pop_back();

        result.hovered        = canvas.hovered;
        result.mouseScreenPos = m;
        if (const CachedWidgetRect* cached = UiContextAccess::findCached(ui, canvas.id); cached != nullptr) {
            result.screenRect = cached->rect;
        }

        if (GraphCanvasState* state = UiContextAccess::findGraphCanvasState(ui, canvas.id); state != nullptr) {
            const float safeZoom = (state->zoom > aru::math::epsilon) ? state->zoom : 1.0f;
            result.mouseWorldPos = (m - canvas.origin - state->pan) / safeZoom;

            if (canvas.leftPressedInCanvas && !canvas.nodeClaimedLeftPress) {
                if (state->timeSinceLastEmptyClick <= 0.35f) {
                    result.doubleClickedEmpty      = true;
                    state->timeSinceLastEmptyClick = 10.0f;
                }
                else {
                    state->timeSinceLastEmptyClick = 0.0f;
                }
                state->panning                 = true;
                state->panStartMouse           = m;
                state->panStartOffset          = state->pan;
                UiContextAccess::activeId(ctx) = canvas.id;
            }

            if (state->rightPressActive && in.isMouseButtonReleased(aru::windowing::MouseButton::Right)) {
                if (!state->rightDragged && !canvas.nodeClaimedRightPress && canvas.hovered) {
                    result.rightClickedEmpty = true;
                }
                state->rightPressActive = false;
                state->rightDragged     = false;
            }
        }

        ui.popId();
        (void)UiContextAccess::layout(ctx).endNode();
        return result;
    }

    void resetGraphCanvasView(handle::UiContext& ui, std::string_view idText) {
        const WidgetId scopedId = UiContextAccess::makeId(ui, idText);
        if (GraphCanvasState* state = UiContextAccess::findGraphCanvasState(ui, scopedId); state != nullptr) {
            state->pan  = {0.0f, 0.0f};
            state->zoom = 1.0f;
            return;
        }
        const WidgetId rawId = makeWidgetId(idText);
        if (GraphCanvasState* state = UiContextAccess::findGraphCanvasState(ui, rawId); state != nullptr) {
            state->pan  = {0.0f, 0.0f};
            state->zoom = 1.0f;
        }
    }
}
