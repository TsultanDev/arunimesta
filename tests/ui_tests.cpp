#include "test_harness.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

import aru.ui;
import aru.core;

namespace {
    using namespace aru::base;
    using namespace aru::math;
    using namespace aru::windowing;
    using namespace aru::ui;

    [[nodiscard]] bool approxRect(const Rect& a, const Rect& b, float eps = epsilon) noexcept {
        return approxEqual(a.x, b.x, eps) && approxEqual(a.y, b.y, eps) &&
               approxEqual(a.width, b.width, eps) && approxEqual(a.height, b.height, eps);
    }

    [[nodiscard]] bool approxVec2(const Vec2& a, const Vec2& b, float eps = epsilon) noexcept {
        return approxEqual(a.x, b.x, eps) && approxEqual(a.y, b.y, eps);
    }

    struct AddDeltaPayload {
        int32_t delta{0};
    };

    struct CommandCounterState {
        int32_t value{0};
    };

    Result<void> applyAddDelta(void* userState, const CommandPayload& payload) {
        if (userState == nullptr) {
            return makeUnexpected(ErrorCode::InvalidArgument, "Null state.");
        }
        const auto unpacked = unpackCommandPayload<AddDeltaPayload>(payload);
        if (!unpacked.has_value()) {
            return makeUnexpected(ErrorCode::InvalidArgument, "Payload mismatch.");
        }
        static_cast<CommandCounterState*>(userState)->value += unpacked->delta;
        return {};
    }

    Result<void> undoAddDelta(void* userState, const CommandPayload& payload) {
        if (userState == nullptr) {
            return makeUnexpected(ErrorCode::InvalidArgument, "Null state.");
        }
        const auto unpacked = unpackCommandPayload<AddDeltaPayload>(payload);
        if (!unpacked.has_value()) {
            return makeUnexpected(ErrorCode::InvalidArgument, "Payload mismatch.");
        }
        static_cast<CommandCounterState*>(userState)->value -= unpacked->delta;
        return {};
    }
}

static_assert(PinnedDataClass<UiContext>);
static_assert(!std::is_polymorphic_v<WidgetId>);
static_assert(!std::is_polymorphic_v<Color>);
static_assert(!std::is_polymorphic_v<UiDrawCommand>);
static_assert(!std::is_polymorphic_v<TextMetrics>);
static_assert(!std::is_polymorphic_v<ThemeTokens>);
static_assert(!std::is_polymorphic_v<SizeSpec>);
static_assert(!std::is_polymorphic_v<LayoutNodeDesc>);
static_assert(!std::is_polymorphic_v<LayoutNode>);
static_assert(!std::is_polymorphic_v<LayoutTree>);
static_assert(!std::is_polymorphic_v<CommandPayload>);
static_assert(!std::is_polymorphic_v<Command>);
static_assert(!std::is_polymorphic_v<CommandHandler>);
static_assert(!std::is_polymorphic_v<CommandHistory>);
static_assert(!std::is_polymorphic_v<UiContext>);
static_assert(!std::is_polymorphic_v<aru::ui::handle::UiContext>);

ARU_TEST("ui.WidgetId and TextMetrics") {
    constexpr WidgetId idA1 = makeWidgetId("btn");
    constexpr WidgetId idA2 = makeWidgetId("btn");
    ARU_EXPECT(idA1.isValid());
    ARU_EXPECT_EQ(idA1, idA2);

    constexpr WidgetId scopeA = makeWidgetId("panelA");
    constexpr WidgetId scopeB = makeWidgetId("panelB");
    constexpr WidgetId btnInA = makeWidgetId("btn", scopeA);
    constexpr WidgetId btnInB = makeWidgetId("btn", scopeB);
    ARU_EXPECT(scopeA.isValid());
    ARU_EXPECT(scopeB.isValid());
    ARU_EXPECT(btnInA.isValid());
    ARU_EXPECT(btnInB.isValid());
    ARU_EXPECT(btnInA != btnInB);
    ARU_EXPECT(btnInA != idA1);

    // Empty label preserves scope.
    ARU_EXPECT(!makeWidgetId("").isValid());
    ARU_EXPECT_EQ(makeWidgetId("", scopeA), scopeA);

    // combineWidgetId determinism and uniqueness.
    constexpr WidgetId c0 = combineWidgetId(scopeA, 1u);
    constexpr WidgetId c1 = combineWidgetId(scopeA, 2u);
    ARU_EXPECT(c0.isValid());
    ARU_EXPECT(c1.isValid());
    ARU_EXPECT_EQ(c0, combineWidgetId(scopeA, 1u));
    ARU_EXPECT(c0 != c1);
    ARU_EXPECT(combineWidgetId({}, 42u).isValid());

    // TextMetrics single-line, multi-line, CRLF, and empty.
    constexpr TextMetrics metrics{8.0f, 16.0f};
    ARU_EXPECT_EQ(metrics.measureText(""), (Vec2{0.0f, 0.0f}));
    ARU_EXPECT_EQ(metrics.measureText("Hello"), (Vec2{40.0f, 16.0f}));
    ARU_EXPECT_EQ(metrics.measureText("Hi\nWorld!\nOk"), (Vec2{48.0f, 48.0f}));
    ARU_EXPECT_EQ(metrics.measureText("AB\r\nCDEF"), (Vec2{32.0f, 32.0f}));
}

