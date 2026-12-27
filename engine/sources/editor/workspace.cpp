module;
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>

module aru.editor;

import aru.core;
import aru.ui;
import :Types;
import :Workspace;

namespace aru::editor {
    namespace {
        inline constexpr size_t maxConsoleLogs = 64u;

        template <typename T>
        struct ValueTransition {
            T oldValue{};
            T newValue{};
        };

        [[nodiscard]] constexpr std::string_view refreshHintName(aru::ui::FrameRefreshHint hint) noexcept {
            switch (hint) {
                case aru::ui::FrameRefreshHint::Idle:
                    return "Idle";
                case aru::ui::FrameRefreshHint::RedrawOnce:
                    return "RedrawOnce";
                case aru::ui::FrameRefreshHint::Continuous:
                    return "Continuous";
                default:
                    return "Unknown";
            }
        }

        void appendConsoleLog(EditorWorkspaceState& state, std::string line) {
            if (state.consoleLogs.size() >= maxConsoleLogs) {
                state.consoleLogs.erase(state.consoleLogs.begin());
            }
            state.consoleLogs.push_back(std::move(line));
        }

        [[nodiscard]] bool containsCaseInsensitive(std::string_view haystack, std::string_view needle) noexcept {
            if (needle.empty()) {
                return true;
            }
            if (needle.size() > haystack.size()) {
                return false;
            }
            const size_t maxStart = haystack.size() - needle.size();
            for (size_t i = 0u; i <= maxStart; ++i) {
                bool match = true;
                for (size_t j = 0u; j < needle.size(); ++j) {
                    const int hc = std::tolower(static_cast<unsigned char>(haystack[i + j]));
                    const int nc = std::tolower(static_cast<unsigned char>(needle[j]));
                    if (hc != nc) {
                        match = false;
                        break;
                    }
                }
                if (match) {
                    return true;
                }
            }
            return false;
        }

