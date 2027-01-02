module;
#include <cstdint>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>

module aru.ui;

import aru.core;
import :Types;
import :Animation;
import :Theme;
import :Layout;
import :Context;

namespace aru::ui {
    UiContext::UiContext(const ThemeTokens& theme) noexcept
        : activeTheme(theme) {
    }

    UiContext::~UiContext() noexcept = default;

    aru::base::Result<UiContextOwner> createUiContext(const ThemeTokens& theme) {
        UiContext* raw = new (std::nothrow) UiContext(theme);
        if (raw == nullptr) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::OutOfMemory,
                "Failed to allocate UiContext."
            );
        }
        return aru::base::adoptHandle(raw);
    }

    namespace handle {
        UiContext::UiContext(aru::ui::UiContext& target) noexcept
            : ctx(target) {
        }

        void UiContext::setTheme(const ThemeTokens& newTheme) noexcept {
            ctx.activeTheme           = newTheme;
            ctx.themeChangedThisFrame = true;
        }

        const ThemeTokens& UiContext::theme() const noexcept {
            return ctx.activeTheme;
        }

        void UiContext::setRefreshMode(UiRefreshMode mode) noexcept {
            if (ctx.currentRefreshMode != mode) {
                ctx.currentRefreshMode            = mode;
                ctx.refreshModeChangedThisFrame = true;
            }
        }

        UiRefreshMode UiContext::refreshMode() const noexcept {
            return ctx.currentRefreshMode;
        }

        FrameRefreshHint UiContext::refreshHint() const noexcept {
            return ctx.lastRefreshHint;
        }

        void UiContext::requestContinuousRefresh() noexcept {
            ctx.continuousRequestedThisFrame = true;
        }

        void UiContext::setReducedMotion(bool enabled) noexcept {
            if (ctx.animationStore.reducedMotion() != enabled) {
                ctx.animationStore.setReducedMotion(enabled);
                ctx.hadEventsThisFrame = true;
            }
        }

        bool UiContext::reducedMotion() const noexcept {
            return ctx.animationStore.reducedMotion();
        }

        AnimationStore& UiContext::animations() noexcept {
            return ctx.animationStore;
        }

        const AnimationStore& UiContext::animations() const noexcept {
            return ctx.animationStore;
        }

        uint32_t UiContext::activeAnimationCount() const noexcept {
            return ctx.animationStore.activeAnimationCount();
        }

        void UiContext::feedEvents(std::span<const aru::windowing::Event> events) noexcept {
            if (!events.empty()) {
                ctx.hadEventsThisFrame = true;
            }
            for (const aru::windowing::Event& event : events) {
                if (event.type == aru::windowing::EventType::MouseMoved ||
                    event.type == aru::windowing::EventType::MouseButtonDown ||
                    event.type == aru::windowing::EventType::MouseButtonUp) {
                    ctx.hasCursorPosition = true;
                }
                if (event.type == aru::windowing::EventType::KeyDown && event.key == aru::windowing::KeyCode::Tab) {
                    const uint32_t shiftFlag  = static_cast<uint32_t>(aru::windowing::KeyModifier::Shift);
                    const bool     shiftDown  = ((event.modifiers & shiftFlag) != 0u) ||
                                                ctx.inputState.isKeyDown(aru::windowing::KeyCode::LeftShift) ||
                                                ctx.inputState.isKeyDown(aru::windowing::KeyCode::RightShift);
                    ctx.pendingTabSteps += shiftDown ? -1 : 1;
                }
                if (event.type == aru::windowing::EventType::TextInput && event.codepoint != 0u) {
                    ctx.frameTextCodepoints.push_back(event.codepoint);
                }
                ctx.inputState.applyEvent(event);
            }
        }

        const aru::windowing::InputState& UiContext::input() const noexcept {
            return ctx.inputState;
        }

        std::span<const uint32_t> UiContext::textInputCodepoints() const noexcept {
            return ctx.frameTextCodepoints;
        }

        void UiContext::beginFrame(aru::math::Rect viewport, float deltaSeconds) noexcept {
            ++ctx.currentFrameCount;
            ctx.lastDeltaSeconds         = deltaSeconds;
            ctx.viewportChangedThisFrame = (viewport != ctx.currentViewport);
            ctx.currentViewport          = viewport;
            ctx.animationStore.beginFrame(ctx.currentFrameCount, deltaSeconds);
            ctx.prevHoveredId            = ctx.currentHoveredId;
            ctx.currentHoveredId         = {};
            ctx.prevFocusedId            = ctx.currentFocusedId;
            ctx.continuousRequestedThisFrame = false;
            ctx.textInputActiveThisFrame     = false;
            if (deltaSeconds > 0.0f) {
                ctx.timeSinceLastLeftClick += deltaSeconds;
                if (ctx.timeSinceLastLeftClick > 10.0f) {
                    ctx.timeSinceLastLeftClick = 10.0f;
                }
            }

            ctx.layoutTree.clear();
            ctx.deferredDraws.clear();
            ctx.overlayDraws.clear();
            ctx.popupDraws.clear();
            ctx.frameDrawCommands.clear();
            ctx.frameTextBuffer.clear();
            ctx.scopeStack.clear();
            ctx.focusablesThisFrame.clear();
            ctx.extraFrameRects.clear();
            ctx.activeGraphCanvases.clear();
            ctx.menuBarActive               = false;
            ctx.menuInteractedThisFrame     = false;
            ctx.menuOpenedThisFrame         = false;
            ctx.closeMenuAtEndOfFrame       = false;
            ctx.activeMenuPopup.reset();
            ctx.prevHasOverlayBlocker       = ctx.hasOverlayBlocker;
            ctx.prevOverlayBlockerRect      = ctx.overlayBlockerRect;
            ctx.hasOverlayBlocker           = false;
            ctx.overlayBlockerRect          = {};
            ctx.overlayLayerDepth           = 0u;
            ctx.dropdownInteractedThisFrame = false;
            ctx.dropdownOpenedThisFrame     = false;
            ctx.closeDropdownAtEndOfFrame   = false;
            ctx.pendingTooltipText.clear();
            ctx.pendingTooltipPos           = {};

            LayoutNodeDesc rootDesc{};
            rootDesc.id            = makeWidgetId("__aru_ui_root");
            rootDesc.direction     = LayoutDirection::Column;
            rootDesc.width         = SizeSpec::fill();
            rootDesc.height        = SizeSpec::fill();
            rootDesc.clipsChildren = true;
            ctx.layoutTree.beginNode(rootDesc);
        }

        void UiContext::endFrame() noexcept {
            while (ctx.layoutTree.endNode()) {
            }
            ctx.activeGraphCanvases.clear();

            ctx.layoutTree.solve(ctx.currentViewport);

            for (ScrollState& scroll : ctx.scrollStates) {
                const LayoutNode* node = ctx.layoutTree.findById(scroll.id);
                if (node != nullptr) {
                    scroll.lastContentHeight  = node->contentMainSize;
                    scroll.lastViewportHeight = node->computedRect.height;
                    const float maxScroll     = (scroll.lastContentHeight > scroll.lastViewportHeight)
                        ? (scroll.lastContentHeight - scroll.lastViewportHeight)
                        : 0.0f;
                    scroll.scrollY = aru::math::clamp(scroll.scrollY, 0.0f, maxScroll);
                }
            }

            if (!ctx.pendingTooltipText.empty()) {
                const ThemeTokens&    theme    = ctx.activeTheme;
                const TextMetrics&    metrics  = theme.fontMetrics(UiFontStyle::MonoSmall);
                const aru::math::Vec2 textSize = metrics.measureText(ctx.pendingTooltipText);
                const float           padX     = theme.space2;
                const float           padY     = theme.space1;
                const float           boxW     = textSize.x + padX * 2.0f;
                const float           boxH     = ((textSize.y > metrics.lineHeight) ? textSize.y : metrics.lineHeight) + padY * 2.0f;
                const float           minX     = ctx.currentViewport.x + 2.0f;
                const float           minY     = ctx.currentViewport.y + 2.0f;
                const float           maxX     = (ctx.currentViewport.right() - boxW - 2.0f > minX)
                    ? (ctx.currentViewport.right() - boxW - 2.0f)
                    : minX;
                const float           maxY     = (ctx.currentViewport.bottom() - boxH - 2.0f > minY)
                    ? (ctx.currentViewport.bottom() - boxH - 2.0f)
                    : minY;
                const aru::math::Rect tipRect{
                    aru::math::clamp(ctx.pendingTooltipPos.x, minX, maxX),
                    aru::math::clamp(ctx.pendingTooltipPos.y, minY, maxY),
                    boxW,
                    boxH
                };

                DeferredDrawItem tipShadow{};
                tipShadow.kind              = DrawPrimitiveKind::SoftShadow;
                tipShadow.useExplicitBounds = true;
                tipShadow.explicitBounds    = tipRect;
                tipShadow.color             = theme.shadowColor;
                tipShadow.cornerRadius      = theme.radiusSm;
                tipShadow.p0                = {0.0f, 3.0f};
                tipShadow.p1                = {10.0f, 0.0f};
                ctx.popupDraws.push_back(tipShadow);

                DeferredDrawItem tipBg{};
                tipBg.kind              = (theme.radiusSm > 0.0f) ? DrawPrimitiveKind::RoundedRect : DrawPrimitiveKind::Rect;
                tipBg.useExplicitBounds = true;
                tipBg.explicitBounds    = tipRect;
                tipBg.color             = theme.bgElevated;
                tipBg.cornerRadius      = theme.radiusSm;
                ctx.popupDraws.push_back(tipBg);

                DeferredDrawItem tipBorder{};
                tipBorder.kind              = DrawPrimitiveKind::Border;
                tipBorder.useExplicitBounds = true;
                tipBorder.explicitBounds    = tipRect;
                tipBorder.color             = theme.borderStrong;
                tipBorder.cornerRadius      = theme.radiusSm;
                tipBorder.thickness         = theme.strokeThin;
                ctx.popupDraws.push_back(tipBorder);

                DeferredDrawItem tipText{};
                tipText.kind              = DrawPrimitiveKind::TextGlyph;
                tipText.useExplicitBounds = true;
                tipText.explicitBounds    = tipRect;
                tipText.boundsInset       = aru::math::EdgeInsets::symmetric(padX, padY);
                tipText.color             = theme.textPrimary;
                tipText.fontStyle         = UiFontStyle::MonoSmall;
                tipText.textOffset        = static_cast<uint32_t>(ctx.frameTextBuffer.size());
                tipText.textLength        = static_cast<uint32_t>(ctx.pendingTooltipText.size());
                ctx.frameTextBuffer.append(ctx.pendingTooltipText);
                ctx.popupDraws.push_back(tipText);
            }

            ctx.prevFrameRects.clear();
            const uint32_t count = ctx.layoutTree.nodeCount();
            for (uint32_t i = 0u; i < count; ++i) {
                const LayoutNode* node = ctx.layoutTree.node(i);
                if (node != nullptr && node->desc.id.isValid()) {
                    ctx.prevFrameRects.push_back({node->desc.id, node->computedRect, node->clipRect});
                }
            }
            for (const CachedWidgetRect& extra : ctx.extraFrameRects) {
                if (extra.id.isValid()) {
                    ctx.prevFrameRects.push_back(extra);
                }
            }

            // Resolve deferred draw items followed by overlay draw items into final draw commands.
            auto resolveDrawItem = [&](const DeferredDrawItem& item) noexcept {
                aru::math::Rect bounds{};
                if (item.useExplicitBounds) {
                    bounds = item.explicitBounds;
                }
                else {
                    const LayoutNode* node = ctx.layoutTree.node(item.layoutNodeIndex);
                    if (node == nullptr) {
                        return;
                    }
                    bounds = node->computedRect;
                }
                bounds = bounds.inset(item.boundsInset);
                if (item.useFractionWidth) {
                    bounds.width *= aru::math::clamp(item.fractionWidth, 0.0f, 1.0f);
                }
                if (item.centerAtFractionX) {
                    const float cx = bounds.x + bounds.width * aru::math::clamp(item.fractionX, 0.0f, 1.0f);
                    const float cy = bounds.y + bounds.height * 0.5f;
                    bounds         = {
                        cx - item.fixedSizeX * 0.5f,
                        cy - item.fixedSizeY * 0.5f,
                        item.fixedSizeX,
                        item.fixedSizeY
                    };
                }

                aru::math::Rect clipRect = ctx.currentViewport;
                const uint32_t  clipIdx  = (item.clipNodeIndex != aru::base::invalid_index) ? item.clipNodeIndex : item.layoutNodeIndex;
                if (clipIdx != aru::base::invalid_index) {
                    const LayoutNode* clipNode = ctx.layoutTree.node(clipIdx);
                    if (clipNode != nullptr) {
                        clipRect = clipNode->clipRect;
                    }
                }

                UiDrawCommand cmd{};
                cmd.kind             = item.kind;
                cmd.bounds           = bounds;
                cmd.clipRect         = clipRect;
                cmd.color            = item.color;
                cmd.colorBottom      = item.colorBottom;
                cmd.cornerRadius     = item.cornerRadius;
                cmd.thickness        = item.thickness;
                cmd.p0               = item.p0;
                cmd.p1               = item.p1;
                cmd.p2               = item.p2;
                cmd.p3               = item.p3;
                cmd.resourceHandleId = item.resourceHandleId;
                cmd.textOffset       = item.textOffset;
                cmd.textLength       = item.textLength;
                cmd.iconId           = item.iconId;
                cmd.fontStyle        = item.fontStyle;
                cmd.textAlign        = item.textAlign;
                ctx.frameDrawCommands.push_back(cmd);
            };

            for (const DeferredDrawItem& item : ctx.deferredDraws) {
                resolveDrawItem(item);
            }
            for (const DeferredDrawItem& item : ctx.overlayDraws) {
                resolveDrawItem(item);
            }
            for (const DeferredDrawItem& item : ctx.popupDraws) {
                resolveDrawItem(item);
            }

            if (ctx.closeMenuAtEndOfFrame) {
                ctx.openMenuId            = {};
                ctx.openMenuRect          = {};
                ctx.openMenuTriggerRect   = {};
                ctx.closeMenuAtEndOfFrame = false;
            }
            else if (ctx.openMenuId.isValid() && !ctx.menuOpenedThisFrame &&
                     ctx.inputState.isMouseButtonPressed(aru::windowing::MouseButton::Left) &&
                     !ctx.menuInteractedThisFrame) {
                ctx.openMenuId          = {};
                ctx.openMenuRect        = {};
                ctx.openMenuTriggerRect = {};
            }
            else if (ctx.openMenuId.isValid() && ctx.inputState.isKeyPressed(aru::windowing::KeyCode::Escape)) {
                ctx.openMenuId          = {};
                ctx.openMenuRect        = {};
                ctx.openMenuTriggerRect = {};
            }
            ctx.activeMenuPopup.reset();
            ctx.menuBarActive = false;

            if (ctx.closeDropdownAtEndOfFrame) {
                ctx.openDropdownId            = {};
                ctx.openDropdownRect          = {};
                ctx.openDropdownTriggerRect   = {};
                ctx.closeDropdownAtEndOfFrame = false;
            }
            else if (ctx.openDropdownId.isValid() && !ctx.dropdownOpenedThisFrame &&
                     ctx.inputState.isMouseButtonPressed(aru::windowing::MouseButton::Left) &&
                     !ctx.dropdownInteractedThisFrame) {
                ctx.openDropdownId          = {};
                ctx.openDropdownRect        = {};
                ctx.openDropdownTriggerRect = {};
            }
            else if (ctx.openDropdownId.isValid() && ctx.inputState.isKeyPressed(aru::windowing::KeyCode::Escape)) {
                ctx.openDropdownId          = {};
                ctx.openDropdownRect        = {};
                ctx.openDropdownTriggerRect = {};
            }

            // Handle keyboard Tab / Shift+Tab focus traversal.
            if (ctx.pendingTabSteps != 0 && !ctx.focusablesThisFrame.empty()) {
                const int64_t focusCount = static_cast<int64_t>(ctx.focusablesThisFrame.size());
                int64_t       currentIdx = -1;
                for (int64_t i = 0; i < focusCount; ++i) {
                    if (ctx.focusablesThisFrame[static_cast<size_t>(i)] == ctx.currentFocusedId) {
                        currentIdx = i;
                        break;
                    }
                }

                int64_t targetIdx = 0;
                if (currentIdx < 0) {
                    if (ctx.pendingTabSteps > 0) {
                        targetIdx = (ctx.pendingTabSteps - 1) % focusCount;
                    }
                    else {
                        targetIdx = ((focusCount + (ctx.pendingTabSteps % focusCount)) % focusCount);
                    }
                }
                else {
                    targetIdx = ((currentIdx + ctx.pendingTabSteps) % focusCount + focusCount) % focusCount;
                }
                ctx.currentFocusedId = ctx.focusablesThisFrame[static_cast<size_t>(targetIdx)];
            }
            ctx.pendingTabSteps = 0;

            // Release dangling active widget when all mouse buttons are up.
            if (!ctx.inputState.isMouseButtonDown(aru::windowing::MouseButton::Left) &&
                !ctx.inputState.isMouseButtonDown(aru::windowing::MouseButton::Middle) &&
                !ctx.inputState.isMouseButtonDown(aru::windowing::MouseButton::Right)) {
                ctx.currentActiveId = {};
            }

            const bool hoverChanged = (ctx.currentHoveredId != ctx.prevHoveredId);
            const bool focusChanged = (ctx.currentFocusedId != ctx.prevFocusedId);

            ctx.animationStore.endFrame();
            if (ctx.animationStore.hasActiveAnimations()) {
                ctx.continuousRequestedThisFrame = true;
            }

            if (ctx.currentRefreshMode == UiRefreshMode::Uncapped ||
                ctx.continuousRequestedThisFrame ||
                ctx.currentActiveId.isValid()) {
                ctx.lastRefreshHint = FrameRefreshHint::Continuous;
            }
            else if (ctx.currentFrameCount == 1u ||
                     ctx.hadEventsThisFrame ||
                     ctx.themeChangedThisFrame ||
                     ctx.viewportChangedThisFrame ||
                     ctx.refreshModeChangedThisFrame ||
                     hoverChanged ||
                     focusChanged) {
                ctx.lastRefreshHint = FrameRefreshHint::RedrawOnce;
            }
            else {
                ctx.lastRefreshHint = FrameRefreshHint::Idle;
            }

            ctx.hadEventsThisFrame          = false;
            ctx.themeChangedThisFrame       = false;
            ctx.viewportChangedThisFrame    = false;
            ctx.refreshModeChangedThisFrame = false;
            ctx.frameTextCodepoints.clear();
            ctx.inputState.beginFrame();
        }

        void UiContext::pushId(std::string_view scope) noexcept {
            const WidgetId parent = currentScopeId();
            ctx.scopeStack.push_back(makeWidgetId(scope, parent));
        }

        void UiContext::popId() noexcept {
            if (!ctx.scopeStack.empty()) {
                ctx.scopeStack.pop_back();
            }
        }

        WidgetId UiContext::currentScopeId() const noexcept {
            return ctx.scopeStack.empty() ? WidgetId{} : ctx.scopeStack.back();
        }

        WidgetId UiContext::hoveredId() const noexcept {
            return ctx.currentHoveredId;
        }

        WidgetId UiContext::activeId() const noexcept {
            return ctx.currentActiveId;
        }

        WidgetId UiContext::focusedId() const noexcept {
            return ctx.currentFocusedId;
        }

        void UiContext::setFocusedId(WidgetId id) noexcept {
            if (ctx.currentFocusedId != id) {
                ctx.currentFocusedId = id;
                ctx.hadEventsThisFrame = true;
            }
        }

        bool UiContext::wantsTextInput() const noexcept {
            return ctx.textInputActiveThisFrame;
        }

        std::optional<aru::math::Rect> UiContext::findWidgetRect(WidgetId id) const noexcept {
            if (!id.isValid()) {
                return std::nullopt;
            }
            for (const CachedWidgetRect& cached : ctx.prevFrameRects) {
                if (cached.id == id) {
                    return cached.rect;
                }
            }
            return std::nullopt;
        }

        std::span<const UiDrawCommand> UiContext::drawCommands() const noexcept {
            return ctx.frameDrawCommands;
        }

        std::string_view UiContext::commandText(const UiDrawCommand& command) const noexcept {
            if (command.textLength == 0u || command.textOffset >= ctx.frameTextBuffer.size()) {
                return {};
            }
            const size_t available = ctx.frameTextBuffer.size() - static_cast<size_t>(command.textOffset);
            const size_t length    = (static_cast<size_t>(command.textLength) < available) ? static_cast<size_t>(command.textLength) : available;
            return std::string_view{ctx.frameTextBuffer.data() + command.textOffset, length};
        }

        uint64_t UiContext::frameCount() const noexcept {
            return ctx.currentFrameCount;
        }

        float UiContext::deltaSeconds() const noexcept {
            return ctx.lastDeltaSeconds;
        }

        uint32_t UiContext::layoutNodeCount() const noexcept {
            return ctx.layoutTree.nodeCount();
        }
    }
}