ARU_TEST("ui.LayoutTree 2-pass solver") {
    // Row: padding, gap, Fixed, Fraction, Fit, weighted Fill.
    {
        LayoutTree tree{};
        LayoutNodeDesc rootDesc{};
        rootDesc.id        = makeWidgetId("rowRoot");
        rootDesc.direction = LayoutDirection::Row;
        rootDesc.padding   = EdgeInsets::symmetric(10.0f, 5.0f);
        rootDesc.gap       = 10.0f;
        tree.beginNode(rootDesc);

        // inner = 480x190, 4 children => 3 gaps = 30 => usableMain = 450
        const uint32_t cFixed = tree.addLeaf({.id = makeWidgetId("fixed"), .width = SizeSpec::fixed(50.0f), .height = SizeSpec::fill()});
        const uint32_t cFrac  = tree.addLeaf({.id = makeWidgetId("frac"), .width = SizeSpec::fraction(0.2f), .height = SizeSpec::fill()});
        const uint32_t cFit   = tree.addLeaf({.id = makeWidgetId("fit"), .width = SizeSpec::fit(), .height = SizeSpec::fill()}, {40.0f, 20.0f});
        const uint32_t cFill1 = tree.addLeaf({.id = makeWidgetId("fill1"), .width = SizeSpec::fill(1.0f), .height = SizeSpec::fill()});
        const uint32_t cFill2 = tree.addLeaf({.id = makeWidgetId("fill2"), .width = SizeSpec::fill(2.0f), .height = SizeSpec::fill()});
        tree.endNode();

        // Wait: 5 children => 4 gaps = 40 => usableMain = 440.
        // frac = 0.2 * 440 = 88, fixed = 50, fit = 40 => remaining = 440 - 178 = 262.
        tree.solve({0.0f, 0.0f, 500.0f, 200.0f});

        ARU_EXPECT(approxRect(tree.node(cFixed)->computedRect, Rect{10.0f, 5.0f, 50.0f, 190.0f}));
        ARU_EXPECT(approxRect(tree.node(cFrac)->computedRect, Rect{70.0f, 5.0f, 88.0f, 190.0f}));
        ARU_EXPECT(approxRect(tree.node(cFit)->computedRect, Rect{168.0f, 5.0f, 40.0f, 190.0f}));
        ARU_EXPECT(approxEqual(tree.node(cFill1)->computedRect.width, 262.0f / 3.0f, 1.0e-3f));
        ARU_EXPECT(approxEqual(tree.node(cFill2)->computedRect.width, 524.0f / 3.0f, 1.0e-3f));
        ARU_EXPECT(approxEqual(tree.node(cFill2)->computedRect.right(), 490.0f, 1.0e-3f));
    }

    // Water-fill redistribution hitting maxSize and minSize.
    {
        LayoutTree tree{};
        tree.beginNode({.id = makeWidgetId("waterMax"), .direction = LayoutDirection::Row});
        const uint32_t a = tree.addLeaf({.id = makeWidgetId("a"), .width = SizeSpec::fill(1.0f, 0.0f, 50.0f), .height = SizeSpec::fill()});
        const uint32_t b = tree.addLeaf({.id = makeWidgetId("b"), .width = SizeSpec::fill(1.0f), .height = SizeSpec::fill()});
        tree.endNode();
        tree.solve({0.0f, 0.0f, 400.0f, 100.0f});
        ARU_EXPECT(approxRect(tree.node(a)->computedRect, Rect{0.0f, 0.0f, 50.0f, 100.0f}));
        ARU_EXPECT(approxRect(tree.node(b)->computedRect, Rect{50.0f, 0.0f, 350.0f, 100.0f}));
    }

    {
        LayoutTree tree{};
        tree.beginNode({.id = makeWidgetId("waterMin"), .direction = LayoutDirection::Column});
        const uint32_t a = tree.addLeaf({.id = makeWidgetId("a"), .width = SizeSpec::fill(), .height = SizeSpec::fill(1.0f, 150.0f, 1000.0f)});
        const uint32_t b = tree.addLeaf({.id = makeWidgetId("b"), .width = SizeSpec::fill(), .height = SizeSpec::fill(1.0f)});
        const uint32_t c = tree.addLeaf({.id = makeWidgetId("c"), .width = SizeSpec::fill(), .height = SizeSpec::fill(2.0f)});
        tree.endNode();
        tree.solve({0.0f, 0.0f, 120.0f, 300.0f});
        ARU_EXPECT(approxRect(tree.node(a)->computedRect, Rect{0.0f, 0.0f, 120.0f, 150.0f}));
        ARU_EXPECT(approxRect(tree.node(b)->computedRect, Rect{0.0f, 150.0f, 120.0f, 50.0f}));
        ARU_EXPECT(approxRect(tree.node(c)->computedRect, Rect{0.0f, 200.0f, 120.0f, 100.0f}));
    }

    // crossAlign: Start, Center, End, Stretch.
    {
        const auto runCross = [](LayoutAlign align) -> Rect {
            LayoutTree tree{};
            tree.beginNode({.id = makeWidgetId("crossRoot"), .direction = LayoutDirection::Column, .crossAlign = align});
            const uint32_t child = tree.addLeaf({.id = makeWidgetId("child"), .width = SizeSpec::fixed(40.0f), .height = SizeSpec::fixed(20.0f)});
            tree.endNode();
            tree.solve({10.0f, 20.0f, 200.0f, 100.0f});
            return tree.node(child)->computedRect;
        };

        ARU_EXPECT(approxRect(runCross(LayoutAlign::Start), Rect{10.0f, 20.0f, 40.0f, 20.0f}));
        ARU_EXPECT(approxRect(runCross(LayoutAlign::Center), Rect{90.0f, 20.0f, 40.0f, 20.0f}));
        ARU_EXPECT(approxRect(runCross(LayoutAlign::End), Rect{170.0f, 20.0f, 40.0f, 20.0f}));

        LayoutTree stretchTree{};
        stretchTree.beginNode({.id = makeWidgetId("stretchRoot"), .direction = LayoutDirection::Column, .crossAlign = LayoutAlign::Stretch});
        const uint32_t stretched = stretchTree.addLeaf({.id = makeWidgetId("sChild"), .width = SizeSpec::fill(), .height = SizeSpec::fixed(20.0f)});
        stretchTree.endNode();
        stretchTree.solve({10.0f, 20.0f, 200.0f, 100.0f});
        ARU_EXPECT(approxRect(stretchTree.node(stretched)->computedRect, Rect{10.0f, 20.0f, 200.0f, 20.0f}));
    }

    // Nested hierarchical clipRect intersection exact coordinates.
    {
        LayoutTree tree{};
        tree.beginNode({.id = makeWidgetId("outer"), .direction = LayoutDirection::Row, .padding = EdgeInsets{20.0f, 10.0f, 0.0f, 0.0f}, .clipsChildren = true});
        const uint32_t mid = tree.beginNode({.id = makeWidgetId("mid"), .direction = LayoutDirection::Row, .width = SizeSpec::fixed(100.0f), .height = SizeSpec::fixed(80.0f), .padding = EdgeInsets{30.0f, 20.0f, 0.0f, 0.0f}, .clipsChildren = true});
        const uint32_t leaf = tree.addLeaf({.id = makeWidgetId("leaf"), .width = SizeSpec::fixed(120.0f), .height = SizeSpec::fixed(90.0f), .clipsChildren = true});
        tree.endNode();
        tree.endNode();

        tree.solve({0.0f, 0.0f, 100.0f, 70.0f});
        // outer rect & clip: [0,0,100,70]
        // mid rect: [20,10,100,80], clip: [20,10,80,60]
        // leaf rect: [50,30,120,90], clip: [50,30,50,40]
        ARU_EXPECT(approxRect(tree.node(mid)->computedRect, Rect{20.0f, 10.0f, 100.0f, 80.0f}));
        ARU_EXPECT(approxRect(tree.node(mid)->clipRect, Rect{20.0f, 10.0f, 80.0f, 60.0f}));
        ARU_EXPECT(approxRect(tree.node(leaf)->computedRect, Rect{50.0f, 30.0f, 120.0f, 90.0f}));
        ARU_EXPECT(approxRect(tree.node(leaf)->clipRect, Rect{50.0f, 30.0f, 50.0f, 40.0f}));
    }
}