        template <typename T>
        [[nodiscard]] aru::base::Result<EditorWorkspaceState*> validateState(void* userState) {
            if (userState == nullptr) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::InvalidState,
                    "Editor command handler userState is null."
                );
            }
            return static_cast<EditorWorkspaceState*>(userState);
        }

        [[nodiscard]] aru::base::Result<void> applyLayerMode(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<EditorLayerMode>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<EditorLayerMode>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid layer mode command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.layerMode             = data->newValue;
            appendConsoleLog(state, std::format("[Editor] Mode -> {}", editorLayerModeName(state.layerMode)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoLayerMode(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<EditorLayerMode>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<EditorLayerMode>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid layer mode command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.layerMode             = data->oldValue;
            appendConsoleLog(state, std::format("[Undo] Mode -> {}", editorLayerModeName(state.layerMode)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyTargetProfile(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<TargetBuildProfile>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<TargetBuildProfile>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid target profile command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.targetProfile         = data->newValue;
            appendConsoleLog(state, std::format("[Editor] Profile -> {}", targetBuildProfileName(state.targetProfile)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoTargetProfile(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<TargetBuildProfile>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<TargetBuildProfile>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid target profile command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.targetProfile         = data->oldValue;
            appendConsoleLog(state, std::format("[Undo] Profile -> {}", targetBuildProfileName(state.targetProfile)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyPlaying(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<bool>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<bool>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid playing command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.playing               = data->newValue;
            appendConsoleLog(state, state.playing ? "[Editor] Playback: Playing" : "[Editor] Playback: Paused");
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoPlaying(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<bool>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<bool>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid playing command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.playing               = data->oldValue;
            appendConsoleLog(state, state.playing ? "[Undo] Playback: Playing" : "[Undo] Playback: Paused");
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyTriangleSpeed(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<float>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<float>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid triangle speed command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.triangleSpeed         = data->newValue;
            appendConsoleLog(state, std::format("[Editor] Speed -> {:.2f}x", state.triangleSpeed));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoTriangleSpeed(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<float>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<float>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid triangle speed command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.triangleSpeed         = data->oldValue;
            appendConsoleLog(state, std::format("[Undo] Speed -> {:.2f}x", state.triangleSpeed));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyTriangleScale(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<float>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<float>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid triangle scale command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.triangleScale         = data->newValue;
            appendConsoleLog(state, std::format("[Editor] Scale -> {:.2f}x", state.triangleScale));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoTriangleScale(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<float>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<float>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid triangle scale command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.triangleScale         = data->oldValue;
            appendConsoleLog(state, std::format("[Undo] Scale -> {:.2f}x", state.triangleScale));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyDarkTheme(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<bool>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<bool>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid theme command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.darkTheme             = data->newValue;
            appendConsoleLog(state, state.darkTheme ? "[Editor] Theme -> Dark" : "[Editor] Theme -> Wireframe");
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoDarkTheme(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<bool>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<bool>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid theme command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.darkTheme             = data->oldValue;
            appendConsoleLog(state, state.darkTheme ? "[Undo] Theme -> Dark" : "[Undo] Theme -> Wireframe");
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyWireframe(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<bool>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<bool>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid wireframe command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.wireframePipeline     = data->newValue;
            appendConsoleLog(state, state.wireframePipeline ? "[Editor] Wireframe -> ON" : "[Editor] Wireframe -> OFF");
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoWireframe(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<bool>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<bool>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid wireframe command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.wireframePipeline     = data->oldValue;
            appendConsoleLog(state, state.wireframePipeline ? "[Undo] Wireframe -> ON" : "[Undo] Wireframe -> OFF");
            return {};
        }

        void buildNodeChain(
            aru::ui::handle::UiContext&   ui,
            std::string_view              canvasId,
            std::vector<EditorGraphNode>& nodes
        ) {
            constexpr aru::math::Vec2  nodeSize{160.0f, 64.0f};
            const aru::ui::ThemeTokens theme = ui.theme();
            aru::ui::beginGraphCanvas(ui, canvasId);
            for (size_t i = 0u; i + 1u < nodes.size(); ++i) {
                const aru::math::Vec2 fromPos{nodes[i].position.x + nodeSize.x, nodes[i].position.y + nodeSize.y * 0.5f};
                const aru::math::Vec2 toPos{nodes[i + 1u].position.x, nodes[i + 1u].position.y + nodeSize.y * 0.5f};
                aru::ui::graphEdge(ui, fromPos, toPos);
            }
            for (size_t i = 0u; i < nodes.size(); ++i) {
                EditorGraphNode& node = nodes[i];
                const bool       isFirst = (i == 0u);
                const bool       isLast  = (i + 1u == nodes.size());

                aru::ui::GraphNodeDesc nodeDesc{};
                nodeDesc.useCustomHeaderColor = true;
                nodeDesc.hasInputPort         = !isFirst;
                nodeDesc.hasOutputPort        = !isLast;
                if (isFirst) {
                    nodeDesc.headerColor = theme.accentSecondary;
                }
                else if (isLast) {
                    nodeDesc.headerColor = theme.accentWarm;
                }
                else {
                    nodeDesc.headerColor = theme.accentPrimary;
                }
                static_cast<void>(aru::ui::graphNode(ui, node.id, node.title, node.position, nodeSize, nodeDesc));
            }
            aru::ui::endGraphCanvas(ui);
        }

        void buildAssetList(aru::ui::handle::UiContext& ui) {
            aru::ui::label(ui, "shaders/triangle.slang  [Vertex + Fragment]");
            aru::ui::label(ui, "shaders/ui.slang        [SDF + Bindless]");
            aru::ui::label(ui, "editor://font_atlas     [TTF 512x512 / fallback]");
        }
    }

    aru::base::Result<void> initEditorWorkspace(EditorWorkspaceState& state) {
        const std::array<aru::ui::CommandHandler, 7> handlers{
            aru::ui::CommandHandler{.typeId = cmdSetLayerMode, .apply = &applyLayerMode, .undo = &undoLayerMode, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetTargetProfile, .apply = &applyTargetProfile, .undo = &undoTargetProfile, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetPlaying, .apply = &applyPlaying, .undo = &undoPlaying, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetTriangleSpeed, .apply = &applyTriangleSpeed, .undo = &undoTriangleSpeed, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetTriangleScale, .apply = &applyTriangleScale, .undo = &undoTriangleScale, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetDarkTheme, .apply = &applyDarkTheme, .undo = &undoDarkTheme, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetWireframe, .apply = &applyWireframe, .undo = &undoWireframe, .userState = &state}
        };

        for (const aru::ui::CommandHandler& handler : handlers) {
            if (const auto res = state.commandHistory.registerHandler(handler); !res.has_value()) {
                return res;
            }
        }

        state.behaviorNodes.clear();
        state.behaviorNodes.push_back(EditorGraphNode{.id = "behavior_play", .title = "When: Play", .position = {24.0f, 14.0f}});
        state.behaviorNodes.push_back(EditorGraphNode{.id = "behavior_rotate", .title = "Rotate Triangle", .position = {244.0f, 10.0f}});
        state.behaviorNodes.push_back(EditorGraphNode{.id = "behavior_tint", .title = "Tint RGB", .position = {464.0f, 20.0f}});

        state.renderGraphNodes.clear();
        state.renderGraphNodes.push_back(EditorGraphNode{.id = "rg_triangle", .title = "TrianglePass", .position = {24.0f, 14.0f}});
        state.renderGraphNodes.push_back(EditorGraphNode{.id = "rg_ui", .title = "UiComposite", .position = {244.0f, 14.0f}});
        state.renderGraphNodes.push_back(EditorGraphNode{.id = "rg_swapchain", .title = "Swapchain", .position = {464.0f, 14.0f}});

        state.consoleLogs.clear();
        appendConsoleLog(state, "[Editor] Workspace initialized (Creator / Portable)");
        appendConsoleLog(state, "[Shaders] Ready: triangle.slang, ui.slang");
        return {};
    }

    aru::base::Result<void> setLayerMode(EditorWorkspaceState& state, EditorLayerMode mode) {
        if (state.layerMode == mode) {
            return {};
        }
        const ValueTransition<EditorLayerMode> transition{.oldValue = state.layerMode, .newValue = mode};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetLayerMode,
            .label   = "SetLayerMode",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> setTargetProfile(EditorWorkspaceState& state, TargetBuildProfile profile) {
        if (state.targetProfile == profile) {
            return {};
        }
        const ValueTransition<TargetBuildProfile> transition{.oldValue = state.targetProfile, .newValue = profile};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetTargetProfile,
            .label   = "SetTargetProfile",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> setPlaying(EditorWorkspaceState& state, bool playing) {
        if (state.playing == playing) {
            return {};
        }
        const ValueTransition<bool> transition{.oldValue = state.playing, .newValue = playing};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetPlaying,
            .label   = "SetPlaying",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> setTriangleSpeed(EditorWorkspaceState& state, float speed) {
        if (state.triangleSpeed == speed) {
            return {};
        }
        const ValueTransition<float> transition{.oldValue = state.triangleSpeed, .newValue = speed};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetTriangleSpeed,
            .label   = "SetTriangleSpeed",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> setTriangleScale(EditorWorkspaceState& state, float scale) {
        if (state.triangleScale == scale) {
            return {};
        }
        const ValueTransition<float> transition{.oldValue = state.triangleScale, .newValue = scale};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetTriangleScale,
            .label   = "SetTriangleScale",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> setDarkTheme(EditorWorkspaceState& state, bool dark) {
        if (state.darkTheme == dark) {
            return {};
        }
        const ValueTransition<bool> transition{.oldValue = state.darkTheme, .newValue = dark};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetDarkTheme,
            .label   = "SetDarkTheme",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> setWireframe(EditorWorkspaceState& state, bool wireframe) {
        if (state.wireframePipeline == wireframe) {
            return {};
        }
        const ValueTransition<bool> transition{.oldValue = state.wireframePipeline, .newValue = wireframe};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetWireframe,
            .label   = "SetWireframe",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    EditorBuildResult buildEditorWorkspace(
        aru::ui::handle::UiContext& ui,
        EditorWorkspaceState&       state,
        uint64_t                    viewportTextureId,
        const EditorFrameStats&     stats
    ) {
        EditorBuildResult result{};

        // 1. Menu Bar (Row 1)
        aru::ui::beginMenuBar(ui, "MainMenuBar");
        if (aru::ui::beginMenu(ui, "File")) {
            if (aru::ui::menuItem(ui, "New Scene")) {
                static_cast<void>(setTriangleSpeed(state, 1.0f));
                static_cast<void>(setTriangleScale(state, 1.0f));
                static_cast<void>(setPlaying(state, true));
                state.selectedItemIndex = 0u;
                appendConsoleLog(state, "[Editor] New Scene reset");
            }
            if (aru::ui::menuItem(ui, "Reset Layout")) {
                state.leftSplitRatio   = 0.22f;
                state.rightSplitRatio  = 0.76f;
                state.bottomSplitRatio = 0.68f;
                appendConsoleLog(state, "[Editor] Layout splitters reset");
            }
            aru::ui::menuSeparator(ui);
            if (aru::ui::menuItem(ui, "Exit", "Ctrl+Q")) {
                result.requestExit = true;
            }
            aru::ui::endMenu(ui);
        }
        if (aru::ui::beginMenu(ui, "Edit")) {
            if (aru::ui::menuItem(ui, "Undo", "Ctrl+Z")) {
                static_cast<void>(state.commandHistory.undo());
            }
            if (aru::ui::menuItem(ui, "Redo", "Ctrl+Y")) {
                static_cast<void>(state.commandHistory.redo());
            }
            aru::ui::menuSeparator(ui);
            if (aru::ui::menuItem(ui, "Toggle Theme")) {
                static_cast<void>(setDarkTheme(state, !state.darkTheme));
            }
            aru::ui::endMenu(ui);
        }
        if (aru::ui::beginMenu(ui, "Scene")) {
            if (aru::ui::menuItem(ui, "Play / Pause", "Space")) {
                static_cast<void>(setPlaying(state, !state.playing));
            }
            if (aru::ui::menuItem(ui, "Toggle Grid")) {
                state.gridEnabled = !state.gridEnabled;
                appendConsoleLog(state, state.gridEnabled ? "[Scene] Grid -> ON" : "[Scene] Grid -> OFF");
            }
            aru::ui::endMenu(ui);
        }
        if (aru::ui::beginMenu(ui, "Assets")) {
            if (aru::ui::menuItem(ui, "Reload Shaders (Stub)")) {
                appendConsoleLog(state, "[Assets] Shader reload requested (stub)");
            }
            aru::ui::endMenu(ui);
        }
        if (aru::ui::beginMenu(ui, "Project")) {
            if (aru::ui::menuItem(ui, "Profile: Portable")) {
                static_cast<void>(setTargetProfile(state, TargetBuildProfile::Portable));
            }
            if (aru::ui::menuItem(ui, "Profile: Dedicated Vulkan")) {
                static_cast<void>(setTargetProfile(state, TargetBuildProfile::DedicatedVulkan));
            }
            aru::ui::endMenu(ui);
        }
        if (aru::ui::beginMenu(ui, "Window")) {
            if (aru::ui::menuItem(ui, "Creator Mode")) {
                static_cast<void>(setLayerMode(state, EditorLayerMode::Creator));
            }
            if (aru::ui::menuItem(ui, "Builder Mode")) {
                static_cast<void>(setLayerMode(state, EditorLayerMode::Builder));
            }
            if (aru::ui::menuItem(ui, "Systems Mode")) {
                static_cast<void>(setLayerMode(state, EditorLayerMode::Systems));
            }
            aru::ui::endMenu(ui);
        }
        if (aru::ui::beginMenu(ui, "Help")) {
            if (aru::ui::menuItem(ui, "About Arunimesta")) {
                appendConsoleLog(state, "[Help] Arunimesta Engine — Editor Phase 5D");
            }
            aru::ui::endMenu(ui);
        }
        aru::ui::endMenuBar(ui);

        // 2. Grouped Toolbar (Row 2, 36px fixed)
        aru::ui::beginPanel(ui, "TopBar", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(36.0f),
            .padding        = aru::math::EdgeInsets::symmetric(6.0f, 2.0f),
            .gap            = 6.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = true
        });
        const bool isCreator = (state.layerMode == EditorLayerMode::Creator);
        const bool isBuilder = (state.layerMode == EditorLayerMode::Builder);
        const bool isSystems = (state.layerMode == EditorLayerMode::Systems);
        if (aru::ui::button(ui, "Creator", aru::ui::ButtonDesc{.selected = isCreator, .tone = isCreator ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setLayerMode(state, EditorLayerMode::Creator));
        }
        if (aru::ui::button(ui, "Builder", aru::ui::ButtonDesc{.selected = isBuilder, .tone = isBuilder ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setLayerMode(state, EditorLayerMode::Builder));
        }
        if (aru::ui::button(ui, "Systems", aru::ui::ButtonDesc{.selected = isSystems, .tone = isSystems ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setLayerMode(state, EditorLayerMode::Systems));
        }
        aru::ui::separatorVertical(ui, 20.0f);

        const bool isPortable = (state.targetProfile == TargetBuildProfile::Portable);
        const bool isVulkan   = (state.targetProfile == TargetBuildProfile::DedicatedVulkan);
        if (aru::ui::button(ui, "Portable", aru::ui::ButtonDesc{.selected = isPortable, .tone = isPortable ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setTargetProfile(state, TargetBuildProfile::Portable));
        }
        if (aru::ui::button(ui, "Vulkan", aru::ui::ButtonDesc{.selected = isVulkan, .tone = isVulkan ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setTargetProfile(state, TargetBuildProfile::DedicatedVulkan));
        }
        aru::ui::separatorVertical(ui, 20.0f);

        constexpr std::array<std::string_view, 4> toolLabels{"Sel", "Mov", "Rot", "Scl"};
        for (uint32_t i = 0u; i < static_cast<uint32_t>(toolLabels.size()); ++i) {
            const bool toolActive = (state.activeTransformTool == i);
            if (aru::ui::button(ui, toolLabels[i], aru::ui::ButtonDesc{.selected = toolActive, .tone = toolActive ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
                state.activeTransformTool = i;
            }
        }
        aru::ui::separatorVertical(ui, 20.0f);

        if (aru::ui::button(ui, "Play", aru::ui::ButtonDesc{.selected = state.playing, .tone = state.playing ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setPlaying(state, true));
        }
        if (aru::ui::button(ui, "Pause", aru::ui::ButtonDesc{.selected = !state.playing, .tone = (!state.playing) ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setPlaying(state, false));
        }
        if (aru::ui::button(ui, "Undo", aru::ui::ButtonDesc{.selected = false, .tone = aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(state.commandHistory.undo());
        }
        if (aru::ui::button(ui, "Redo", aru::ui::ButtonDesc{.selected = false, .tone = aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(state.commandHistory.redo());
        }
        aru::ui::spacer(ui);

        if (aru::ui::button(ui, "Theme", aru::ui::ButtonDesc{.selected = false, .tone = aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setDarkTheme(state, !state.darkTheme));
        }
        const aru::ui::UiRefreshMode refreshMode = ui.refreshMode();
        const bool                   isAuto      = (refreshMode == aru::ui::UiRefreshMode::Auto);
        const bool                   isPowerSave = (refreshMode == aru::ui::UiRefreshMode::PowerSaver);
        const bool                   isUncapped  = (refreshMode == aru::ui::UiRefreshMode::Uncapped);
        if (aru::ui::button(ui, "Auto", aru::ui::ButtonDesc{.selected = isAuto, .tone = isAuto ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            ui.setRefreshMode(aru::ui::UiRefreshMode::Auto);
        }
        if (aru::ui::button(ui, "60Hz", aru::ui::ButtonDesc{.selected = isPowerSave, .tone = isPowerSave ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            ui.setRefreshMode(aru::ui::UiRefreshMode::PowerSaver);
        }
        if (aru::ui::button(ui, "Uncapped", aru::ui::ButtonDesc{.selected = isUncapped, .tone = isUncapped ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            ui.setRefreshMode(aru::ui::UiRefreshMode::Uncapped);
        }
        aru::ui::endPanel(ui);

        // 3. Middle Area (Left Panel | Splitter | Center Viewport Column | Splitter | Right Inspector)
        const float leftRatio  = aru::math::clamp(state.leftSplitRatio, 0.12f, 0.40f);
        const float rightRatio = aru::math::clamp(state.rightSplitRatio, 0.55f, 0.88f);
        const float rightFrac  = aru::math::clamp(1.0f - rightRatio, 0.12f, 0.45f);
        const float middleFrac = aru::math::clamp(state.bottomSplitRatio, 0.35f, 0.85f);

        aru::ui::beginPanel(ui, "MiddleArea", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fraction(middleFrac),
            .padding        = {},
            .gap            = 0.0f,
            .drawBackground = false,
            .drawBorder     = false,
            .elevated       = false
        });

        // Left Panel
        aru::ui::beginPanel(ui, "LeftPanel", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = aru::ui::SizeSpec::fraction(leftRatio),
            .height         = aru::ui::SizeSpec::fill(),
            .padding        = aru::math::EdgeInsets::uniform(8.0f),
            .gap            = 6.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false
        });

        constexpr std::array<std::string_view, 3> creatorItems{"Triangle", "Camera", "Light"};
        constexpr std::array<std::string_view, 3> builderItems{"SceneRoot", "TriangleNode", "UiOverlay"};
        constexpr std::array<std::string_view, 4> systemsItems{"TrianglePass", "UiComposite", "SwapchainTarget", "FontAtlas"};

        std::span<const std::string_view> activeItems{};
        if (state.layerMode == EditorLayerMode::Creator) {
            aru::ui::label(ui, "Objects / Scene");
            activeItems = creatorItems;
        }
        else if (state.layerMode == EditorLayerMode::Builder) {
            aru::ui::label(ui, "Hierarchy");
            activeItems = builderItems;
        }
        else {
            aru::ui::label(ui, "Passes & Resources");
            activeItems = systemsItems;
        }

        static_cast<void>(aru::ui::searchBox(ui, "SceneSearch", "Search scene...", state.sceneSearchFilter));

        constexpr std::array<std::string_view, 4> rowScopes{"ItemRow0", "ItemRow1", "ItemRow2", "ItemRow3"};
        for (uint32_t i = 0u; i < static_cast<uint32_t>(activeItems.size()); ++i) {
            const std::string_view itemName = activeItems[i];
            if (!containsCaseInsensitive(itemName, state.sceneSearchFilter)) {
                continue;
            }
            ui.pushId(rowScopes[i]);
            aru::ui::beginPanel(ui, "Row", aru::ui::PanelDesc{
                .direction      = aru::ui::LayoutDirection::Row,
                .width          = aru::ui::SizeSpec::fill(),
                .height         = aru::ui::SizeSpec::fixed(32.0f),
                .padding        = {},
                .gap            = 4.0f,
                .drawBackground = false,
                .drawBorder     = false,
                .elevated       = false
            });
            const bool isSelected = (state.selectedItemIndex == i);
            if (aru::ui::button(ui, itemName, aru::ui::ButtonDesc{
                    .selected  = isSelected,
                    .tone      = isSelected ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default,
                    .width     = aru::ui::SizeSpec::fill(),
                    .alignLeft = true
                }).clicked) {
                state.selectedItemIndex = i;
            }
            if (aru::ui::button(ui, state.itemVisible[i] ? "[o]" : "[-]", aru::ui::ButtonDesc{
                    .selected  = false,
                    .tone      = aru::ui::ButtonTone::Ghost,
                    .width     = aru::ui::SizeSpec::fixed(32.0f),
                    .alignLeft = true
                }).clicked) {
                state.itemVisible[i] = !state.itemVisible[i];
            }
            aru::ui::endPanel(ui);
            ui.popId();
        }
        aru::ui::spacer(ui, aru::ui::SizeSpec::fixed(1.0f), aru::ui::SizeSpec::fill());
        aru::ui::label(ui, std::format("Selected idx: {}", state.selectedItemIndex));
        aru::ui::endPanel(ui);

        static_cast<void>(aru::ui::splitter(ui, "LeftSplitter", aru::ui::LayoutDirection::Row, state.leftSplitRatio, 0.12f, 0.40f));

        // Center Viewport Column (Slim Header + Viewport Slot)
        aru::ui::beginPanel(ui, "ViewportColumn", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fill(),
            .padding        = {},
            .gap            = 0.0f,
            .drawBackground = false,
            .drawBorder     = false,
            .elevated       = false
        });
        aru::ui::beginPanel(ui, "ViewportHeader", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(26.0f),
            .padding        = aru::math::EdgeInsets::symmetric(8.0f, 3.0f),
            .gap            = 8.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false
        });
        aru::ui::label(ui, std::format("Perspective | Lit | Shaded | Grid [{}] | Camera: 1.0x", state.gridEnabled ? "On" : "Off"));
        aru::ui::endPanel(ui);

        result.viewport = aru::ui::viewportSlot(ui, "MainViewport", viewportTextureId, aru::ui::SizeSpec::fill(), aru::ui::SizeSpec::fill());
        aru::ui::endPanel(ui);

        static_cast<void>(aru::ui::splitter(ui, "RightSplitter", aru::ui::LayoutDirection::Row, state.rightSplitRatio, 0.55f, 0.88f));

        // Right Inspector Panel
        aru::ui::beginPanel(ui, "RightPanel", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = aru::ui::SizeSpec::fraction(rightFrac),
            .height         = aru::ui::SizeSpec::fill(),
            .padding        = aru::math::EdgeInsets::uniform(8.0f),
            .gap            = 6.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false
        });
        aru::ui::label(ui, "Properties");
        constexpr std::array<std::string_view, 2> inspectorTabs{"Inspector", "Overrides"};
        static_cast<void>(aru::ui::tabBar(ui, "InspectorTabs", inspectorTabs, state.inspectorTabIndex));

        if (state.inspectorTabIndex == 0u) {
            if (aru::ui::collapsingHeader(ui, "State & Playback", state.secPlaybackOpen)) {
                bool playingToggle = state.playing;
                if (aru::ui::toggle(ui, "Playing", playingToggle)) {
                    static_cast<void>(setPlaying(state, playingToggle));
                }
            }

            if (aru::ui::collapsingHeader(ui, "Transform & Parameters", state.secTransformOpen)) {
                static_cast<void>(aru::ui::sliderFloatRow(ui, "Speed", state.triangleSpeed, 0.0f, 3.0f, std::format("{:.2f}x", state.triangleSpeed)));
                static_cast<void>(aru::ui::sliderFloatRow(ui, "Scale", state.triangleScale, 0.25f, 2.0f, std::format("{:.2f}x", state.triangleScale)));
            }

            if (state.layerMode == EditorLayerMode::Systems) {
                if (aru::ui::collapsingHeader(ui, "Graphics Pass", state.secGraphicsOpen)) {
                    bool wireframeToggle = state.wireframePipeline;
                    if (aru::ui::toggle(ui, "Wireframe", wireframeToggle)) {
                        static_cast<void>(setWireframe(state, wireframeToggle));
                    }
                    if (state.targetProfile == TargetBuildProfile::Portable) {
                        aru::ui::label(ui, "[Vulkan-only] Line fill");
                    }
                    else {
                        aru::ui::label(ui, "[Vulkan Active]");
                    }
                }
            }

            aru::ui::label(ui, std::format("Undo: {}  Redo: {}", state.commandHistory.undoCount(), state.commandHistory.redoCount()));
        }
        else {
            uint32_t hiddenCount = 0u;
            for (const bool vis : state.itemVisible) {
                if (!vis) {
                    ++hiddenCount;
                }
            }
            aru::ui::label(ui, std::format("Active Profile: {}", targetBuildProfileName(state.targetProfile)));
            aru::ui::label(ui, std::format("Wireframe Override: {}", state.wireframePipeline ? "On" : "Off"));
            aru::ui::label(ui, std::format("Hidden Overrides: {}", hiddenCount));
            aru::ui::label(ui, std::format("Viewport Grid: {}", state.gridEnabled ? "On" : "Off"));
        }
        aru::ui::endPanel(ui);

        aru::ui::endPanel(ui);

        // 4. Horizontal Splitter + Bottom Dock
        static_cast<void>(aru::ui::splitter(ui, "BottomSplitter", aru::ui::LayoutDirection::Column, state.bottomSplitRatio, 0.35f, 0.85f));

        aru::ui::beginPanel(ui, "BottomDock", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fill(),
            .padding        = aru::math::EdgeInsets::uniform(4.0f),
            .gap            = 4.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false
        });

        if (state.layerMode == EditorLayerMode::Creator) {
            constexpr std::array<std::string_view, 3> creatorTabs{"Visual Behavior", "Assets", "Sprite Micro-Editor"};
            static_cast<void>(aru::ui::tabBar(ui, "CreatorTabs", creatorTabs, state.bottomTabIndex));
            if (state.bottomTabIndex == 0u) {
                buildNodeChain(ui, "BehaviorCanvas", state.behaviorNodes);
            }
            else if (state.bottomTabIndex == 1u) {
                buildAssetList(ui);
            }
            else {
                aru::ui::label(ui, "Sprite Micro-Editor (8x8 / 16x16 grid queued)");
            }
        }
        else if (state.layerMode == EditorLayerMode::Builder) {
            constexpr std::array<std::string_view, 3> builderTabs{"Console / Logs", "Shaders", "Assets"};
            static_cast<void>(aru::ui::tabBar(ui, "BuilderTabs", builderTabs, state.bottomTabIndex));
            if (state.bottomTabIndex == 0u) {
                constexpr size_t maxVisibleLogs = 8u;
                const size_t     startIdx       = (state.consoleLogs.size() > maxVisibleLogs) ? (state.consoleLogs.size() - maxVisibleLogs) : 0u;
                for (size_t i = startIdx; i < state.consoleLogs.size(); ++i) {
                    aru::ui::label(ui, state.consoleLogs[i]);
                }
            }
            else if (state.bottomTabIndex == 1u) {
                aru::ui::label(ui, "triangle.slang  [Vertex / Fragment]");
                aru::ui::label(ui, "ui.slang        [SDF / Bindless]");
            }
            else {
                buildAssetList(ui);
            }
        }
        else {
            constexpr std::array<std::string_view, 2> systemsTabs{"Render Graph", "Memory Budget"};
            static_cast<void>(aru::ui::tabBar(ui, "SystemsTabs", systemsTabs, state.bottomTabIndex));
            if (state.bottomTabIndex == 0u) {
                buildNodeChain(ui, "RenderGraphCanvas", state.renderGraphNodes);
            }
            else {
                const double vramMb = static_cast<double>(stats.vramAllocatedBytes) / (1024.0 * 1024.0);
                aru::ui::label(ui, std::format("Allocations: {}", stats.allocationCount));
                aru::ui::label(ui, std::format("VRAM: {:.2f} MB ({} B)", vramMb, stats.vramAllocatedBytes));
                aru::ui::label(ui, std::format("Validation Errors: {}  Warnings: {}", stats.validationErrors, stats.validationWarnings));
                aru::ui::label(ui, std::format("Draw Commands: {}  Layout Nodes: {}", stats.drawCommands, stats.layoutNodes));
            }
        }

        aru::ui::endPanel(ui);

        // 5. Status Bar (24px fixed)
        aru::ui::beginPanel(ui, "StatusBar", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(24.0f),
            .padding        = aru::math::EdgeInsets::symmetric(8.0f, 2.0f),
            .gap            = 16.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = true
        });
        aru::ui::label(ui, std::format("Mode: {}", editorLayerModeName(state.layerMode)));
        aru::ui::label(ui, std::format("Profile: {}", targetBuildProfileName(state.targetProfile)));
        aru::ui::label(ui, std::format("Hint: {}", refreshHintName(stats.lastHint)));
        aru::ui::label(ui, std::format("FPS: {:.1f}", stats.fps));
        aru::ui::label(ui, std::format("GPU Draws: {}", stats.gpuDrawCalls));
        aru::ui::label(ui, std::format("UI Prims: {}", stats.drawCommands));
        aru::ui::label(ui, std::format("ValErr: {}", stats.validationErrors));
        aru::ui::endPanel(ui);

        // Keep active UI theme synchronized with state (covers button clicks, Undo/Redo, and external calls).
        const aru::ui::ThemeTokens desiredTheme = state.darkTheme
            ? aru::ui::darkDefaultTheme()
            : aru::ui::wireframeNeutralTheme();
        if (ui.theme().bgCanvas != desiredTheme.bgCanvas) {
            ui.setTheme(desiredTheme);
            result.themeChanged = true;
        }

        return result;
    }
}
