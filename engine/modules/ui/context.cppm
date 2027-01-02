module;
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

export module aru.ui:Context;

import aru.core;
import :Types;
import :Animation;
import :Theme;
import :Layout;

namespace aru::ui {
    struct CachedWidgetRect {
        WidgetId        id{};
        aru::math::Rect rect{};
        aru::math::Rect clipRect{};
    };

    struct SplitterState {
        WidgetId id{};
        float    ratio{0.5f};
        bool     initialized{false};
    };

    struct TabBarState {
        WidgetId id{};
        uint32_t activeIndex{0u};
    };

    struct ScrollState {
        WidgetId id{};
        float    scrollY{0.0f};
        float    visualScrollY{0.0f};
        float    lastContentHeight{0.0f};
        float    lastViewportHeight{0.0f};
        bool     draggingThumb{false};
        float    dragStartMouseY{0.0f};
        float    dragStartScrollY{0.0f};
    };

    struct GraphCanvasState {
        WidgetId        id{};
        aru::math::Vec2 pan{};
        float           zoom{1.0f};
        bool            panning{false};
        aru::math::Vec2 panStartMouse{};
        aru::math::Vec2 panStartOffset{};
        WidgetId        draggingNodeId{};
        aru::math::Vec2 dragStartMouse{};
        aru::math::Vec2 dragStartNodePos{};
        bool            rightPressActive{false};
        aru::math::Vec2 rightPressMouse{};
        bool            rightDragged{false};
        float           timeSinceLastEmptyClick{10.0f};
    };

    struct ActiveGraphCanvas {
        WidgetId        id{};
        uint32_t        layoutNodeIndex{aru::base::invalid_index};
        aru::math::Vec2 origin{};
        bool            hovered{false};
        bool            leftPressedInCanvas{false};
        bool            nodeClaimedLeftPress{false};
        bool            nodeClaimedRightPress{false};
        bool            resetViewRequested{false};
    };

    struct ActiveMenuPopup {
        WidgetId        id{};
        aru::math::Rect popupRect{};
        float           cursorY{0.0f};
        uint32_t        itemIndex{0u};
        float           itemWidth{220.0f};
        uint32_t        bgOverlayIndex{aru::base::invalid_index};
        uint32_t        borderOverlayIndex{aru::base::invalid_index};
        float           appearT{1.0f};
    };

    struct DeferredDrawItem {
        DrawPrimitiveKind     kind{DrawPrimitiveKind::Rect};
        uint32_t              layoutNodeIndex{aru::base::invalid_index};
        uint32_t              clipNodeIndex{aru::base::invalid_index};
        bool                  useExplicitBounds{false};
        aru::math::Rect       explicitBounds{};
        aru::math::EdgeInsets boundsInset{};
        bool                  useFractionWidth{false};
        float                 fractionWidth{1.0f};
        bool                  centerAtFractionX{false};
        float                 fractionX{0.0f};
        float                 fixedSizeX{0.0f};
        float                 fixedSizeY{0.0f};
        Color                 color{};
        Color                 colorBottom{0.0f, 0.0f, 0.0f, 0.0f};
        float                 cornerRadius{0.0f};
        float                 thickness{1.0f};
        aru::math::Vec2       p0{};
        aru::math::Vec2       p1{};
        aru::math::Vec2       p2{};
        aru::math::Vec2       p3{};
        uint64_t              resourceHandleId{0u};
        uint32_t              textOffset{0u};
        uint32_t              textLength{0u};
        UiIconId              iconId{UiIconId::None};
        UiFontStyle           fontStyle{UiFontStyle::Body};
        TextAlign             textAlign{TextAlign::Left};
    };

    struct UiContextAccess;
}

export namespace aru::ui {
    namespace handle {
        class UiContext;
    }

    class UiContext;
    using UiContextOwner = aru::base::Handle<UiContext>;

    [[nodiscard]] aru::base::Result<UiContextOwner> createUiContext(const ThemeTokens& theme = wireframeNeutralTheme());

    class UiContext {
        ThemeTokens                   activeTheme{};
        AnimationStore                animationStore{};
        UiRefreshMode                 currentRefreshMode{UiRefreshMode::Auto};
        FrameRefreshHint              lastRefreshHint{FrameRefreshHint::RedrawOnce};
        aru::windowing::InputState    inputState{};
        LayoutTree                    layoutTree{};
        std::vector<DeferredDrawItem> deferredDraws{};
        std::vector<DeferredDrawItem> overlayDraws{};
        std::vector<DeferredDrawItem> popupDraws{};
        std::vector<UiDrawCommand>    frameDrawCommands{};
        std::string                   frameTextBuffer{};
        std::vector<uint32_t>         frameTextCodepoints{};
        std::vector<WidgetId>         scopeStack{};
        std::vector<WidgetId>         focusablesThisFrame{};
        std::vector<CachedWidgetRect> prevFrameRects{};
        std::vector<CachedWidgetRect> extraFrameRects{};
        std::vector<SplitterState>    splitterStates{};
        std::vector<TabBarState>      tabBarStates{};
        std::vector<ScrollState>      scrollStates{};
        std::vector<GraphCanvasState> graphCanvasStates{};
        std::vector<ActiveGraphCanvas> activeGraphCanvases{};