ARU_TEST("ui.CommandHistory transactional Undo/Redo") {
    CommandCounterState state{};
    CommandHistory      history{2u};

    constexpr CommandTypeId addType = 100u;

    const auto nullApply = history.registerHandler({addType, nullptr, undoAddDelta, &state});
    ARU_EXPECT(!nullApply.has_value());
    if (!nullApply.has_value()) {
        ARU_EXPECT_EQ(nullApply.error().code, ErrorCode::InvalidArgument);
    }

    const auto nullUndo = history.registerHandler({addType, applyAddDelta, nullptr, &state});
    ARU_EXPECT(!nullUndo.has_value());
    if (!nullUndo.has_value()) {
        ARU_EXPECT_EQ(nullUndo.error().code, ErrorCode::InvalidArgument);
    }

    const auto missing = history.execute({addType, "beforeRegister", packCommandPayload(AddDeltaPayload{5})});
    ARU_EXPECT(!missing.has_value());
    if (!missing.has_value()) {
        ARU_EXPECT_EQ(missing.error().code, ErrorCode::NotFound);
    }

    const auto regOk = history.registerHandler({addType, applyAddDelta, undoAddDelta, &state});
    ARU_EXPECT(regOk.has_value());

    const auto dup = history.registerHandler({addType, applyAddDelta, undoAddDelta, &state});
    ARU_EXPECT(!dup.has_value());
    if (!dup.has_value()) {
        ARU_EXPECT_EQ(dup.error().code, ErrorCode::AlreadyExists);
    }

    // unpackCommandPayload size mismatch returns nullopt.
    const CommandPayload wrongPayload = packCommandPayload(int64_t{42});
    ARU_EXPECT(!unpackCommandPayload<AddDeltaPayload>(wrongPayload).has_value());

    // Empty undo/redo returns false value.
    const auto emptyUndo = history.undo();
    ARU_EXPECT(emptyUndo.has_value() && !emptyUndo.value());
    const auto emptyRedo = history.redo();
    ARU_EXPECT(emptyRedo.has_value() && !emptyRedo.value());

    // execute -> undo -> redo
    ARU_EXPECT(history.execute({addType, "add5", packCommandPayload(AddDeltaPayload{5})}).has_value());
    ARU_EXPECT_EQ(state.value, 5);
    ARU_EXPECT(history.canUndo());
    ARU_EXPECT(!history.canRedo());
    ARU_EXPECT_EQ(history.undoCount(), static_cast<size_t>(1u));
    ARU_EXPECT_EQ(history.lastUndoLabel(), std::string_view{"add5"});

    const auto undo1 = history.undo();
    ARU_EXPECT(undo1.has_value() && undo1.value());
    ARU_EXPECT_EQ(state.value, 0);
    ARU_EXPECT(!history.canUndo());
    ARU_EXPECT(history.canRedo());
    ARU_EXPECT_EQ(history.lastRedoLabel(), std::string_view{"add5"});

    const auto redo1 = history.redo();
    ARU_EXPECT(redo1.has_value() && redo1.value());
    ARU_EXPECT_EQ(state.value, 5);
    ARU_EXPECT(history.canUndo());
    ARU_EXPECT(!history.canRedo());

    // New execute truncates redo tail.
    ARU_EXPECT(history.execute({addType, "add3", packCommandPayload(AddDeltaPayload{3})}).has_value());
    ARU_EXPECT_EQ(state.value, 8);
    ARU_EXPECT(history.undo().has_value());
    ARU_EXPECT_EQ(state.value, 5);
    ARU_EXPECT_EQ(history.redoCount(), static_cast<size_t>(1u));
    ARU_EXPECT(history.execute({addType, "add10", packCommandPayload(AddDeltaPayload{10})}).has_value());
    ARU_EXPECT_EQ(state.value, 15);
    ARU_EXPECT_EQ(history.redoCount(), static_cast<size_t>(0u));
    ARU_EXPECT(!history.canRedo());

    // maxDepth == 2 eviction.
    ARU_EXPECT(history.execute({addType, "add1", packCommandPayload(AddDeltaPayload{1})}).has_value());
    ARU_EXPECT_EQ(state.value, 16);
    ARU_EXPECT_EQ(history.undoCount(), static_cast<size_t>(2u));
    ARU_EXPECT_EQ(history.lastUndoLabel(), std::string_view{"add1"});
    ARU_EXPECT(history.undo().value());
    ARU_EXPECT_EQ(state.value, 15);
    ARU_EXPECT_EQ(history.lastUndoLabel(), std::string_view{"add10"});
    ARU_EXPECT(history.undo().value());
    ARU_EXPECT_EQ(state.value, 5);
    ARU_EXPECT(!history.canUndo());

    // maxDepth == 0u applies command without retaining undo history.
    CommandCounterState zeroState{};
    CommandHistory      zeroHistory{0u};
    ARU_EXPECT(zeroHistory.registerHandler({addType, applyAddDelta, undoAddDelta, &zeroState}).has_value());
    ARU_EXPECT(zeroHistory.execute({addType, "ephemeral", packCommandPayload(AddDeltaPayload{7})}).has_value());
    ARU_EXPECT_EQ(zeroState.value, 7);
    ARU_EXPECT(!zeroHistory.canUndo());
    ARU_EXPECT_EQ(zeroHistory.undoCount(), static_cast<size_t>(0u));
    ARU_EXPECT(zeroHistory.undo().has_value() && !zeroHistory.undo().value());
}

