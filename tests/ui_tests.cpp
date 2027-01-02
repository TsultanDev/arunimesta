#include "test_harness.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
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

static_assert(PinnedObject<UiContext>);
static_assert(!std::is_polymorphic_v<WidgetId>);
static_assert(!std::is_polymorphic_v<Color>);
static_assert(!std::is_polymorphic_v<UiDrawCommand>);
static_assert(!std::is_polymorphic_v<TextMetrics>);
static_assert(!std::is_polymorphic_v<ThemeTokens>);
static_assert(!std::is_polymorphic_v<CubicBezier>);
static_assert(!std::is_polymorphic_v<SpringConfig>);
static_assert(!std::is_polymorphic_v<SpringState>);
static_assert(!std::is_polymorphic_v<SpringVec2>);
static_assert(!std::is_polymorphic_v<SpringRect>);
static_assert(!std::is_polymorphic_v<SpringColor>);
static_assert(!std::is_polymorphic_v<TweenState>);
static_assert(!std::is_polymorphic_v<AnimationStore>);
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

ARU_TEST("ui.TextMetrics proportional measurement") {
    TextMetrics metrics{};
    metrics.charWidth       = 8.0f;
    metrics.lineHeight      = 16.0f;
    metrics.useProportional = true;
    metrics.asciiAdvances[static_cast<size_t>('i' - 0x20)] = 4.0f;
    metrics.asciiAdvances[static_cast<size_t>('W' - 0x20)] = 14.0f;

    ARU_EXPECT(approxEqual(metrics.advanceOf('i'), 4.0f));
    ARU_EXPECT(approxEqual(metrics.advanceOf('W'), 14.0f));
    // Unset ASCII entry and out-of-range bytes fall back to charWidth.
    ARU_EXPECT(approxEqual(metrics.advanceOf('a'), 8.0f));
    ARU_EXPECT(approxEqual(metrics.advanceOf('\t'), 8.0f));
    ARU_EXPECT(approxEqual(metrics.advanceOf(static_cast<char>(0x80)), 8.0f));

    // Empty, single-line, multi-line, and CR skipping.
    ARU_EXPECT(approxVec2(metrics.measureText(""), Vec2{0.0f, 0.0f}));
    ARU_EXPECT(approxVec2(metrics.measureText("iWa"), Vec2{26.0f, 16.0f}));
    ARU_EXPECT(approxVec2(metrics.measureText("i\rW"), Vec2{18.0f, 16.0f}));
    ARU_EXPECT(approxVec2(metrics.measureText("iW\nWai\r\na"), Vec2{26.0f, 48.0f}));

    // When useProportional is false, asciiAdvances are ignored.
    metrics.useProportional = false;
    ARU_EXPECT(approxVec2(metrics.measureText("iW"), Vec2{16.0f, 16.0f}));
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
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(btnCenter.x), .mouse_y = static_cast<int32_t>(btnCenter.y)},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(btnPress);
    ARU_EXPECT(!btnClicked);

    const std::array<Event, 1> btnRelease{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
    buildFrame(btnRelease);
    ARU_EXPECT(btnClicked);

    // Toggle flip.
    const Vec2 tglCenter = tglRect->center();
    const std::array<Event, 2> tglPress{{
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(tglCenter.x), .mouse_y = static_cast<int32_t>(tglCenter.y)},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(tglPress);
    const std::array<Event, 1> tglRelease{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
    buildFrame(tglRelease);
    ARU_EXPECT(toggleVal);

    // Slider drag & clamp.
    const Vec2 sldCenter = sldRect->center();
    const std::array<Event, 2> sldPress{{
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(sldCenter.x), .mouse_y = static_cast<int32_t>(sldCenter.y)},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(sldPress);
    const std::array<Event, 1> sldDragMax{{{.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(sldRect->right() + 200.0f), .mouse_y = static_cast<int32_t>(sldCenter.y)}}};
    buildFrame(sldDragMax);
    ARU_EXPECT(approxEqual(sliderVal, 10.0f));
    const std::array<Event, 1> sldDragMin{{{.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(sldRect->x - 200.0f), .mouse_y = static_cast<int32_t>(sldCenter.y)}}};
    buildFrame(sldDragMin);
    ARU_EXPECT(approxEqual(sliderVal, 0.0f));
    const std::array<Event, 1> sldRelease{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
    buildFrame(sldRelease);

    // Splitter drag & retained state.
    const Vec2 splCenter = splRect->center();
    const auto splitRowRect = ui.findWidgetRect(splitScope);
    ARU_EXPECT(splitRowRect.has_value());
    const std::array<Event, 2> splPress{{
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(splCenter.x), .mouse_y = static_cast<int32_t>(splCenter.y)},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(splPress);
    const int32_t targetX = static_cast<int32_t>(splitRowRect->x + splitRowRect->width * 0.75f);
    const std::array<Event, 1> splDrag{{{.type = EventType::MouseMoved, .mouse_x = targetX, .mouse_y = static_cast<int32_t>(splCenter.y)}}};
    buildFrame(splDrag);
    const std::array<Event, 1> splRelease{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
    buildFrame(splRelease);
    const float expectedSplit = (static_cast<float>(targetX) - splitRowRect->x) / splitRowRect->width;
    ARU_EXPECT(approxEqual(splitRatio, expectedSplit, 1.0e-3f));
    splitRatio = 0.25f;
    buildFrame({});
    ARU_EXPECT(approxEqual(splitRatio, expectedSplit, 1.0e-3f));

    // TabBar switch & retained state.
    const Vec2 tab1Center = tab1Rect->center();
    const std::array<Event, 2> tabPress{{
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(tab1Center.x), .mouse_y = static_cast<int32_t>(tab1Center.y)},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(tabPress);
    const std::array<Event, 1> tabRelease{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
    buildFrame(tabRelease);
    ARU_EXPECT_EQ(activeTab, 1u);
    activeTab = 0u;
    buildFrame({});
    ARU_EXPECT_EQ(activeTab, 1u);

    // ViewportSlot emits ViewportTexture with handle ID and accurate localMousePos.
    const int32_t vpMouseX = static_cast<int32_t>(vpRect->x + 37.0f);
    const int32_t vpMouseY = static_cast<int32_t>(vpRect->y + 53.0f);
    const std::array<Event, 1> vpHover{{{.type = EventType::MouseMoved, .mouse_x = vpMouseX, .mouse_y = vpMouseY}}};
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
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(nodeCenter.x), .mouse_y = static_cast<int32_t>(nodeCenter.y)},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(pressNode);
    const std::array<Event, 1> dragNode{{{.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(nodeCenter.x + 40.0f), .mouse_y = static_cast<int32_t>(nodeCenter.y + 25.0f)}}};
    buildFrame(dragNode);
    ARU_EXPECT(nodeRes.dragged);
    ARU_EXPECT(approxVec2(nodePos, Vec2{140.0f, 105.0f}));
    const std::array<Event, 1> releaseNode{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
    buildFrame(releaseNode);

    const Vec2 prePanScreenPos = nodeRes.screenRect.position();

    // Middle-mouse pan canvas by (+50, -30).
    const std::array<Event, 2> panStart{{
        {.type = EventType::MouseMoved, .mouse_x = 400, .mouse_y = 300},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Middle}
    }};
    buildFrame(panStart);
    const std::array<Event, 1> panMove{{{.type = EventType::MouseMoved, .mouse_x = 450, .mouse_y = 270}}};
    buildFrame(panMove);
    const std::array<Event, 1> panEnd{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Middle}}};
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
    ui.setReducedMotion(true);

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
    const std::array<Event, 1> moveEv{{{.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(center.x), .mouse_y = static_cast<int32_t>(center.y)}}};
    buildFrame(moveEv);
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::RedrawOnce);

    // Active drag -> Continuous.
    const std::array<Event, 1> pressEv{{{.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}}};
    buildFrame(pressEv);
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::Continuous);

    // Release -> RedrawOnce, next quiet frame -> Idle.
    const std::array<Event, 1> releaseEv{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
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

ARU_TEST("ui.MenuBar popup overlay, Z-order, click-through guard, and dismissal") {
    auto ownerResult = createUiContext(darkDefaultTheme());
    ARU_EXPECT(ownerResult.has_value());
    if (!ownerResult.has_value()) {
        return;
    }
    UiContextOwner             owner = std::move(ownerResult.value());
    aru::ui::handle::UiContext ui{*owner};

    const Rect   viewport{0.0f, 0.0f, 640.0f, 480.0f};
    bool         menuOpen      = false;
    bool         newClicked    = false;
    bool         exitClicked   = false;
    ButtonResult behindResult{};

    const auto findTextCommandIndex = [&](std::string_view needle) -> std::optional<size_t> {
        const auto cmds = ui.drawCommands();
        for (size_t i = 0u; i < cmds.size(); ++i) {
            if (cmds[i].kind == DrawPrimitiveKind::TextGlyph && ui.commandText(cmds[i]) == needle) {
                return i;
            }
        }
        return std::nullopt;
    };

    const auto buildFrame = [&](std::span<const Event> events) {
        menuOpen     = false;
        newClicked   = false;
        exitClicked  = false;
        behindResult = {};
        ui.feedEvents(events);
        ui.beginFrame(viewport, 0.016f);
        beginMenuBar(ui, "MainMenuBar");
        if (beginMenu(ui, "File")) {
            menuOpen    = true;
            newClicked  = menuItem(ui, "New");
            exitClicked = menuItem(ui, "Exit", "Ctrl+Q");
            endMenu(ui);
        }
        endMenuBar(ui);
        // Position BehindPopup directly underneath the "Exit" menu item (MenuBar=28, pad=4, New=24 -> y=56).
        spacer(ui, SizeSpec::fixed(1.0f), SizeSpec::fixed(28.0f));
        behindResult = button(ui, "BehindPopup", ButtonDesc{.width = SizeSpec::fill()});
        ui.endFrame();
    };

    // Frame 1: cache trigger and BehindPopup rects.
    buildFrame({});
    const WidgetId fileId   = makeWidgetId("File", makeWidgetId("MainMenuBar"));
    const WidgetId behindId = makeWidgetId("BehindPopup");
    const auto     fileRect = ui.findWidgetRect(fileId);
    const auto     behindRect = ui.findWidgetRect(behindId);
    ARU_EXPECT(fileRect.has_value() && !fileRect->empty());
    ARU_EXPECT(behindRect.has_value() && !behindRect->empty());
    if (!fileRect || !behindRect) {
        return;
    }

    // Frame 2: click File trigger -> popup opens and overlay items appear after deferred draws.
    const Vec2 fileCenter = fileRect->center();
    const std::array<Event, 2> openFileEv{{
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(fileCenter.x), .mouse_y = static_cast<int32_t>(fileCenter.y)},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(openFileEv);
    ARU_EXPECT(menuOpen);
    ARU_EXPECT(!newClicked);
    ARU_EXPECT(!exitClicked);

    const auto behindCmdIdx = findTextCommandIndex("BehindPopup");
    const auto newCmdIdx    = findTextCommandIndex("New");
    const auto exitCmdIdx   = findTextCommandIndex("Exit");
    ARU_EXPECT(behindCmdIdx.has_value());
    ARU_EXPECT(newCmdIdx.has_value());
    ARU_EXPECT(exitCmdIdx.has_value());
    if (!behindCmdIdx || !newCmdIdx || !exitCmdIdx) {
        return;
    }
    ARU_EXPECT(*newCmdIdx > *behindCmdIdx);
    ARU_EXPECT(*exitCmdIdx > *behindCmdIdx);

    const Rect exitTextRect   = ui.drawCommands()[*exitCmdIdx].bounds;
    const Vec2 exitCenter     = exitTextRect.center();
    ARU_EXPECT(behindRect->contains(exitCenter));

    // Frame 3: release mouse from File trigger; popup remains open.
    const std::array<Event, 1> releaseEv{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
    buildFrame(releaseEv);
    ARU_EXPECT(menuOpen);

    // Frame 4: press Left on "Exit" inside openMenuRect -> menuItem returns true, popup closes, no click-through!
    const std::array<Event, 2> clickExitDown{{
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(exitCenter.x), .mouse_y = static_cast<int32_t>(exitCenter.y)},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(clickExitDown);
    ARU_EXPECT(exitClicked);
    ARU_EXPECT(!behindResult.clicked);
    ARU_EXPECT(!behindResult.held);

    // Frame 5: release Left to complete the click on "Exit" -> popup stays closed and BehindPopup must NOT click!
    buildFrame(releaseEv);
    ARU_EXPECT(!menuOpen);
    ARU_EXPECT(!behindResult.clicked);

    // Re-open File menu -> click outside openMenuRect -> popup closes cleanly.
    buildFrame(openFileEv);
    ARU_EXPECT(menuOpen);
    buildFrame(releaseEv);
    ARU_EXPECT(menuOpen);
    const std::array<Event, 2> clickOutside{{
        {.type = EventType::MouseMoved, .mouse_x = 500, .mouse_y = 400},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(clickOutside);
    buildFrame(releaseEv);
    ARU_EXPECT(!menuOpen);

    // Re-open File menu -> Escape closes an open popup.
    buildFrame(openFileEv);
    ARU_EXPECT(menuOpen);
    buildFrame(releaseEv);
    ARU_EXPECT(menuOpen);
    const std::array<Event, 1> escapeEv{{{.type = EventType::KeyDown, .key = KeyCode::Escape}}};
    buildFrame(escapeEv);
    const std::array<Event, 1> escapeUp{{{.type = EventType::KeyUp, .key = KeyCode::Escape}}};
    buildFrame(escapeUp);
    ARU_EXPECT(!menuOpen);
}

ARU_TEST("ui.CollapsingHeader, SearchBox, SliderFloatRow, DotGrid, and colored GraphNode") {
    auto ownerResult = createUiContext(darkDefaultTheme());
    ARU_EXPECT(ownerResult.has_value());
    if (!ownerResult.has_value()) {
        return;
    }
    UiContextOwner             owner = std::move(ownerResult.value());
    aru::ui::handle::UiContext ui{*owner};

    const Rect        viewport{0.0f, 0.0f, 800.0f, 600.0f};
    const Color       customHeader = Color::fromRgba8(240, 100, 30, 255);
    bool              headerOpen   = true;
    std::string       searchText{};
    bool              searchChanged = false;
    float             gainValue     = 0.0f;
    bool              sliderChanged = false;
    Vec2              nodePos{40.0f, 40.0f};

    const auto buildFrame = [&](std::span<const Event> events) {
        ui.feedEvents(events);
        ui.beginFrame(viewport, 0.016f);
        (void)collapsingHeader(ui, "Section", headerOpen);
        searchChanged = searchBox(ui, "Search", "Type here...", searchText, 16u);
        sliderChanged = sliderFloatRow(ui, "Gain", gainValue, 0.0f, 10.0f, "5.00x");
        beginGraphCanvas(ui, "ColoredGraph", {.defaultPan = {0.0f, 0.0f}, .defaultZoom = 1.0f});
        const GraphNodeDesc nodeDesc{
            .headerColor          = customHeader,
            .useCustomHeaderColor = true,
            .hasInputPort         = true,
            .hasOutputPort        = true
        };
        (void)graphNode(ui, "coloredNode", "Custom", nodePos, {160.0f, 70.0f}, nodeDesc);
        endGraphCanvas(ui);
        ui.endFrame();
    };

    // Frame 1: cache rects and verify DotGrid, readout text, custom header color, and both ports.
    buildFrame({});

    const WidgetId headerId = makeWidgetId("Section");
    const WidgetId searchId = makeWidgetId("Search");
    const WidgetId trackId  = combineWidgetId(makeWidgetId("Gain"), 1u);

    const auto headerRect = ui.findWidgetRect(headerId);
    const auto searchRect = ui.findWidgetRect(searchId);
    const auto trackRect  = ui.findWidgetRect(trackId);
    ARU_EXPECT(headerRect.has_value() && !headerRect->empty());
    ARU_EXPECT(searchRect.has_value() && !searchRect->empty());
    ARU_EXPECT(trackRect.has_value() && !trackRect->empty());
    if (!headerRect || !searchRect || !trackRect) {
        return;
    }

    bool     foundDotGrid      = false;
    bool     foundReadout      = false;
    bool     foundCustomHeader = false;
    uint32_t portBorderCount   = 0u;
    for (const UiDrawCommand& cmd : ui.drawCommands()) {
        if (cmd.kind == DrawPrimitiveKind::DotGrid) {
            foundDotGrid = true;
        }
        if (cmd.kind == DrawPrimitiveKind::TextGlyph && ui.commandText(cmd) == "5.00x") {
            foundReadout = true;
        }
        if (cmd.kind == DrawPrimitiveKind::GradientRoundedRect && cmd.color == customHeader) {
            foundCustomHeader = true;
        }
        if (cmd.kind == DrawPrimitiveKind::Border && cmd.color == customHeader && approxEqual(cmd.cornerRadius, ui.theme().radiusPill)) {
            ++portBorderCount;
        }
    }
    ARU_EXPECT(foundDotGrid);
    ARU_EXPECT(foundReadout);
    ARU_EXPECT(foundCustomHeader);
    ARU_EXPECT_EQ(portBorderCount, 2u);

    // CollapsingHeader toggles closed -> open on click.
    const Vec2 headerCenter = headerRect->center();
    const std::array<Event, 2> headerDown{{
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(headerCenter.x), .mouse_y = static_cast<int32_t>(headerCenter.y)},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    const std::array<Event, 1> mouseUp{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
    buildFrame(headerDown);
    buildFrame(mouseUp);
    ARU_EXPECT(!headerOpen);
    buildFrame(headerDown);
    buildFrame(mouseUp);
    ARU_EXPECT(headerOpen);

    // SearchBox focus, TextInput ('a', 'b'), ignore control chars outside 0x20..0x7E, Backspace, Escape.
    const Vec2 searchCenter = searchRect->center();
    const std::array<Event, 2> searchDown{{
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(searchCenter.x), .mouse_y = static_cast<int32_t>(searchCenter.y)},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(searchDown);
    buildFrame(mouseUp);
    ARU_EXPECT_EQ(ui.focusedId(), searchId);

    const std::array<Event, 5> textEvents{{
        {.type = EventType::TextInput, .codepoint = 0x01u},
        {.type = EventType::TextInput, .codepoint = static_cast<uint32_t>('a')},
        {.type = EventType::TextInput, .codepoint = 0x1Fu},
        {.type = EventType::TextInput, .codepoint = static_cast<uint32_t>('b')},
        {.type = EventType::TextInput, .codepoint = 0x7Fu}
    }};
    buildFrame(textEvents);
    ARU_EXPECT(searchChanged);
    ARU_EXPECT_EQ(searchText, std::string_view{"ab"});

    const std::array<Event, 2> backspaceEv{{
        {.type = EventType::KeyDown, .key = KeyCode::Backspace},
        {.type = EventType::KeyUp, .key = KeyCode::Backspace}
    }};
    buildFrame(backspaceEv);
    ARU_EXPECT(searchChanged);
    ARU_EXPECT_EQ(searchText, std::string_view{"a"});

    const std::array<Event, 2> escapeEv{{
        {.type = EventType::KeyDown, .key = KeyCode::Escape},
        {.type = EventType::KeyUp, .key = KeyCode::Escape}
    }};
    buildFrame(escapeEv); // 1st Escape clears non-empty text
    ARU_EXPECT(searchText.empty());
    ARU_EXPECT(ui.focusedId() == searchId);
    buildFrame(escapeEv); // 2nd Escape releases focus
    ARU_EXPECT(!ui.focusedId().isValid());

    // SliderFloatRow click/drag updates value accurately.
    const Vec2 trackCenter = trackRect->center();
    const std::array<Event, 2> sliderDown{{
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(trackCenter.x), .mouse_y = static_cast<int32_t>(trackCenter.y)},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(sliderDown);
    ARU_EXPECT(sliderChanged);
    ARU_EXPECT(approxEqual(gainValue, 5.0f, 0.25f));

    const std::array<Event, 1> sliderDragMax{{
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(trackRect->right() + 100.0f), .mouse_y = static_cast<int32_t>(trackCenter.y)}
    }};
    buildFrame(sliderDragMax);
    ARU_EXPECT(approxEqual(gainValue, 10.0f));
    buildFrame(mouseUp);
}

ARU_TEST("ui.graphNode subtitle and clicked edge") {
    auto ownerResult = createUiContext(darkDefaultTheme());
    ARU_EXPECT(ownerResult.has_value());
    if (!ownerResult.has_value()) {
        return;
    }
    UiContextOwner             owner = std::move(ownerResult.value());
    aru::ui::handle::UiContext ui{*owner};

    const Rect      viewport{0.0f, 0.0f, 800.0f, 600.0f};
    Vec2            nodePos{120.0f, 90.0f};
    GraphNodeResult nodeRes{};

    const auto buildFrame = [&](std::span<const Event> events) {
        ui.feedEvents(events);
        ui.beginFrame(viewport, 0.016f);
        beginGraphCanvas(ui, "SubtitleGraph", {.defaultPan = {0.0f, 0.0f}, .defaultZoom = 1.0f});
        const GraphNodeDesc desc{
            .headerColor          = Color::fromRgba8(90, 160, 240, 255),
            .subtitle             = "Pyramid3D | 0.85",
            .useCustomHeaderColor = true,
            .hasInputPort         = true,
            .hasOutputPort        = true
        };
        nodeRes = graphNode(ui, "subNode", "RotateEntity", nodePos, {180.0f, 68.0f}, desc);
        endGraphCanvas(ui);
        ui.endFrame();
    };

    // Frame 1: cache canvas rect and verify subtitle TextGlyph is emitted.
    buildFrame({});
    bool foundSubtitle = false;
    for (const UiDrawCommand& cmd : ui.drawCommands()) {
        if (cmd.kind == DrawPrimitiveKind::TextGlyph &&
            ui.commandText(cmd).find("Pyramid3D | 0.85") != std::string_view::npos) {
            foundSubtitle = true;
            break;
        }
    }
    ARU_EXPECT(foundSubtitle);
    ARU_EXPECT(!nodeRes.clicked);

    // Click inside node bounds: clicked == true on press frame only.
    const Vec2 inside = nodeRes.screenRect.center();
    const std::array<Event, 2> pressInside{{
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(inside.x), .mouse_y = static_cast<int32_t>(inside.y)},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(pressInside);
    ARU_EXPECT(nodeRes.clicked);

    // Held frame (no press edge): clicked == false.
    const std::array<Event, 1> holdInside{{
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(inside.x + 1.0f), .mouse_y = static_cast<int32_t>(inside.y)}
    }};
    buildFrame(holdInside);
    ARU_EXPECT(!nodeRes.clicked);

    // Release frame: clicked == false.
    const std::array<Event, 1> releaseLeft{{
        {.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}
    }};
    buildFrame(releaseLeft);
    ARU_EXPECT(!nodeRes.clicked);

    // Click outside node bounds (inside canvas): clicked == false.
    const std::array<Event, 2> pressOutside{{
        {.type = EventType::MouseMoved, .mouse_x = 650, .mouse_y = 480},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(pressOutside);
    ARU_EXPECT(!nodeRes.clicked);
    buildFrame(releaseLeft);
    ARU_EXPECT(!nodeRes.clicked);
}

ARU_TEST("ui.pixelCanvas coordinate mapping, drag, and hover border") {
    auto ownerResult = createUiContext(darkDefaultTheme());
    ARU_EXPECT(ownerResult.has_value());
    if (!ownerResult.has_value()) {
        return;
    }
    UiContextOwner             owner = std::move(ownerResult.value());
    aru::ui::handle::UiContext ui{*owner};

    const Rect        viewport{0.0f, 0.0f, 400.0f, 300.0f};
    uint64_t          textureId = 777u;
    PixelCanvasResult canvasRes{};

    const auto buildFrame = [&](std::span<const Event> events) {
        ui.feedEvents(events);
        ui.beginFrame(viewport, 0.016f);
        canvasRes = pixelCanvas(ui, "TestPixelCanvas", textureId, 16u, 16u, SizeSpec::fixed(160.0f), SizeSpec::fixed(160.0f));
        ui.endFrame();
    };

    // Frame 1: cache bounds and verify ViewportTexture emitted with resourceHandleId == 777u.
    buildFrame({});
    const auto cachedRect = ui.findWidgetRect(makeWidgetId("TestPixelCanvas"));
    ARU_EXPECT(cachedRect.has_value());
    if (!cachedRect.has_value()) {
        return;
    }
    ARU_EXPECT(approxRect(*cachedRect, Rect{0.0f, 0.0f, 160.0f, 160.0f}));

    bool foundViewportTex = false;
    for (const UiDrawCommand& cmd : ui.drawCommands()) {
        if (cmd.kind == DrawPrimitiveKind::ViewportTexture && cmd.resourceHandleId == 777u) {
            foundViewportTex = true;
            ARU_EXPECT(approxRect(cmd.bounds, *cachedRect));
            break;
        }
    }
    ARU_EXPECT(foundViewportTex);

    // Hover inside cell (3, 5): cell size = 10x10 => center at (35, 55).
    const std::array<Event, 1> hoverCell{{
        {.type = EventType::MouseMoved, .mouse_x = 35, .mouse_y = 55}
    }};
    buildFrame(hoverCell);
    ARU_EXPECT(canvasRes.hovered);
    ARU_EXPECT(canvasRes.pixelValid);
    ARU_EXPECT_EQ(canvasRes.pixelX, 3u);
    ARU_EXPECT_EQ(canvasRes.pixelY, 5u);
    ARU_EXPECT(!canvasRes.pressed);
    ARU_EXPECT(!canvasRes.held);
    ARU_EXPECT(!canvasRes.released);

    bool foundHoverBorder = false;
    const Rect expectedCellRect{30.0f, 50.0f, 10.0f, 10.0f};
    for (const UiDrawCommand& cmd : ui.drawCommands()) {
        if (cmd.kind == DrawPrimitiveKind::Border &&
            cmd.color == ui.theme().accentHover &&
            approxRect(cmd.bounds, expectedCellRect)) {
            foundHoverBorder = true;
            break;
        }
    }
    ARU_EXPECT(foundHoverBorder);

    // Left-press inside cell (3, 5).
    const std::array<Event, 1> pressLeft{{
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    buildFrame(pressLeft);
    ARU_EXPECT(canvasRes.pressed);
    ARU_EXPECT(canvasRes.held);
    ARU_EXPECT(canvasRes.pixelValid);
    ARU_EXPECT_EQ(canvasRes.pixelX, 3u);
    ARU_EXPECT_EQ(canvasRes.pixelY, 5u);

    // Drag outside right/bottom edge while held -> clamped to (15, 15).
    const std::array<Event, 1> dragOutside{{
        {.type = EventType::MouseMoved, .mouse_x = 240, .mouse_y = 260}
    }};
    buildFrame(dragOutside);
    ARU_EXPECT(!canvasRes.hovered);
    ARU_EXPECT(!canvasRes.pressed);
    ARU_EXPECT(canvasRes.held);
    ARU_EXPECT(!canvasRes.released);
    ARU_EXPECT(canvasRes.pixelValid);
    ARU_EXPECT_EQ(canvasRes.pixelX, 15u);
    ARU_EXPECT_EQ(canvasRes.pixelY, 15u);

    // Release outside -> released == true, remains valid at clamped (15, 15).
    const std::array<Event, 1> releaseLeft{{
        {.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}
    }};
    buildFrame(releaseLeft);
    ARU_EXPECT(canvasRes.released);
    ARU_EXPECT(!canvasRes.held);
    ARU_EXPECT(canvasRes.pixelValid);
    ARU_EXPECT_EQ(canvasRes.pixelX, 15u);
    ARU_EXPECT_EQ(canvasRes.pixelY, 15u);

    // Verify textureHandleId == 0u omits ViewportTexture cleanly.
    textureId = 0u;
    buildFrame({});
    bool foundAnyViewportTex = false;
    for (const UiDrawCommand& cmd : ui.drawCommands()) {
        if (cmd.kind == DrawPrimitiveKind::ViewportTexture) {
            foundAnyViewportTex = true;
            break;
        }
    }
    ARU_EXPECT(!foundAnyViewportTex);
}

ARU_TEST("ui.UiIconId, UiFontStyle, and ThemeTokens fontMetrics") {
    static_assert(static_cast<uint32_t>(UiIconId::None) == 0u);
    static_assert(static_cast<uint32_t>(UiIconId::Creator) == 1u);
    static_assert(static_cast<uint32_t>(UiIconId::Check) == 31u);
    static_assert(static_cast<uint32_t>(UiFontStyle::Body) == 0u);
    static_assert(static_cast<uint32_t>(UiFontStyle::Heading) == 1u);
    static_assert(static_cast<uint32_t>(UiFontStyle::MonoSmall) == 2u);
    static_assert(static_cast<uint32_t>(DrawPrimitiveKind::GradientRoundedRect) == 7u);
    static_assert(static_cast<uint32_t>(DrawPrimitiveKind::SoftShadow) == 8u);
    static_assert(static_cast<uint32_t>(DrawPrimitiveKind::Icon) == 9u);

    const ThemeTokens theme = darkDefaultTheme();
    ARU_EXPECT_EQ(theme.fontMetrics(UiFontStyle::Body).charWidth, theme.fontUiBody.charWidth);
    ARU_EXPECT_EQ(theme.fontMetrics(UiFontStyle::Body).lineHeight, theme.fontUiBody.lineHeight);
    ARU_EXPECT_EQ(theme.fontMetrics(UiFontStyle::Heading).charWidth, theme.fontUiHeading.charWidth);
    ARU_EXPECT_EQ(theme.fontMetrics(UiFontStyle::Heading).lineHeight, theme.fontUiHeading.lineHeight);
    ARU_EXPECT_EQ(theme.fontMetrics(UiFontStyle::MonoSmall).charWidth, theme.fontMono.charWidth);
    ARU_EXPECT_EQ(theme.fontMetrics(UiFontStyle::MonoSmall).lineHeight, theme.fontMono.lineHeight);
    ARU_EXPECT(theme.fontMetrics(UiFontStyle::Heading).lineHeight > theme.fontMetrics(UiFontStyle::Body).lineHeight);
}

ARU_TEST("ui.polish primitives, segmentedControl, dropdown, scrollRegion, overlayPanel, tooltip, and badge") {
    auto ownerResult = createUiContext(darkDefaultTheme());
    ARU_EXPECT(ownerResult.has_value());
    if (!ownerResult.has_value()) {
        return;
    }
    UiContextOwner             owner = std::move(ownerResult.value());
    aru::ui::handle::UiContext ui{*owner};

    const Rect viewport{0.0f, 0.0f, 800.0f, 600.0f};
    const auto findTextCmd = [&](std::string_view needle) -> std::optional<size_t> {
        const auto cmds = ui.drawCommands();
        for (size_t i = 0u; i < cmds.size(); ++i) {
            if (cmds[i].kind == DrawPrimitiveKind::TextGlyph && ui.commandText(cmds[i]) == needle) {
                return i;
            }
        }
        return std::nullopt;
    };

    // 1. GradientRoundedRect, SoftShadow, Icon, Badge, and SegmentedControl click.
    {
        const std::array<std::string_view, 3> segLabels{"Alpha", "Beta", "Gamma"};
        const std::array<UiIconId, 3>         segIcons{UiIconId::Creator, UiIconId::Builder, UiIconId::Systems};
        uint32_t                              activeSeg = 0u;
        bool                                  segChanged = false;
        Vec2                                  nodePos{30.0f, 30.0f};

        const auto buildSegFrame = [&](std::span<const Event> events) {
            ui.feedEvents(events);
            ui.beginFrame(viewport, 0.016f);
            segChanged = segmentedControl(ui, "ModeSeg", segLabels, activeSeg, segIcons);
            icon(ui, UiIconId::Settings, 16.0f, ui.theme().accentPrimary);
            badge(ui, "NEW", ui.theme().statusOk, UiIconId::Check);
            beginGraphCanvas(ui, "PolishGraph", {.defaultPan = {0.0f, 0.0f}, .defaultZoom = 1.0f});
            (void)graphNode(ui, "pNode", "Node", nodePos, {160.0f, 68.0f}, GraphNodeDesc{.headerIcon = UiIconId::Play});
            endGraphCanvas(ui);
            ui.endFrame();
        };

        buildSegFrame({});
        bool foundGradient = false;
        bool foundShadow   = false;
        bool foundIcon     = false;
        bool foundBadgeTxt = false;
        for (const UiDrawCommand& cmd : ui.drawCommands()) {
            if (cmd.kind == DrawPrimitiveKind::GradientRoundedRect) {
                foundGradient = true;
            }
            if (cmd.kind == DrawPrimitiveKind::SoftShadow) {
                foundShadow = true;
            }
            if (cmd.kind == DrawPrimitiveKind::Icon) {
                foundIcon = true;
            }
            if (cmd.kind == DrawPrimitiveKind::TextGlyph &&
                cmd.fontStyle == UiFontStyle::MonoSmall &&
                ui.commandText(cmd) == "NEW") {
                foundBadgeTxt = true;
            }
        }
        ARU_EXPECT(foundGradient);
        ARU_EXPECT(foundShadow);
        ARU_EXPECT(foundIcon);
        ARU_EXPECT(foundBadgeTxt);

        const WidgetId segBetaId = combineWidgetId(makeWidgetId("ModeSeg"), 2u);
        const auto     betaRect  = ui.findWidgetRect(segBetaId);
        ARU_EXPECT(betaRect.has_value() && !betaRect->empty());
        if (betaRect.has_value()) {
            const Vec2 c = betaRect->center();
            const std::array<Event, 2> pressBeta{{
                {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(c.x), .mouse_y = static_cast<int32_t>(c.y)},
                {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
            }};
            buildSegFrame(pressBeta);
            const std::array<Event, 1> releaseBeta{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
            buildSegFrame(releaseBeta);
            ARU_EXPECT(segChanged);
            ARU_EXPECT_EQ(activeSeg, 1u);
        }
    }

    // 2. Dropdown: open popup -> overlayDraws populated -> select option -> closes; Escape closes popup.
    {
        auto ddOwnerRes = createUiContext(darkDefaultTheme());
        ARU_EXPECT(ddOwnerRes.has_value());
        if (!ddOwnerRes.has_value()) {
            return;
        }
        UiContextOwner             ddOwner = std::move(ddOwnerRes.value());
        aru::ui::handle::UiContext ddUi{*ddOwner};

        const std::array<std::string_view, 3> options{"Low", "Medium", "High"};
        uint32_t                              selectedIdx = 0u;
        bool                                  ddChanged   = false;

        const auto buildDdFrame = [&](std::span<const Event> events) {
            ddUi.feedEvents(events);
            ddUi.beginFrame(viewport, 0.016f);
            ddChanged = dropdown(ddUi, "Quality", options, selectedIdx, SizeSpec::fixed(160.0f));
            (void)button(ddUi, "BelowDD");
            ddUi.endFrame();
        };

        const auto findDdText = [&](std::string_view needle) -> std::optional<size_t> {
            const auto cmds = ddUi.drawCommands();
            for (size_t i = 0u; i < cmds.size(); ++i) {
                if (cmds[i].kind == DrawPrimitiveKind::TextGlyph && ddUi.commandText(cmds[i]) == needle) {
                    return i;
                }
            }
            return std::nullopt;
        };

        buildDdFrame({});
        const auto ddRect = ddUi.findWidgetRect(makeWidgetId("Quality"));
        ARU_EXPECT(ddRect.has_value() && !ddRect->empty());
        if (!ddRect.has_value()) {
            return;
        }
        ARU_EXPECT(!findDdText("High").has_value());

        const Vec2 ddCenter = ddRect->center();
        const std::array<Event, 2> openDd{{
            {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(ddCenter.x), .mouse_y = static_cast<int32_t>(ddCenter.y)},
            {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
        }};
        const std::array<Event, 1> mouseUp{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
        buildDdFrame(openDd);
        const auto belowIdx = findDdText("BelowDD");
        const auto highIdx  = findDdText("High");
        ARU_EXPECT(belowIdx.has_value());
        ARU_EXPECT(highIdx.has_value());
        // Overlay draws are appended after all base-layer deferred draws.
        if (belowIdx && highIdx) {
            ARU_EXPECT(*highIdx > *belowIdx);
        }
        const Rect highRect = highIdx.has_value() ? ddUi.drawCommands()[*highIdx].bounds : Rect{};
        buildDdFrame(mouseUp);
        ARU_EXPECT(findDdText("High").has_value());

        // Select "High" -> selectedIndex becomes 2 and popup closes.
        const Vec2 highCenter = highRect.center();
        const std::array<Event, 2> pickHigh{{
            {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(highCenter.x), .mouse_y = static_cast<int32_t>(highCenter.y)},
            {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
        }};
        buildDdFrame(pickHigh);
        ARU_EXPECT(ddChanged);
        ARU_EXPECT_EQ(selectedIdx, 2u);
        buildDdFrame(mouseUp);
        ARU_EXPECT(!findDdText("Medium").has_value());

        // Re-open dropdown -> Escape closes popup.
        buildDdFrame(openDd);
        ARU_EXPECT(findDdText("Medium").has_value());
        buildDdFrame(mouseUp);
        const std::array<Event, 1> escDown{{{.type = EventType::KeyDown, .key = KeyCode::Escape}}};
        const std::array<Event, 1> escUp{{{.type = EventType::KeyUp, .key = KeyCode::Escape}}};
        buildDdFrame(escDown);
        buildDdFrame(escUp);
        ARU_EXPECT(!findDdText("Medium").has_value());
    }

    // 3. ScrollRegion: mouse wheel shifts scrollY and child computedRect, clamped to [0, max(0, contentH - viewportH)].
    {
        auto scOwnerRes = createUiContext(darkDefaultTheme());
        ARU_EXPECT(scOwnerRes.has_value());
        if (!scOwnerRes.has_value()) {
            return;
        }
        UiContextOwner             scOwner = std::move(scOwnerRes.value());
        aru::ui::handle::UiContext scUi{*scOwner};
        scUi.setReducedMotion(true);

        const auto buildScrollFrame = [&](std::span<const Event> events) {
            scUi.feedEvents(events);
            scUi.beginFrame(Rect{0.0f, 0.0f, 300.0f, 200.0f}, 0.016f);
            beginScrollRegion(scUi, "ScrollBox", ScrollRegionDesc{
                .width   = SizeSpec::fixed(200.0f),
                .height  = SizeSpec::fixed(100.0f),
                .padding = {},
                .gap     = 0.0f
            });
            for (int i = 0; i < 6; ++i) {
                (void)button(scUi, "Item" + std::to_string(i));
            }
            endScrollRegion(scUi);
            scUi.endFrame();
        };

        // Frame 1: measure content (6 * 32 = 192px) vs viewport (100px) -> maxScroll = 92px.
        buildScrollFrame({});
        const WidgetId item0Id   = makeWidgetId("Item0", makeWidgetId("ScrollBox"));
        const WidgetId item5Id   = makeWidgetId("Item5", makeWidgetId("ScrollBox"));
        const auto     item0Init = scUi.findWidgetRect(item0Id);
        const auto     item5Init = scUi.findWidgetRect(item5Id);
        ARU_EXPECT(item0Init.has_value() && item5Init.has_value());
        if (!item0Init || !item5Init) {
            return;
        }
        const float contentH  = item5Init->bottom() - item0Init->y;
        const float maxScroll = (contentH > 100.0f) ? (contentH - 100.0f) : 0.0f;
        ARU_EXPECT(maxScroll > 0.0f);
        ARU_EXPECT(approxEqual(item0Init->y, 0.0f));

        // Wheel down by 1 notch (-1.0f) -> scrollY = 28.0f -> child shifts by -28.0f.
        const std::array<Event, 2> wheelDown1{{
            {.type = EventType::MouseMoved, .mouse_x = 40, .mouse_y = 40},
            {.type = EventType::MouseScrolled, .scroll_delta_y = -1.0f}
        }};
        buildScrollFrame(wheelDown1);
        const auto item0After1 = scUi.findWidgetRect(item0Id);
        ARU_EXPECT(item0After1.has_value());
        if (item0After1) {
            ARU_EXPECT(approxEqual(item0After1->y, -28.0f, 1.0e-2f));
        }

        // Huge wheel down -> clamped to maxScroll.
        const std::array<Event, 1> wheelDownMax{{{.type = EventType::MouseScrolled, .scroll_delta_y = -100.0f}}};
        buildScrollFrame(wheelDownMax);
        const auto item0Max = scUi.findWidgetRect(item0Id);
        ARU_EXPECT(item0Max.has_value());
        if (item0Max) {
            ARU_EXPECT(approxEqual(item0Max->y, -maxScroll, 1.0e-2f));
        }

        // Huge wheel up -> clamped to 0.
        const std::array<Event, 1> wheelUpMin{{{.type = EventType::MouseScrolled, .scroll_delta_y = 100.0f}}};
        buildScrollFrame(wheelUpMin);
        const auto item0Min = scUi.findWidgetRect(item0Id);
        ARU_EXPECT(item0Min.has_value());
        if (item0Min) {
            ARU_EXPECT(approxEqual(item0Min->y, 0.0f, 1.0e-2f));
        }
    }

    // 4. OverlayPanel: shouldCloseOverlay (Escape, click outside vs inside/anchor) and click-blocking.
    {
        auto ovOwnerRes = createUiContext(darkDefaultTheme());
        ARU_EXPECT(ovOwnerRes.has_value());
        if (!ovOwnerRes.has_value()) {
            return;
        }
        UiContextOwner             ovOwner = std::move(ovOwnerRes.value());
        aru::ui::handle::UiContext ovUi{*ovOwner};

        const Rect   overlayRect{0.0f, 0.0f, 200.0f, 120.0f};
        const Rect   anchorRect{210.0f, 0.0f, 40.0f, 30.0f};
        ButtonResult baseRes{};
        bool         closeOverlay = false;

        const auto buildOvFrame = [&](std::span<const Event> events) {
            ovUi.feedEvents(events);
            ovUi.beginFrame(viewport, 0.016f);
            baseRes = button(ovUi, "CoveredBaseBtn", ButtonDesc{.width = SizeSpec::fixed(180.0f)});
            beginOverlayPanel(ovUi, "ModalOverlay", overlayRect);
            label(ovUi, "OverlayContent");
            endOverlayPanel(ovUi);
            closeOverlay = shouldCloseOverlay(ovUi, overlayRect, anchorRect);
            ovUi.endFrame();
        };

        // Frame 1: registers overlay blocker for next frame.
        buildOvFrame({});
        ARU_EXPECT(!closeOverlay);

        // Pointer inside overlayRect -> base-layer hitTestWidget blocked and shouldCloseOverlay == false.
        const std::array<Event, 2> clickInsideOv{{
            {.type = EventType::MouseMoved, .mouse_x = 20, .mouse_y = 12},
            {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
        }};
        const std::array<Event, 1> mouseUp{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
        buildOvFrame(clickInsideOv);
        ARU_EXPECT(!baseRes.hovered);
        ARU_EXPECT(!baseRes.held);
        ARU_EXPECT(!closeOverlay);
        buildOvFrame(mouseUp);
        ARU_EXPECT(!baseRes.clicked);

        // Click inside anchorRect -> shouldCloseOverlay == false.
        const std::array<Event, 2> clickAnchor{{
            {.type = EventType::MouseMoved, .mouse_x = 225, .mouse_y = 15},
            {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
        }};
        buildOvFrame(clickAnchor);
        ARU_EXPECT(!closeOverlay);
        buildOvFrame(mouseUp);

        // Click outside both overlayRect and anchorRect -> shouldCloseOverlay == true.
        const std::array<Event, 2> clickOutside{{
            {.type = EventType::MouseMoved, .mouse_x = 500, .mouse_y = 400},
            {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
        }};
        buildOvFrame(clickOutside);
        ARU_EXPECT(closeOverlay);
        buildOvFrame(mouseUp);

        // Escape -> shouldCloseOverlay == true.
        const std::array<Event, 1> escEv{{{.type = EventType::KeyDown, .key = KeyCode::Escape}}};
        buildOvFrame(escEv);
        ARU_EXPECT(closeOverlay);
    }

    // 5. Tooltip: appears in overlayDraws (after base commands) with MonoSmall and clamped inside viewport.
    {
        const Rect smallVp{0.0f, 0.0f, 240.0f, 120.0f};
        const std::array<Event, 1> nearCorner{{{.type = EventType::MouseMoved, .mouse_x = 235, .mouse_y = 115}}};
        ui.feedEvents(nearCorner);
        ui.beginFrame(smallVp, 0.016f);
        label(ui, "BaseLabel");
        tooltip(ui, "ClampedTooltipMessage");
        ui.endFrame();

        const auto baseIdx = findTextCmd("BaseLabel");
        const auto tipIdx  = findTextCmd("ClampedTooltipMessage");
        ARU_EXPECT(baseIdx.has_value());
        ARU_EXPECT(tipIdx.has_value());
        if (baseIdx && tipIdx) {
            ARU_EXPECT(*tipIdx > *baseIdx);
            const UiDrawCommand& tipCmd = ui.drawCommands()[*tipIdx];
            ARU_EXPECT_EQ(tipCmd.fontStyle, UiFontStyle::MonoSmall);
            ARU_EXPECT(tipCmd.bounds.x >= smallVp.x);
            ARU_EXPECT(tipCmd.bounds.y >= smallVp.y);
            ARU_EXPECT(tipCmd.bounds.right() <= smallVp.right());
            ARU_EXPECT(tipCmd.bounds.bottom() <= smallVp.bottom());
        }
    }
}

ARU_TEST("ui.Animation easing curves and cubic bezier") {
    constexpr std::array<EasingKind, 6> allCurves{
        EasingKind::Linear,
        EasingKind::EaseOutCubic,
        EasingKind::EaseInOutCubic,
        EasingKind::EaseOutExpo,
        EasingKind::EaseOutQuint,
        EasingKind::EaseOutBack
    };

    for (const EasingKind kind : allCurves) {
        ARU_EXPECT(approxEqual(evaluateEasing(kind, -0.5f), 0.0f, 1e-4f));
        ARU_EXPECT(approxEqual(evaluateEasing(kind, 0.0f), 0.0f, 1e-4f));
        ARU_EXPECT(approxEqual(evaluateEasing(kind, 1.0f), 1.0f, 1e-4f));
        ARU_EXPECT(approxEqual(evaluateEasing(kind, 1.5f), 1.0f, 1e-4f));
    }

    // Standard easing curves must be monotonic.
    constexpr std::array<EasingKind, 5> monotonicCurves{
        EasingKind::Linear,
        EasingKind::EaseOutCubic,
        EasingKind::EaseInOutCubic,
        EasingKind::EaseOutExpo,
        EasingKind::EaseOutQuint
    };
    for (const EasingKind kind : monotonicCurves) {
        float prev = evaluateEasing(kind, 0.0f);
        for (int step = 1; step <= 20; ++step) {
            const float cur = evaluateEasing(kind, static_cast<float>(step) / 20.0f);
            ARU_EXPECT(cur >= prev - 1e-5f);
            prev = cur;
        }
    }

    // EaseOutBack overshoots above 1.0 before settling at 1.0.
    ARU_EXPECT(evaluateEasing(EasingKind::EaseOutBack, 0.6f) > 1.0f);

    // CubicBezier identity and standard ease-out curve.
    constexpr CubicBezier linearCurve{0.0f, 0.0f, 1.0f, 1.0f};
    ARU_EXPECT(approxEqual(evaluateCubicBezier(linearCurve, 0.0f), 0.0f, 1e-4f));
    ARU_EXPECT(approxEqual(evaluateCubicBezier(linearCurve, 0.35f), 0.35f, 1e-3f));
    ARU_EXPECT(approxEqual(evaluateCubicBezier(linearCurve, 0.80f), 0.80f, 1e-3f));
    ARU_EXPECT(approxEqual(evaluateCubicBezier(linearCurve, 1.0f), 1.0f, 1e-4f));

    constexpr CubicBezier easeOutCurve{0.0f, 0.0f, 0.2f, 1.0f};
    ARU_EXPECT(evaluateCubicBezier(easeOutCurve, 0.5f) > 0.7f);
}

ARU_TEST("ui.Animation damped spring stability and convergence") {
    const SpringConfig cfg = springSmooth();

    SpringState state{};
    state.target = 100.0f;
    bool active  = false;
    for (int i = 0; i < 180; ++i) {
        active = stepSpring(state, 1.0f / 60.0f, cfg);
        ARU_EXPECT(std::isfinite(state.value));
        ARU_EXPECT(std::isfinite(state.velocity));
    }
    ARU_EXPECT(!active);
    ARU_EXPECT(state.settled);
    ARU_EXPECT(approxEqual(state.value, 100.0f, cfg.epsilon));

    // Large hitch dt must remain finite and clamped safely.
    SpringState hitch{};
    hitch.target = 50.0f;
    ARU_EXPECT(stepSpring(hitch, 10.0f, cfg));
    ARU_EXPECT(std::isfinite(hitch.value));
    ARU_EXPECT(hitch.value > 0.0f && hitch.value < 60.0f);

    // Non-positive / NaN dt must not produce NaN.
    SpringState badDt{};
    badDt.target = 25.0f;
    ARU_EXPECT(stepSpring(badDt, 0.0f, cfg));
    ARU_EXPECT(approxEqual(badDt.value, 0.0f, 1e-5f));
    ARU_EXPECT(stepSpring(badDt, std::numeric_limits<float>::quiet_NaN(), cfg));
    ARU_EXPECT(std::isfinite(badDt.value));

    // SpringRect & SpringColor convergence.
    SpringRect rect{};
    rect.snap({0.0f, 0.0f, 10.0f, 10.0f});
    rect.setTarget({40.0f, 20.0f, 120.0f, 60.0f});
    for (int i = 0; i < 180; ++i) {
        static_cast<void>(rect.step(1.0f / 60.0f, springSnappy()));
    }
    ARU_EXPECT(rect.isSettled());
    ARU_EXPECT(approxRect(rect.value(), {40.0f, 20.0f, 120.0f, 60.0f}, 0.01f));

    SpringColor col{};
    col.snap(Color::fromRgba8(0, 0, 0, 255));
    col.setTarget(Color::fromRgba8(255, 128, 64, 255));
    for (int i = 0; i < 180; ++i) {
        static_cast<void>(col.step(1.0f / 60.0f, springSmooth()));
    }
    ARU_EXPECT(col.isSettled());
    ARU_EXPECT(approxEqual(col.value().r, 1.0f, 0.01f));
    ARU_EXPECT(approxEqual(col.value().g, 128.0f / 255.0f, 0.01f));
}

ARU_TEST("ui.Animation store auto-idle, reducedMotion, and GC") {
    auto ownerRes = createUiContext(darkDefaultTheme());
    ARU_EXPECT(ownerRes.has_value());
    handle::UiContext ui{*ownerRes.value()};

    const Rect vp{0.0f, 0.0f, 640.0f, 480.0f};
    const WidgetId trackId = makeWidgetId("anim_slider");
    const WidgetId tweenId = makeWidgetId("anim_tween");
    const WidgetId tempId  = makeWidgetId("anim_ephemeral");

    // Frame 1: first touch snaps immediately (no active animation).
    ui.beginFrame(vp, 0.016f);
    ARU_EXPECT(approxEqual(ui.animations().animateFloat(trackId, 10.0f), 10.0f, 1e-4f));
    ARU_EXPECT(approxEqual(ui.animations().animateTween(tweenId, 0.0f, 0.2f), 0.0f, 1e-4f));
    ARU_EXPECT(approxEqual(ui.animations().animateVec2(tempId, {5.0f, 5.0f}).x, 5.0f, 1e-4f));
    ui.endFrame();
    ARU_EXPECT_EQ(ui.activeAnimationCount(), 0u);
    ARU_EXPECT_EQ(ui.animations().trackCount(), 3u);

    // Frame 2: target changes -> active animations trigger Continuous refresh hint.
    ui.beginFrame(vp, 1.0f / 60.0f);
    const float fMid = ui.animations().animateFloat(trackId, 100.0f);
    const float tMid = ui.animations().animateTween(tweenId, 1.0f, 0.1f, EasingKind::EaseOutCubic);
    ui.endFrame();
    ARU_EXPECT(fMid > 10.0f && fMid < 100.0f);
    ARU_EXPECT(tMid > 0.0f && tMid < 1.0f);
    ARU_EXPECT(ui.activeAnimationCount() >= 2u);
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::Continuous);

    // Run enough frames without touching tempId -> settled (Idle) and tempId GC'd.
    for (int i = 0; i < 160; ++i) {
        ui.beginFrame(vp, 1.0f / 60.0f);
        static_cast<void>(ui.animations().animateFloat(trackId, 100.0f));
        static_cast<void>(ui.animations().animateTween(tweenId, 1.0f, 0.1f, EasingKind::EaseOutCubic));
        ui.endFrame();
    }
    ARU_EXPECT_EQ(ui.activeAnimationCount(), 0u);
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::Idle);
    ARU_EXPECT_EQ(ui.animations().trackCount(), 2u);

    // reducedMotion snaps immediately and keeps activeAnimationCount == 0.
    ui.setReducedMotion(true);
    ARU_EXPECT(ui.reducedMotion());
    ui.beginFrame(vp, 1.0f / 60.0f);
    ARU_EXPECT(approxEqual(ui.animations().animateFloat(trackId, 250.0f), 250.0f, 1e-4f));
    ARU_EXPECT(approxEqual(ui.animations().animateTween(tweenId, 0.25f, 0.5f), 0.25f, 1e-4f));
    ui.endFrame();
    ARU_EXPECT_EQ(ui.activeAnimationCount(), 0u);
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::RedrawOnce);
}

ARU_TEST("ui.ObsidianSlate theme layers and panelHeader") {
    const ThemeTokens slate = darkDefaultTheme();
    // 4-layer surface hierarchy must remain visually distinct.
    ARU_EXPECT(slate.bgCanvas != slate.bgPanel);
    ARU_EXPECT(slate.bgPanel != slate.bgPanelHeader);
    ARU_EXPECT(slate.bgPanelHeader != slate.bgInput);
    ARU_EXPECT(slate.bgCanvas != slate.bgInput);
    ARU_EXPECT(slate.accentPrimary != slate.accentSecondary);
    ARU_EXPECT(slate.accentSecondary != slate.accentWarm);

    auto ownerRes = createUiContext(slate);
    ARU_EXPECT(ownerRes.has_value());
    handle::UiContext ui{*ownerRes.value()};

    ui.beginFrame({0.0f, 0.0f, 640.0f, 360.0f}, 0.016f);
    beginPanel(ui, "TestCard");
    panelHeader(ui, "Scene Graph", UiIconId::Layers, "6");
    endPanel(ui);
    ui.endFrame();

    bool foundIcon    = false;
    bool foundHeading = false;
    bool foundMeta    = false;
    for (const UiDrawCommand& cmd : ui.drawCommands()) {
        if (cmd.kind == DrawPrimitiveKind::Icon && cmd.iconId == UiIconId::Layers) {
            foundIcon = true;
        }
        else if (cmd.kind == DrawPrimitiveKind::TextGlyph && ui.commandText(cmd) == "Scene Graph") {
            foundHeading = (cmd.fontStyle == UiFontStyle::Heading);
        }
        else if (cmd.kind == DrawPrimitiveKind::TextGlyph && ui.commandText(cmd) == "6") {
            foundMeta = (cmd.fontStyle == UiFontStyle::MonoSmall);
        }
    }
    ARU_EXPECT(foundIcon);
    ARU_EXPECT(foundHeading);
    ARU_EXPECT(foundMeta);
}

ARU_TEST("ui.Visual bug regressions: text align, tabBar sync, overlay clamp") {
    auto ownerRes = createUiContext(darkDefaultTheme());
    ARU_EXPECT(ownerRes.has_value());
    handle::UiContext ui{*ownerRes.value()};
    const Rect vp{0.0f, 0.0f, 400.0f, 240.0f};

    // 1. Default button text is centered; sliderFloatRow readout is centered.
    float sliderVal = 0.5f;
    uint32_t tabIdx = 0u;
    constexpr std::array<std::string_view, 3> tabLabels{"One", "Two", "Three"};

    ui.beginFrame(vp, 0.016f);
    static_cast<void>(button(ui, "CenteredBtn"));
    static_cast<void>(sliderFloatRow(ui, "Speed", sliderVal, 0.0f, 1.0f, "0.50"));
    static_cast<void>(tabBar(ui, "SyncTabs", tabLabels, tabIdx));
    ui.endFrame();

    bool foundBtnCentered     = false;
    bool foundReadoutCentered = false;
    for (const UiDrawCommand& cmd : ui.drawCommands()) {
        if (cmd.kind == DrawPrimitiveKind::TextGlyph && ui.commandText(cmd) == "CenteredBtn") {
            foundBtnCentered = (cmd.textAlign == TextAlign::Center);
        }
        else if (cmd.kind == DrawPrimitiveKind::TextGlyph && ui.commandText(cmd) == "0.50") {
            foundReadoutCentered = (cmd.textAlign == TextAlign::Center);
        }
    }
    ARU_EXPECT(foundBtnCentered);
    ARU_EXPECT(foundReadoutCentered);

    // 2. tabBar preserves retained activeIndex when clamped inside range.
    tabIdx = 1u;
    uint32_t retainedIdx = 0u;
    constexpr std::array<std::string_view, 3> retLabels{"A", "B", "C"};
    ui.beginFrame(vp, 0.016f);
    static_cast<void>(tabBar(ui, "RetainedTabs", retLabels, tabIdx));
    ui.endFrame();
    ARU_EXPECT_EQ(tabIdx, 1u);
    ui.beginFrame(vp, 0.016f);
    static_cast<void>(tabBar(ui, "RetainedTabs", retLabels, retainedIdx));
    ui.endFrame();
    ARU_EXPECT_EQ(retainedIdx, 1u);

    // 3. beginOverlayPanel clamps rect safely inside viewport bounds.
    ui.beginFrame(vp, 0.016f);
    beginOverlayPanel(ui, "ClampedOv", {380.0f, 220.0f, 160.0f, 100.0f});
    label(ui, "Inside");
    endOverlayPanel(ui);
    ui.endFrame();

    const auto ovRect = ui.findWidgetRect(makeWidgetId("ClampedOv"));
    ARU_EXPECT(ovRect.has_value());
    if (ovRect.has_value()) {
        ARU_EXPECT(ovRect->x >= vp.x);
        ARU_EXPECT(ovRect->y >= vp.y);
        ARU_EXPECT(ovRect->right() <= vp.right());
        ARU_EXPECT(ovRect->bottom() <= vp.bottom());
    }

    // 4. PanelSurface::TopBar resolves to theme.bgTopBar.
    ui.beginFrame(vp, 0.016f);
    beginPanel(ui, "TopSurface", PanelDesc{.surface = PanelSurface::TopBar, .sharpCorners = true});
    endPanel(ui);
    ui.endFrame();
    bool foundTopBg = false;
    for (const UiDrawCommand& cmd : ui.drawCommands()) {
        if (cmd.kind == DrawPrimitiveKind::Rect && cmd.color == darkDefaultTheme().bgTopBar) {
            foundTopBg = true;
            break;
        }
    }
    ARU_EXPECT(foundTopBg);
}

ARU_TEST("ui.colorSwatch, accentBarLeft, muted button, and axis slider") {
    auto ownerRes = createUiContext(darkDefaultTheme());
    ARU_EXPECT(ownerRes.has_value());
    handle::UiContext ui{*ownerRes.value()};
    const Rect vp{0.0f, 0.0f, 400.0f, 240.0f};
    const Color swatchCol = Color::fromRgba8(240, 120, 40, 255);
    const Color axisX     = Color::fromRgba8(232, 84, 92, 255);
    float       val       = 0.5f;

    ui.beginFrame(vp, 0.016f);
    static_cast<void>(colorSwatch(ui, "TestSwatch", swatchCol, ColorSwatchDesc{.selected = true, .tooltip = "Amber"}));
    static_cast<void>(button(ui, "HiddenEnt", ButtonDesc{.tone = ButtonTone::Ghost, .alignLeft = true, .icon = UiIconId::Cube, .muted = true, .accentBarLeft = true}));
    static_cast<void>(button(ui, "SelectedEnt", ButtonDesc{.selected = true, .tone = ButtonTone::Ghost, .alignLeft = true, .icon = UiIconId::Cube, .accentBarLeft = true}));
    static_cast<void>(sliderFloatRow(ui, "Pos X", val, -1.0f, 1.0f, "0.50", axisX));
    ui.endFrame();

    bool foundSwatchFill = false;
    bool foundFocusRing  = false;
    bool foundMutedText  = false;
    bool foundAccentBar  = false;
    bool foundAxisFill   = false;
    for (const UiDrawCommand& cmd : ui.drawCommands()) {
        if (cmd.kind == DrawPrimitiveKind::RoundedRect && cmd.color == swatchCol) {
            foundSwatchFill = true;
        }
        else if (cmd.kind == DrawPrimitiveKind::Border && cmd.color == darkDefaultTheme().borderFocus) {
            foundFocusRing = true;
        }
        else if (cmd.kind == DrawPrimitiveKind::TextGlyph && ui.commandText(cmd) == "HiddenEnt") {
            foundMutedText = (cmd.color == darkDefaultTheme().textMuted);
        }
        else if (cmd.kind == DrawPrimitiveKind::RoundedRect && cmd.color == darkDefaultTheme().accentPrimary &&
                 cmd.bounds.width <= 4.0f && cmd.bounds.height >= 12.0f) {
            foundAccentBar = true;
        }
        else if (cmd.kind == DrawPrimitiveKind::RoundedRect && cmd.color == axisX && cmd.bounds.width >= 3.0f) {
            foundAxisFill = true;
        }
    }
    ARU_EXPECT(foundSwatchFill);
    ARU_EXPECT(foundFocusRing);
    ARU_EXPECT(foundMutedText);
    ARU_EXPECT(foundAccentBar);
    ARU_EXPECT(foundAxisFill);

    // Click swatch returns clicked == true.
    const auto swRect = ui.findWidgetRect(makeWidgetId("TestSwatch"));
    ARU_EXPECT(swRect.has_value());
    if (swRect.has_value()) {
        const Vec2 c = swRect->center();
        const std::array<Event, 2> press{{
            {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(c.x), .mouse_y = static_cast<int32_t>(c.y)},
            {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
        }};
        ui.feedEvents(press);
        ui.beginFrame(vp, 0.016f);
        static_cast<void>(colorSwatch(ui, "TestSwatch", swatchCol, ColorSwatchDesc{.selected = true}));
        ui.endFrame();

        const std::array<Event, 1> release{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
        ui.feedEvents(release);
        ui.beginFrame(vp, 0.016f);
        const ButtonResult res = colorSwatch(ui, "TestSwatch", swatchCol, ColorSwatchDesc{.selected = true});
        ui.endFrame();
        ARU_EXPECT(res.clicked);
    }
}

ARU_TEST("ui.PhaseUI4 graphNode glow, colored graphEdge shadow, and pixelCanvas checkerboard") {
    auto ownerRes = createUiContext(darkDefaultTheme());
    ARU_EXPECT(ownerRes.has_value());
    handle::UiContext ui{*ownerRes.value()};
    const Rect vp{0.0f, 0.0f, 640.0f, 360.0f};
    const Color customEdge = Color::fromRgba8(242, 145, 32, 255);
    Vec2        posA{20.0f, 20.0f};
    Vec2        posB{240.0f, 40.0f};

    ui.beginFrame(vp, 0.016f);
    beginGraphCanvas(ui, "TestGraph");
    graphEdge(ui, {200.0f, 54.0f}, {240.0f, 74.0f}, customEdge);
    static_cast<void>(graphNode(ui, "src", "Trigger", posA, {180.0f, 68.0f}, GraphNodeDesc{.selected = true, .linkingSource = true}));
    static_cast<void>(graphNode(ui, "dst", "Action", posB, {180.0f, 68.0f}));
    endGraphCanvas(ui);
    static_cast<void>(pixelCanvas(ui, "TestPx", 12u, 16u, 16u));
    ui.endFrame();

    uint32_t bezierCount   = 0u;
    bool     foundEdgeCol  = false;
    bool     foundLinkGlow = false;
    bool     foundLinkBdr  = false;
    bool     foundChecker  = false;
    for (const UiDrawCommand& cmd : ui.drawCommands()) {
        if (cmd.kind == DrawPrimitiveKind::BezierEdge) {
            ++bezierCount;
            if (cmd.color == customEdge) {
                foundEdgeCol = true;
            }
        }
        else if (cmd.kind == DrawPrimitiveKind::SoftShadow && cmd.p0.x == 0.0f && cmd.p0.y == 0.0f) {
            foundLinkGlow = true;
        }
        else if (cmd.kind == DrawPrimitiveKind::Border && cmd.color == darkDefaultTheme().accentSecondary) {
            foundLinkBdr = true;
        }
        else if (cmd.kind == DrawPrimitiveKind::DotGrid && cmd.p3.y > 0.5f) {
            foundChecker = true;
        }
    }
    ARU_EXPECT_EQ(bezierCount, 2u); // shadow edge + colored main edge
    ARU_EXPECT(foundEdgeCol);
    ARU_EXPECT(foundLinkGlow);
    ARU_EXPECT(foundLinkBdr);
    ARU_EXPECT(foundChecker);
}

ARU_TEST("ui.PhaseUI5 animateAppear, shared element FLIP, and gliding indicators") {
    AnimationStore store{};
    const WidgetId appearId = makeWidgetId("ToastAppear");
    const WidgetId heroId   = makeWidgetId("HeroCard");

    // animateAppear starts below 1.0 and settles to 1.0.
    store.beginFrame(1u, 0.016f);
    const float a0 = store.animateAppear(appearId, 0.16f, EasingKind::EaseOutCubic);
    ARU_EXPECT(a0 > 0.0f && a0 < 1.0f);
    ARU_EXPECT(store.hasActiveAnimations());
    store.endFrame();

    float lastA = a0;
    for (uint64_t f = 2u; f <= 20u; ++f) {
        store.beginFrame(f, 0.016f);
        lastA = store.animateAppear(appearId, 0.16f, EasingKind::EaseOutCubic);
        store.endFrame();
    }
    ARU_EXPECT(approxEqual(lastA, 1.0f));
    ARU_EXPECT(!store.hasActiveAnimations());

    // Re-trigger after absence > 1 frame.
    store.beginFrame(25u, 0.016f);
    const float reAppear = store.animateAppear(appearId, 0.16f, EasingKind::EaseOutCubic);
    ARU_EXPECT(reAppear > 0.0f && reAppear < 1.0f);
    store.endFrame();

    // Shared element interpolates from seeded rect toward target and settles.
    const Rect  startRect{10.0f, 10.0f, 40.0f, 20.0f};
    const Rect  endRect{210.0f, 110.0f, 200.0f, 120.0f};
    const Color startCol = Color::fromRgba8(20, 120, 220, 255);
    const Color endCol   = Color::fromRgba8(32, 39, 51, 255);
    store.beginFrame(26u, 0.016f);
    store.seedSharedElement(heroId, startRect, 4.0f, startCol);
    const SharedElementSnapshot midSnap = store.animateSharedElement(heroId, endRect, 8.0f, endCol, springSmooth());
    ARU_EXPECT(midSnap.valid);
    ARU_EXPECT(midSnap.rect.x > startRect.x && midSnap.rect.x < endRect.x);
    ARU_EXPECT(store.hasActiveAnimations());
    store.endFrame();

    // Reduced motion snaps immediately with 0 active animations.
    store.setReducedMotion(true);
    store.beginFrame(27u, 0.016f);
    ARU_EXPECT(approxEqual(store.animateAppear(makeWidgetId("InstantAppear"), 0.2f), 1.0f));
    const SharedElementSnapshot snap = store.animateSharedElement(heroId, endRect, 8.0f, endCol, springSmooth());
    ARU_EXPECT(approxRect(snap.rect, endRect));
    ARU_EXPECT(!store.hasActiveAnimations());
    store.endFrame();

    // Gliding segmentedControl pill and tabBar indicator emit when reducedMotion == false.
    auto ownerRes = createUiContext(darkDefaultTheme());
    ARU_EXPECT(ownerRes.has_value());
    handle::UiContext ui{*ownerRes.value()};
    ui.setReducedMotion(false);
    const Rect vp{0.0f, 0.0f, 640.0f, 240.0f};
    constexpr std::array<std::string_view, 3> segLabels{"One", "Two", "Three"};
    uint32_t segIdx = 0u;
    uint32_t tabIdx = 0u;

    const auto runUi = [&](float dt) {
        ui.beginFrame(vp, dt);
        static_cast<void>(segmentedControl(ui, "GlideSeg", segLabels, segIdx));
        static_cast<void>(tabBar(ui, "GlideTabs", segLabels, tabIdx));
        ui.endFrame();
    };
    runUi(0.016f); // populate cached rects
    runUi(0.016f); // seed shared-element tracks at index 0
    segIdx = 2u;
    runUi(0.016f); // glide pill from index 0 toward index 2
    ARU_EXPECT(ui.activeAnimationCount() > 0u);
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::Continuous);

    // Eventually settles back to Idle (no stuck Continuous loop).
    for (int i = 0; i < 60; ++i) {
        runUi(0.016f);
    }
    ARU_EXPECT_EQ(ui.activeAnimationCount(), 0u);
    ARU_EXPECT_EQ(ui.refreshHint(), FrameRefreshHint::Idle);
}

ARU_TEST("ui.PhaseUI6 GraphitePro, LightStudio, and lerpThemeTokens") {
    const ThemeTokens obsidian = darkDefaultTheme();
    const ThemeTokens graphite = graphiteProTheme();
    const ThemeTokens light    = lightStudioTheme();

    // Graphite Pro is neutral charcoal (R == G, B within 0.02 of R) and distinct from Obsidian Slate.
    ARU_EXPECT(std::abs(graphite.bgCanvas.r - graphite.bgCanvas.g) < 1e-4f);
    ARU_EXPECT(std::abs(graphite.bgCanvas.b - graphite.bgCanvas.r) <= 0.02f);
    ARU_EXPECT(graphite.bgCanvas != obsidian.bgCanvas);

    // Light Studio has bright canvas luminance and dark readable text.
    ARU_EXPECT(light.bgCanvas.r > 0.8f);
    ARU_EXPECT(light.textPrimary.r < 0.2f);

    // lerpThemeTokens interpolates midpoint colors and radii while preserving target font metrics.
    ThemeTokens target = light;
    target.fontUiBody  = TextMetrics{9.0f, 18.0f};
    const ThemeTokens mid = lerpThemeTokens(obsidian, target, 0.5f);
    ARU_EXPECT(approxEqual(mid.bgCanvas.r, 0.5f * (obsidian.bgCanvas.r + target.bgCanvas.r), 1e-4f));
    ARU_EXPECT(approxEqual(mid.accentPrimary.g, 0.5f * (obsidian.accentPrimary.g + target.accentPrimary.g), 1e-4f));
    ARU_EXPECT(approxEqual(mid.fontUiBody.charWidth, 9.0f, 1e-4f));
    ARU_EXPECT(approxEqual(mid.fontUiBody.lineHeight, 18.0f, 1e-4f));
    ARU_EXPECT(lerpThemeTokens(obsidian, target, 0.0f).bgCanvas == obsidian.bgCanvas);
    ARU_EXPECT(lerpThemeTokens(obsidian, target, 1.0f).bgCanvas == target.bgCanvas);
}

ARU_TEST("ui.UX direct port drag, right-click empty canvas, searchBox clear, wantsTextInput, right-click pixelCanvas") {
    auto ownerRes = createUiContext(darkDefaultTheme());
    ARU_EXPECT(ownerRes.has_value());
    handle::UiContext ui{*ownerRes.value()};
    ui.setReducedMotion(true);
    const Rect vp{0.0f, 0.0f, 800.0f, 600.0f};

    std::string       searchStr = "hello";
    Vec2              nodePos{80.0f, 120.0f};
    GraphNodeResult   nodeRes{};
    GraphCanvasResult canvasRes{};
    PixelCanvasResult pxRes{};

    const auto runFrame = [&](std::span<const Event> events) {
        ui.feedEvents(events);
        ui.beginFrame(vp, 0.016f);
        static_cast<void>(button(ui, "FocusBtn"));
        static_cast<void>(searchBox(ui, "UxSearch", "Search...", searchStr, 32u));
        pxRes = pixelCanvas(ui, "UxPx", 10u, 8u, 8u, SizeSpec::fixed(80.0f), SizeSpec::fixed(80.0f));
        beginGraphCanvas(ui, "UxGraph", {.defaultPan = {0.0f, 0.0f}, .defaultZoom = 1.0f});
        nodeRes   = graphNode(ui, "n1", "Trigger", nodePos, {160.0f, 68.0f}, GraphNodeDesc{.hasInputPort = true, .hasOutputPort = true});
        canvasRes = endGraphCanvas(ui);
        ui.endFrame();
    };

    // Frame 1: populate rects.
    runFrame({});
    ARU_EXPECT(!ui.wantsTextInput());

    // Focus normal button -> wantsTextInput() remains false!
    const auto btnRect = ui.findWidgetRect(makeWidgetId("FocusBtn"));
    ARU_EXPECT(btnRect.has_value());
    if (btnRect.has_value()) {
        const Vec2 bc = btnRect->center();
        const std::array<Event, 2> clickBtn{{
            {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(bc.x), .mouse_y = static_cast<int32_t>(bc.y)},
            {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
        }};
        const std::array<Event, 1> up{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
        runFrame(clickBtn);
        runFrame(up);
        ARU_EXPECT(ui.focusedId() == makeWidgetId("FocusBtn"));
        ARU_EXPECT(!ui.wantsTextInput());
    }

    // Focus searchBox -> wantsTextInput() == true; 1st Escape clears text; 2nd Escape releases focus.
    const auto searchRect = ui.findWidgetRect(makeWidgetId("UxSearch"));
    ARU_EXPECT(searchRect.has_value());
    if (searchRect.has_value()) {
        const Vec2 sc = searchRect->center();
        const std::array<Event, 2> clickSearch{{
            {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(sc.x), .mouse_y = static_cast<int32_t>(sc.y)},
            {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
        }};
        const std::array<Event, 1> up{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
        runFrame(clickSearch);
        runFrame(up);
        ARU_EXPECT(ui.wantsTextInput());

        const std::array<Event, 2> esc{{
            {.type = EventType::KeyDown, .key = KeyCode::Escape},
            {.type = EventType::KeyUp, .key = KeyCode::Escape}
        }};
        runFrame(esc);
        ARU_EXPECT(searchStr.empty());
        ARU_EXPECT(ui.focusedId() == makeWidgetId("UxSearch"));
        runFrame(esc);
        ARU_EXPECT(!ui.focusedId().isValid());
        ARU_EXPECT(!ui.wantsTextInput());
    }

    // GraphNode output port left-press returns outputPortPressed without dragging the node.
    const Vec2 outPortScreen{nodeRes.screenRect.right(), nodeRes.screenRect.y + nodeRes.screenRect.height * 0.5f};
    const Vec2 startNodePos = nodePos;
    const std::array<Event, 2> pressOutPort{{
        {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(outPortScreen.x), .mouse_y = static_cast<int32_t>(outPortScreen.y)},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Left}
    }};
    runFrame(pressOutPort);
    ARU_EXPECT(nodeRes.outputPortPressed);
    ARU_EXPECT(!nodeRes.dragged);
    ARU_EXPECT(approxVec2(nodePos, startNodePos));
    const std::array<Event, 1> releaseLeft{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Left}}};
    runFrame(releaseLeft);

    // Right-click on output port returns outputPortRightClicked.
    const std::array<Event, 1> rightPressOut{{{.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Right}}};
    const std::array<Event, 1> rightRelease{{{.type = EventType::MouseButtonUp, .mouse_button = MouseButton::Right}}};
    runFrame(rightPressOut);
    ARU_EXPECT(nodeRes.outputPortRightClicked);
    runFrame(rightRelease);

    // Quick right-click on empty canvas returns rightClickedEmpty.
    const std::array<Event, 2> rightEmptyDown{{
        {.type = EventType::MouseMoved, .mouse_x = 650, .mouse_y = 450},
        {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Right}
    }};
    runFrame(rightEmptyDown);
    runFrame(rightRelease);
    ARU_EXPECT(canvasRes.rightClickedEmpty);

    // Right-click on pixelCanvas reports rightPressed / rightHeld / rightReleased.
    const auto pxRect = ui.findWidgetRect(makeWidgetId("UxPx"));
    ARU_EXPECT(pxRect.has_value());
    if (pxRect.has_value()) {
        const Vec2 pc = pxRect->center();
        const std::array<Event, 2> rightPxDown{{
            {.type = EventType::MouseMoved, .mouse_x = static_cast<int32_t>(pc.x), .mouse_y = static_cast<int32_t>(pc.y)},
            {.type = EventType::MouseButtonDown, .mouse_button = MouseButton::Right}
        }};
        runFrame(rightPxDown);
        ARU_EXPECT(pxRes.rightPressed);
        ARU_EXPECT(pxRes.rightHeld);
        ARU_EXPECT(pxRes.pixelValid);
        runFrame(rightRelease);
        ARU_EXPECT(pxRes.rightReleased);
    }
}

int main() {
    return aru::test::runAllTests();
}