        aru::math::Rect currentViewport{};
        float           lastDeltaSeconds{0.0f};
        uint64_t        currentFrameCount{0u};

        WidgetId currentHoveredId{};
        WidgetId prevHoveredId{};
        WidgetId currentActiveId{};
        WidgetId currentFocusedId{};
        WidgetId prevFocusedId{};

        WidgetId                       openMenuId{};
        aru::math::Rect                openMenuRect{};
        aru::math::Rect                openMenuTriggerRect{};
        bool                           menuBarActive{false};
        bool                           menuInteractedThisFrame{false};
        bool                           menuOpenedThisFrame{false};
        bool                           closeMenuAtEndOfFrame{false};
        std::optional<ActiveMenuPopup> activeMenuPopup{};

        uint32_t        overlayLayerDepth{0u};
        bool            hasOverlayBlocker{false};
        aru::math::Rect overlayBlockerRect{};
        bool            prevHasOverlayBlocker{false};
        aru::math::Rect prevOverlayBlockerRect{};

        WidgetId        openDropdownId{};
        aru::math::Rect openDropdownRect{};
        aru::math::Rect openDropdownTriggerRect{};
        bool            dropdownInteractedThisFrame{false};
        bool            dropdownOpenedThisFrame{false};
        bool            closeDropdownAtEndOfFrame{false};

        std::string     pendingTooltipText{};
        aru::math::Vec2 pendingTooltipPos{};

        bool     hadEventsThisFrame{false};
        bool     textInputActiveThisFrame{false};
        bool     themeChangedThisFrame{true};
        bool     viewportChangedThisFrame{false};
        bool     refreshModeChangedThisFrame{false};
        bool     continuousRequestedThisFrame{false};
        bool     hasCursorPosition{false};
        int32_t  pendingTabSteps{0};
        WidgetId lastLeftClickWidgetId{};
        float    timeSinceLastLeftClick{10.0f};

        explicit UiContext(const ThemeTokens& theme) noexcept;

        friend struct UiContextAccess;
        friend class handle::UiContext;
        friend aru::base::Result<UiContextOwner> createUiContext(const ThemeTokens& theme);

        public:
        ~UiContext() noexcept;

        UiContext(const UiContext&)            = delete;
        UiContext& operator=(const UiContext&) = delete;

        UiContext(UiContext&&) noexcept            = delete;
        UiContext& operator=(UiContext&&) noexcept = delete;
    };

    namespace handle {
        class UiContext {
            aru::ui::UiContext& ctx;

            friend struct aru::ui::UiContextAccess;

            public:
            explicit UiContext(aru::ui::UiContext& target) noexcept;

            UiContext(const UiContext&) noexcept = default;
            UiContext(UiContext&&) noexcept      = default;

            void                               setTheme(const ThemeTokens& newTheme) noexcept;
            [[nodiscard]] const ThemeTokens&   theme() const noexcept;

            void                               setRefreshMode(UiRefreshMode mode) noexcept;
            [[nodiscard]] UiRefreshMode        refreshMode() const noexcept;
            [[nodiscard]] FrameRefreshHint     refreshHint() const noexcept;
            void                               requestContinuousRefresh() noexcept;

            void                               setReducedMotion(bool enabled) noexcept;
            [[nodiscard]] bool                 reducedMotion() const noexcept;
            [[nodiscard]] AnimationStore&      animations() noexcept;
            [[nodiscard]] const AnimationStore& animations() const noexcept;
            [[nodiscard]] uint32_t             activeAnimationCount() const noexcept;

            void                               feedEvents(std::span<const aru::windowing::Event> events) noexcept;
            [[nodiscard]] const aru::windowing::InputState& input() const noexcept;
            [[nodiscard]] std::span<const uint32_t>         textInputCodepoints() const noexcept;

            void                               beginFrame(aru::math::Rect viewport, float deltaSeconds) noexcept;
            void                               endFrame() noexcept;

            void                               pushId(std::string_view scope) noexcept;
            void                               popId() noexcept;
            [[nodiscard]] WidgetId             currentScopeId() const noexcept;

            [[nodiscard]] WidgetId             hoveredId() const noexcept;
            [[nodiscard]] WidgetId             activeId() const noexcept;
            [[nodiscard]] WidgetId             focusedId() const noexcept;
            void                               setFocusedId(WidgetId id) noexcept;
            [[nodiscard]] bool                 wantsTextInput() const noexcept;

            [[nodiscard]] std::optional<aru::math::Rect> findWidgetRect(WidgetId id) const noexcept;
            [[nodiscard]] std::span<const UiDrawCommand> drawCommands() const noexcept;
            [[nodiscard]] std::string_view               commandText(const UiDrawCommand& command) const noexcept;

            [[nodiscard]] uint64_t             frameCount() const noexcept;
            [[nodiscard]] float                deltaSeconds() const noexcept;
            [[nodiscard]] uint32_t             layoutNodeCount() const noexcept;
        };
    }
}