ARU_TEST("ui.ThemeTokens skin swap") {
    auto captureCommands = [](const ThemeTokens& theme) -> std::vector<UiDrawCommand> {
        auto ownerResult = createUiContext(theme);
        if (!ownerResult.has_value()) {
            return {};
        }
        UiContextOwner    owner = std::move(ownerResult.value());
        aru::ui::handle::UiContext ui{*owner};

        ui.beginFrame({0.0f, 0.0f, 640.0f, 480.0f}, 0.016f);
        beginPanel(ui, "main", {.padding = EdgeInsets::uniform(12.0f), .gap = 8.0f});
        (void)button(ui, "Apply");
        endPanel(ui);
        ui.endFrame();

        const auto cmds = ui.drawCommands();
        return std::vector<UiDrawCommand>(cmds.begin(), cmds.end());
    };

    const auto wireCmds = captureCommands(wireframeNeutralTheme());
    const auto darkCmds = captureCommands(darkDefaultTheme());

    ARU_EXPECT(!wireCmds.empty());
    ARU_EXPECT_EQ(wireCmds.size(), darkCmds.size());

    bool foundColorDifference = false;
    for (size_t i = 0u; i < wireCmds.size() && i < darkCmds.size(); ++i) {
        ARU_EXPECT(approxRect(wireCmds[i].bounds, darkCmds[i].bounds));
        ARU_EXPECT(approxRect(wireCmds[i].clipRect, darkCmds[i].clipRect));
        if (wireCmds[i].color != darkCmds[i].color) {
            foundColorDifference = true;
        }
    }
    ARU_EXPECT(foundColorDifference);
}

