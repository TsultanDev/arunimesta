module;
#include <cmath>
#include <cstdint>
#include <span>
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

        [[nodiscard]] static const aru::math::Rect& viewport(UiContext& ctx) noexcept {
            return ctx.currentViewport;
        }

        [[nodiscard]] static std::vector<CachedWidgetRect>& extraRects(UiContext& ctx) noexcept {
            return ctx.extraFrameRects;
        }

        [[nodiscard]] static std::vector<ActiveGraphCanvas>& graphCanvases(UiContext& ctx) noexcept {
            return ctx.activeGraphCanvases;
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
            const aru::math::Rect hitRect = cached->clipRect.intersect(cached->rect);
            const bool            hovered = hitRect.contains(mousePos(ui));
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
            raw(ui).deferredDraws.push_back(item);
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
        layoutDesc.crossAlign    = LayoutAlign::Stretch;
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).beginNode(layoutDesc);

        if (desc.drawBackground) {
            DeferredDrawItem bg{};
            bg.kind            = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
            bg.layoutNodeIndex = nodeIdx;
            bg.color           = desc.elevated ? theme.bgElevated : theme.bgPanel;
            bg.cornerRadius    = theme.radiusSm;
            UiContextAccess::emitDraw(ui, bg);
        }

        if (desc.drawBorder) {
            DeferredDrawItem border{};
            border.kind            = DrawPrimitiveKind::Border;
            border.layoutNodeIndex = nodeIdx;
            border.color           = theme.borderSubtle;
            border.cornerRadius    = theme.radiusSm;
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

    ButtonResult button(handle::UiContext& ui, std::string_view text) {
        UiContext&                        ctx      = UiContextAccess::raw(ui);
        const ThemeTokens&                theme    = ui.theme();
        const aru::windowing::InputState& in       = UiContextAccess::input(ctx);
        const WidgetId                    id       = UiContextAccess::makeId(ui, text);
        const aru::math::Vec2             textSize = theme.fontUiBody.measureText(text);
        const aru::math::Vec2             intrinsic{
            textSize.x + theme.space3 * 2.0f,
            textSize.y + theme.space2 * 2.0f
        };

        UiContextAccess::registerFocusable(ui, id);

        LayoutNodeDesc layoutDesc{};
        layoutDesc.id            = id;
        layoutDesc.direction     = LayoutDirection::Row;
        layoutDesc.width         = SizeSpec::fit();
        layoutDesc.height        = SizeSpec::fixed(intrinsic.y);
        layoutDesc.clipsChildren = true;

        const uint32_t nodeIdx = UiContextAccess::layout(ctx).addLeaf(layoutDesc, intrinsic);

        aru::math::Rect cachedRect{};
        const bool      hovered = UiContextAccess::hitTestWidget(ui, id, cachedRect);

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

        DeferredDrawItem bg{};
        bg.kind            = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        bg.layoutNodeIndex = nodeIdx;
        bg.color           = held ? theme.accentPrimary : (hovered ? theme.bgElevated : theme.bgInput);
        bg.cornerRadius    = theme.radiusSm;
        UiContextAccess::emitDraw(ui, bg);

        DeferredDrawItem border{};
        border.kind            = DrawPrimitiveKind::Border;
        border.layoutNodeIndex = nodeIdx;
        border.color           = focused ? theme.borderFocus : (hovered ? theme.borderStrong : theme.borderSubtle);
        border.cornerRadius    = theme.radiusSm;
        border.thickness       = focused ? theme.strokeFocus : theme.strokeThin;
        UiContextAccess::emitDraw(ui, border);

        DeferredDrawItem textDraw{};
        textDraw.kind            = DrawPrimitiveKind::TextGlyph;
        textDraw.layoutNodeIndex = nodeIdx;
        textDraw.boundsInset     = aru::math::EdgeInsets::symmetric(theme.space3, theme.space2);
        textDraw.color           = held ? theme.textOnAccent : theme.textPrimary;
        UiContextAccess::appendText(ui, text, textDraw);
        UiContextAccess::emitDraw(ui, textDraw);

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

        DeferredDrawItem bar{};
        bar.kind            = DrawPrimitiveKind::Rect;
        bar.layoutNodeIndex = nodeIdx;
        bar.color           = (UiContextAccess::activeId(ctx) == id) ? theme.accentPrimary : (hovered ? theme.borderStrong : theme.borderSubtle);
        UiContextAccess::emitDraw(ui, bar);

        return changed;
    }

    bool tabBar(handle::UiContext& ui, std::string_view idText, std::span<const std::string_view> labels, uint32_t& activeIndex) {
        UiContext&                        ctx   = UiContextAccess::raw(ui);
        const ThemeTokens&                theme = ui.theme();
        const aru::windowing::InputState& in    = UiContextAccess::input(ctx);
        const WidgetId                    id    = UiContextAccess::makeId(ui, idText);
        const float                       barH  = theme.fontUiBody.lineHeight + theme.space2 * 2.0f;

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

        bool changed = false;
        for (uint32_t i = 0u; i < static_cast<uint32_t>(labels.size()); ++i) {
            const std::string_view tabLabel = labels[i];
            const WidgetId         tabId    = combineWidgetId(id, static_cast<uint64_t>(i) + 1u);
            const aru::math::Vec2  textSize = theme.fontUiBody.measureText(tabLabel);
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

            DeferredDrawItem tabBg{};
            tabBg.kind            = DrawPrimitiveKind::Rect;
            tabBg.layoutNodeIndex = tabIdx;
            tabBg.color           = isActive ? theme.bgElevated : (hovered ? theme.bgInput : theme.bgPanel);
            UiContextAccess::emitDraw(ui, tabBg);

            DeferredDrawItem tabBorder{};
            tabBorder.kind            = DrawPrimitiveKind::Border;
            tabBorder.layoutNodeIndex = tabIdx;
            tabBorder.color           = focused ? theme.borderFocus : (isActive ? theme.accentPrimary : theme.borderSubtle);
            tabBorder.thickness       = (isActive || focused) ? theme.strokeMedium : theme.strokeThin;
            UiContextAccess::emitDraw(ui, tabBorder);

            DeferredDrawItem tabText{};
            tabText.kind            = DrawPrimitiveKind::TextGlyph;
            tabText.layoutNodeIndex = tabIdx;
            tabText.boundsInset     = aru::math::EdgeInsets::symmetric(theme.space3, theme.space2);
            tabText.color           = isActive ? theme.textPrimary : theme.textSecondary;
            UiContextAccess::appendText(ui, tabLabel, tabText);
            UiContextAccess::emitDraw(ui, tabText);
        }

        (void)UiContextAccess::layout(ctx).endNode();
        activeIndex = state.activeIndex;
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
        if (hovered && in.scrollDeltaY() != 0.0f) {
            state.zoom = aru::math::clamp(state.zoom + in.scrollDeltaY() * 0.1f, 0.25f, 4.0f);
        }

        if (hovered && (in.isMouseButtonPressed(aru::windowing::MouseButton::Middle) ||
                        in.isMouseButtonPressed(aru::windowing::MouseButton::Right))) {
            state.panning        = true;
            state.panStartMouse  = m;
            state.panStartOffset = state.pan;
            UiContextAccess::activeId(ctx)  = id;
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
        UiContextAccess::graphCanvases(ctx).push_back({id, nodeIdx, origin, leftPressed, false});

        DeferredDrawItem bg{};
        bg.kind            = DrawPrimitiveKind::Rect;
        bg.layoutNodeIndex = nodeIdx;
        bg.color           = theme.bgCanvas;
        UiContextAccess::emitDraw(ui, bg);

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
        const bool hovered = UiContextAccess::hasMousePosition(ctx) && clipRect.intersect(screenRect).contains(m);
        if (hovered) {
            UiContextAccess::hoveredId(ctx) = nodeId;
        }

        UiContextAccess::registerFocusable(ui, nodeId);

        if (hovered && in.isMouseButtonPressed(aru::windowing::MouseButton::Left) && !canvas.nodeClaimedLeftPress) {
            canvas.nodeClaimedLeftPress = true;
            state->draggingNodeId       = nodeId;
            state->dragStartMouse       = m;
            state->dragStartNodePos     = position;
            UiContextAccess::activeId(ctx)         = nodeId;
            UiContextAccess::focusedId(ctx)        = nodeId;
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

        const bool selected = (UiContextAccess::focusedId(ctx) == nodeId);

        DeferredDrawItem bg{};
        bg.kind              = (theme.radiusMd > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
        bg.clipNodeIndex     = canvas.layoutNodeIndex;
        bg.useExplicitBounds = true;
        bg.explicitBounds    = screenRect;
        bg.color             = theme.bgElevated;
        bg.cornerRadius      = theme.radiusMd;
        UiContextAccess::emitDraw(ui, bg);

        DeferredDrawItem border{};
        border.kind              = DrawPrimitiveKind::Border;
        border.clipNodeIndex     = canvas.layoutNodeIndex;
        border.useExplicitBounds = true;
        border.explicitBounds    = screenRect;
        border.color             = selected ? theme.borderFocus : (hovered ? theme.accentHover : theme.borderStrong);
        border.cornerRadius      = theme.radiusMd;
        border.thickness         = selected ? theme.strokeFocus : theme.strokeThin;
        UiContextAccess::emitDraw(ui, border);

        DeferredDrawItem titleDraw{};
        titleDraw.kind              = DrawPrimitiveKind::TextGlyph;
        titleDraw.clipNodeIndex     = canvas.layoutNodeIndex;
        titleDraw.useExplicitBounds = true;
        titleDraw.explicitBounds    = screenRect;
        titleDraw.boundsInset       = aru::math::EdgeInsets::symmetric(theme.space2, theme.space2);
        titleDraw.color             = theme.textPrimary;
        UiContextAccess::appendText(ui, title, titleDraw);
        UiContextAccess::emitDraw(ui, titleDraw);

        return {screenRect, selected, dragged};
    }

    void graphEdge(handle::UiContext& ui, aru::math::Vec2 fromPos, aru::math::Vec2 toPos) {
        UiContext& ctx = UiContextAccess::raw(ui);
        if (UiContextAccess::graphCanvases(ctx).empty()) {
            return;
        }

        const ActiveGraphCanvas& canvas = UiContextAccess::graphCanvases(ctx).back();
        const GraphCanvasState*  state  = UiContextAccess::findGraphCanvasState(ui, canvas.id);
        if (state == nullptr) {
            return;
        }

        const ThemeTokens&    theme    = ui.theme();
        const float           safeZoom = (state->zoom > aru::math::epsilon) ? state->zoom : 1.0f;
        const aru::math::Vec2 s0       = canvas.origin + state->pan + fromPos * safeZoom;
        const aru::math::Vec2 s1       = canvas.origin + state->pan + toPos * safeZoom;
        const float           dx       = maxFloat(40.0f * safeZoom, std::abs(s1.x - s0.x) * 0.5f);

        const aru::math::Vec2 p0 = s0;
        const aru::math::Vec2 p1 = {s0.x + dx, s0.y};
        const aru::math::Vec2 p2 = {s1.x - dx, s1.y};
        const aru::math::Vec2 p3 = s1;

        DeferredDrawItem edge{};
        edge.kind              = DrawPrimitiveKind::BezierEdge;
        edge.clipNodeIndex     = canvas.layoutNodeIndex;
        edge.useExplicitBounds = true;
        edge.explicitBounds    = bezierBounds(p0, p1, p2, p3);
        edge.color             = theme.accentPrimary;
        edge.thickness         = theme.strokeMedium;
        edge.p0                = p0;
        edge.p1                = p1;
        edge.p2                = p2;
        edge.p3                = p3;
        UiContextAccess::emitDraw(ui, edge);
    }

    void endGraphCanvas(handle::UiContext& ui) {
        UiContext& ctx = UiContextAccess::raw(ui);
        if (UiContextAccess::graphCanvases(ctx).empty()) {
            return;
        }

        const ActiveGraphCanvas canvas = UiContextAccess::graphCanvases(ctx).back();
        UiContextAccess::graphCanvases(ctx).pop_back();

        if (canvas.leftPressedInCanvas && !canvas.nodeClaimedLeftPress) {
            if (GraphCanvasState* state = UiContextAccess::findGraphCanvasState(ui, canvas.id); state != nullptr) {
                state->panning        = true;
                state->panStartMouse  = UiContextAccess::mousePos(ui);
                state->panStartOffset = state->pan;
                UiContextAccess::activeId(ctx)   = canvas.id;
            }
        }

        ui.popId();
        (void)UiContextAccess::layout(ctx).endNode();
    }
}