ARU_TEST("ui.Widgets headless interaction") {
    auto ownerResult = createUiContext(wireframeNeutralTheme());
    ARU_EXPECT(ownerResult.has_value());
    if (!ownerResult.has_value()) {
        return;
    }
    UiContextOwner    owner = std::move(ownerResult.value());
    aru::ui::handle::UiContext ui{*owner};

    const Rect viewport{0.0f, 0.0f, 800.0f, 600.0f};
    const std::array<std::string_view, 3> tabLabels{"Scene", "Assets", "Stats"};

    bool     toggleVal = false;
    float    sliderVal = 0.0f;
    float    splitRatio = 0.5f;
    uint32_t activeTab = 0u;
    bool     btnClicked = false;
    ViewportSlotResult vpResult{};

    const auto buildFrame = [&](std::span<const Event> events) {
        ui.feedEvents(events);
        ui.beginFrame(viewport, 0.016f);
        beginPanel(ui, "root", {.padding = EdgeInsets::uniform(8.0f), .gap = 6.0f});
        btnClicked = button(ui, "Run").clicked;
        (void)toggle(ui, "Wireframe", toggleVal);
        (void)sliderFloat(ui, "Exposure", sliderVal, 0.0f, 10.0f);
        beginPanel(ui, "splitRow", {.direction = LayoutDirection::Row, .height = SizeSpec::fixed(40.0f)});
        (void)splitter(ui, "Split", LayoutDirection::Row, splitRatio, 0.2f, 0.8f);
        endPanel(ui);
        (void)tabBar(ui, "Tabs", tabLabels, activeTab);
        vpResult = viewportSlot(ui, "MainVP", 987654321ull, SizeSpec::fill(), SizeSpec::fixed(200.0f));
        endPanel(ui);
        ui.endFrame();
    };

    // Frame 1: populate layout cache.
    buildFrame({});

    const WidgetId rootScope  = makeWidgetId("root");
    const WidgetId splitScope = makeWidgetId("splitRow", rootScope);
    const WidgetId btnId      = makeWidgetId("Run", rootScope);
    const WidgetId tglId      = makeWidgetId("Wireframe", rootScope);
    const WidgetId sldId      = makeWidgetId("Exposure", rootScope);
    const WidgetId splId      = makeWidgetId("Split", splitScope);
    const WidgetId tabsId     = makeWidgetId("Tabs", rootScope);
    const WidgetId tab1Id     = combineWidgetId(tabsId, 2u);
    const WidgetId vpId       = makeWidgetId("MainVP", rootScope);

    const auto btnRect  = ui.findWidgetRect(btnId);
    const auto tglRect  = ui.findWidgetRect(tglId);
    const auto sldRect  = ui.findWidgetRect(sldId);
    const auto splRect  = ui.findWidgetRect(splId);
    const auto tab1Rect = ui.findWidgetRect(tab1Id);
    const auto vpRect   = ui.findWidgetRect(vpId);

    ARU_EXPECT(btnRect.has_value() && !btnRect->empty());
    ARU_EXPECT(tglRect.has_value() && !tglRect->empty());
    ARU_EXPECT(sldRect.has_value() && !sldRect->empty());
    ARU_EXPECT(splRect.has_value() && !splRect->empty());
    ARU_EXPECT(tab1Rect.has_value() && !tab1Rect->empty());
    ARU_EXPECT(vpRect.has_value() && !vpRect->empty());
    if (!btnRect || !tglRect || !sldRect || !splRect || !tab1Rect || !vpRect) {
        return;
    }

    // Button click.
    const Vec2 btnCenter = btnRect->center();
    const std::array<Event, 2> btnPress{{
        {.type = EventType::MouseMoved, .mouseX = static_cast<int32_t>(btnCenter.x), .mouseY = static_cast<int32_t>(btnCenter.y)},
        {.type = EventType::MouseButtonDown, .mouseButton = MouseButton::Left}
    }};
    buildFrame(btnPress);
    ARU_EXPECT(!btnClicked);

    const std::array<Event, 1> btnRelease{{{.type = EventType::MouseButtonUp, .mouseButton = MouseButton::Left}}};
    buildFrame(btnRelease);
    ARU_EXPECT(btnClicked);

    // Toggle flip.
    const Vec2 tglCenter = tglRect->center();
    const std::array<Event, 2> tglPress{{
        {.type = EventType::MouseMoved, .mouseX = static_cast<int32_t>(tglCenter.x), .mouseY = static_cast<int32_t>(tglCenter.y)},
        {.type = EventType::MouseButtonDown, .mouseButton = MouseButton::Left}
    }};
    buildFrame(tglPress);
    const std::array<Event, 1> tglRelease{{{.type = EventType::MouseButtonUp, .mouseButton = MouseButton::Left}}};
    buildFrame(tglRelease);
    ARU_EXPECT(toggleVal);

    // Slider drag & clamp.
    const Vec2 sldCenter = sldRect->center();
    const std::array<Event, 2> sldPress{{
        {.type = EventType::MouseMoved, .mouseX = static_cast<int32_t>(sldCenter.x), .mouseY = static_cast<int32_t>(sldCenter.y)},
        {.type = EventType::MouseButtonDown, .mouseButton = MouseButton::Left}
    }};
    buildFrame(sldPress);
    const std::array<Event, 1> sldDragMax{{{.type = EventType::MouseMoved, .mouseX = static_cast<int32_t>(sldRect->right() + 200.0f), .mouseY = static_cast<int32_t>(sldCenter.y)}}};
    buildFrame(sldDragMax);
    ARU_EXPECT(approxEqual(sliderVal, 10.0f));
    const std::array<Event, 1> sldDragMin{{{.type = EventType::MouseMoved, .mouseX = static_cast<int32_t>(sldRect->x - 200.0f), .mouseY = static_cast<int32_t>(sldCenter.y)}}};
    buildFrame(sldDragMin);
    ARU_EXPECT(approxEqual(sliderVal, 0.0f));
    const std::array<Event, 1> sldRelease{{{.type = EventType::MouseButtonUp, .mouseButton = MouseButton::Left}}};
    buildFrame(sldRelease);

    // Splitter drag & retained state.
    const Vec2 splCenter = splRect->center();
    const auto splitRowRect = ui.findWidgetRect(splitScope);
    ARU_EXPECT(splitRowRect.has_value());
    const std::array<Event, 2> splPress{{
        {.type = EventType::MouseMoved, .mouseX = static_cast<int32_t>(splCenter.x), .mouseY = static_cast<int32_t>(splCenter.y)},
        {.type = EventType::MouseButtonDown, .mouseButton = MouseButton::Left}
    }};
    buildFrame(splPress);
    const int32_t targetX = static_cast<int32_t>(splitRowRect->x + splitRowRect->width * 0.75f);
    const std::array<Event, 1> splDrag{{{.type = EventType::MouseMoved, .mouseX = targetX, .mouseY = static_cast<int32_t>(splCenter.y)}}};
    buildFrame(splDrag);
    const std::array<Event, 1> splRelease{{{.type = EventType::MouseButtonUp, .mouseButton = MouseButton::Left}}};
    buildFrame(splRelease);
    const float expectedSplit = (static_cast<float>(targetX) - splitRowRect->x) / splitRowRect->width;
    ARU_EXPECT(approxEqual(splitRatio, expectedSplit, 1.0e-3f));
    splitRatio = 0.25f;
    buildFrame({});
    ARU_EXPECT(approxEqual(splitRatio, expectedSplit, 1.0e-3f));

    // TabBar switch & retained state.
    const Vec2 tab1Center = tab1Rect->center();
    const std::array<Event, 2> tabPress{{
        {.type = EventType::MouseMoved, .mouseX = static_cast<int32_t>(tab1Center.x), .mouseY = static_cast<int32_t>(tab1Center.y)},
        {.type = EventType::MouseButtonDown, .mouseButton = MouseButton::Left}
    }};
    buildFrame(tabPress);
    const std::array<Event, 1> tabRelease{{{.type = EventType::MouseButtonUp, .mouseButton = MouseButton::Left}}};
    buildFrame(tabRelease);
    ARU_EXPECT_EQ(activeTab, 1u);
    activeTab = 0u;
    buildFrame({});
    ARU_EXPECT_EQ(activeTab, 1u);

    // ViewportSlot emits ViewportTexture with handle ID and accurate localMousePos.
    const int32_t vpMouseX = static_cast<int32_t>(vpRect->x + 37.0f);
    const int32_t vpMouseY = static_cast<int32_t>(vpRect->y + 53.0f);
    const std::array<Event, 1> vpHover{{{.type = EventType::MouseMoved, .mouseX = vpMouseX, .mouseY = vpMouseY}}};
    buildFrame(vpHover);
    ARU_EXPECT(vpResult.hovered);
    ARU_EXPECT(approxVec2(vpResult.localMousePos, Vec2{static_cast<float>(vpMouseX) - vpRect->x, static_cast<float>(vpMouseY) - vpRect->y}));

    bool foundViewportCmd = false;
    for (const UiDrawCommand& cmd : ui.drawCommands()) {
        if (cmd.kind == DrawPrimitiveKind::ViewportTexture) {
            foundViewportCmd = true;
            ARU_EXPECT_EQ(cmd.resourceHandleId, 987654321ull);
            ARU_EXPECT(approxRect(cmd.bounds, *vpRect));
        }
    }
    ARU_EXPECT(foundViewportCmd);

    // Dedicated keyboard focus wrap-around (Tab / Shift+Tab) + Enter/Space button activation.
    auto kbOwnerRes = createUiContext(wireframeNeutralTheme());
    ARU_EXPECT(kbOwnerRes.has_value());
    if (!kbOwnerRes.has_value()) {
        return;
    }
    UiContextOwner    kbOwner = std::move(kbOwnerRes.value());
    aru::ui::handle::UiContext kbUi{*kbOwner};

    bool firstClicked  = false;
    bool secondClicked = false;
    const auto buildKbFrame = [&](std::span<const Event> events) {
        kbUi.feedEvents(events);
        kbUi.beginFrame({0.0f, 0.0f, 400.0f, 200.0f}, 0.016f);
        firstClicked  = button(kbUi, "First").clicked;
        secondClicked = button(kbUi, "Second").clicked;
        kbUi.endFrame();
    };

    const WidgetId firstId  = makeWidgetId("First");
    const WidgetId secondId = makeWidgetId("Second");

    buildKbFrame({});
    const std::array<Event, 1> tabFwd{{{.type = EventType::KeyDown, .key = KeyCode::Tab}}};
    const std::array<Event, 1> tabBack{{{.type = EventType::KeyDown, .key = KeyCode::Tab, .modifiers = static_cast<KeyModifierFlagBits>(KeyModifier::Shift)}}};

    buildKbFrame(tabFwd);
    ARU_EXPECT_EQ(kbUi.focusedId(), firstId);
    buildKbFrame(tabFwd);
    ARU_EXPECT_EQ(kbUi.focusedId(), secondId);
    // Wrap forward: second -> first.
    buildKbFrame(tabFwd);
    ARU_EXPECT_EQ(kbUi.focusedId(), firstId);
    // Wrap backward: first -> second.
    buildKbFrame(tabBack);
    ARU_EXPECT_EQ(kbUi.focusedId(), secondId);

    // Enter activates Second; Space activates First.
    const std::array<Event, 2> pressEnter{{
        {.type = EventType::KeyDown, .key = KeyCode::Enter},
        {.type = EventType::KeyUp, .key = KeyCode::Enter}
    }};
    buildKbFrame(pressEnter);
    ARU_EXPECT(!firstClicked);
    ARU_EXPECT(secondClicked);

    buildKbFrame(tabBack);
    ARU_EXPECT_EQ(kbUi.focusedId(), firstId);
    const std::array<Event, 2> pressSpace{{
        {.type = EventType::KeyDown, .key = KeyCode::Space},
        {.type = EventType::KeyUp, .key = KeyCode::Space}
    }};
    buildKbFrame(pressSpace);
    ARU_EXPECT(firstClicked);
    ARU_EXPECT(!secondClicked);
}

ARU_TEST("ui.GraphCanvas pan, node drag, and bezier edge") {
    auto ownerResult = createUiContext(wireframeNeutralTheme());
    ARU_EXPECT(ownerResult.has_value());
    if (!ownerResult.has_value()) {
        return;
    }
    UiContextOwner    owner = std::move(ownerResult.value());
    aru::ui::handle::UiContext ui{*owner};

    const Rect viewport{0.0f, 0.0f, 800.0f, 600.0f};
    Vec2       nodePos{100.0f, 80.0f};
    GraphNodeResult nodeRes{};

    const auto buildFrame = [&](std::span<const Event> events) {
        ui.feedEvents(events);
        ui.beginFrame(viewport, 0.016f);
        beginGraphCanvas(ui, "graph", {.defaultPan = {0.0f, 0.0f}, .defaultZoom = 1.0f});
        nodeRes = graphNode(ui, "nodeA", "Node A", nodePos, {160.0f, 80.0f});
        graphEdge(ui, {260.0f, 120.0f}, {460.0f, 220.0f});
        endGraphCanvas(ui);
        ui.endFrame();
    };

    // Frame 1 caches canvas & node rects.
    buildFrame({});
    const WidgetId canvasId = makeWidgetId("graph");
    const auto     canvasRect = ui.findWidgetRect(canvasId);
    ARU_EXPECT(canvasRect.has_value());
    if (!canvasRect.has_value()) {
        return;
    }
    ARU_EXPECT(approxRect(*canvasRect, viewport));

    // Drag nodeA by (+40, +25).
    const Vec2 nodeCenter = nodeRes.screenRect.center();
    const std::array<Event, 2> pressNode{{
        {.type = EventType::MouseMoved, .mouseX = static_cast<int32_t>(nodeCenter.x), .mouseY = static_cast<int32_t>(nodeCenter.y)},
        {.type = EventType::MouseButtonDown, .mouseButton = MouseButton::Left}
    }};
    buildFrame(pressNode);
    const std::array<Event, 1> dragNode{{{.type = EventType::MouseMoved, .mouseX = static_cast<int32_t>(nodeCenter.x + 40.0f), .mouseY = static_cast<int32_t>(nodeCenter.y + 25.0f)}}};
    buildFrame(dragNode);
    ARU_EXPECT(nodeRes.dragged);
    ARU_EXPECT(approxVec2(nodePos, Vec2{140.0f, 105.0f}));
    const std::array<Event, 1> releaseNode{{{.type = EventType::MouseButtonUp, .mouseButton = MouseButton::Left}}};
    buildFrame(releaseNode);

    const Vec2 prePanScreenPos = nodeRes.screenRect.position();

    // Middle-mouse pan canvas by (+50, -30).
    const std::array<Event, 2> panStart{{
        {.type = EventType::MouseMoved, .mouseX = 400, .mouseY = 300},
        {.type = EventType::MouseButtonDown, .mouseButton = MouseButton::Middle}
    }};
    buildFrame(panStart);
    const std::array<Event, 1> panMove{{{.type = EventType::MouseMoved, .mouseX = 450, .mouseY = 270}}};
    buildFrame(panMove);
    const std::array<Event, 1> panEnd{{{.type = EventType::MouseButtonUp, .mouseButton = MouseButton::Middle}}};
    buildFrame(panEnd);

    ARU_EXPECT(approxVec2(nodeRes.screenRect.position(), prePanScreenPos + Vec2{50.0f, -30.0f}));

    bool foundEdge = false;
    for (const UiDrawCommand& cmd : ui.drawCommands()) {
        if (cmd.kind == DrawPrimitiveKind::BezierEdge) {
            foundEdge = true;
            ARU_EXPECT(approxRect(cmd.clipRect, *canvasRect));
        }
    }
    ARU_EXPECT(foundEdge);
}

ARU_TEST("ui.FrameRefreshHint policy") {
    auto ownerResult = createUiContext(wireframeNeutralTheme());
    ARU_EXPECT(ownerResult.has_value());
    if (!ownerResult.has_value()) {
        return;
    }
    UiContextOwner    owner = std::move(ownerResult.value());
    aru::ui::handle::UiContext ui{*owner};

    const Rect viewport{0.0f, 0.0f, 400.0f, 300.0f};
    const auto buildFrame = [&](std::span<const Event> events) {
        ui.feedEvents(events);
        ui.beginFrame(viewport, 0.016f);
        (void)button(ui, "Action");
        ui.endFrame();
    };

    // Frame 1 -> RedrawOnce.
    buildFrame({});
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::RedrawOnce);

    // Frame 2 (no events) -> Idle.
    buildFrame({});
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::Idle);

    // Frame 3 (mouse move) -> RedrawOnce.
    const auto btnRect = ui.findWidgetRect(makeWidgetId("Action"));
    ARU_EXPECT(btnRect.has_value());
    if (!btnRect.has_value()) {
        return;
    }
    const Vec2 center = btnRect->center();
    const std::array<Event, 1> moveEv{{{.type = EventType::MouseMoved, .mouseX = static_cast<int32_t>(center.x), .mouseY = static_cast<int32_t>(center.y)}}};
    buildFrame(moveEv);
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::RedrawOnce);

    // Active drag -> Continuous.
    const std::array<Event, 1> pressEv{{{.type = EventType::MouseButtonDown, .mouseButton = MouseButton::Left}}};
    buildFrame(pressEv);
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::Continuous);

    // Release -> RedrawOnce, next quiet frame -> Idle.
    const std::array<Event, 1> releaseEv{{{.type = EventType::MouseButtonUp, .mouseButton = MouseButton::Left}}};
    buildFrame(releaseEv);
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::RedrawOnce);
    buildFrame({});
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::Idle);

    // UiRefreshMode::Uncapped -> Continuous.
    ui.setRefreshMode(UiRefreshMode::Uncapped);
    buildFrame({});
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::Continuous);

    // Restore Auto -> RedrawOnce -> Idle.
    ui.setRefreshMode(UiRefreshMode::Auto);
    buildFrame({});
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::RedrawOnce);
    buildFrame({});
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::Idle);
}

int main() {
    return aru::test::runAllTests();
}
