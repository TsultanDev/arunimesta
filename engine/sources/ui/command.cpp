module;
#include <cstddef>
#include <expected>
#include <string>
#include <string_view>

module aru.ui;

import aru.core;
import :Command;

namespace aru::ui {
    CommandHistory::CommandHistory(size_t maxDepthLimit) noexcept
        : maxDepth(maxDepthLimit) {
    }

    const CommandHandler* CommandHistory::findHandler(CommandTypeId typeId) const noexcept {
        for (const CommandHandler& handler : handlers) {
            if (handler.typeId == typeId) {
                return &handler;
            }
        }
        return nullptr;
    }

    aru::base::Result<void> CommandHistory::registerHandler(CommandHandler handler) {
        if (handler.apply == nullptr || handler.undo == nullptr) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::InvalidArgument,
                "CommandHandler requires non-null apply and undo callbacks."
            );
        }
        if (findHandler(handler.typeId) != nullptr) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::AlreadyExists,
                "CommandHandler with the given typeId is already registered."
            );
        }
        handlers.push_back(handler);
        return {};
    }

    aru::base::Result<void> CommandHistory::execute(const Command& command) {
        const CommandHandler* handler = findHandler(command.typeId);
        if (handler == nullptr) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::NotFound,
                "No CommandHandler registered for the given command typeId."
            );
        }
        const aru::base::Result<void> applyResult = handler->apply(handler->userState, command.payload);
        if (!applyResult.has_value()) {
            return applyResult;
        }

        if (cursor < history.size()) {
            history.erase(history.begin() + static_cast<std::ptrdiff_t>(cursor), history.end());
        }

        if (maxDepth > 0u) {
            history.push_back(command);
            if (history.size() > maxDepth) {
                history.erase(history.begin());
            }
            cursor = history.size();
        }
        else {
            history.clear();
            cursor = 0u;
        }
        return {};
    }

    aru::base::Result<bool> CommandHistory::undo() {
        if (cursor == 0u) {
            return false;
        }
        const Command&        command = history[cursor - 1u];
        const CommandHandler* handler = findHandler(command.typeId);
        if (handler == nullptr) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::NotFound,
                "No CommandHandler registered for command undo."
            );
        }
        const aru::base::Result<void> undoResult = handler->undo(handler->userState, command.payload);
        if (!undoResult.has_value()) {
            return std::unexpected(undoResult.error());
        }
        --cursor;
        return true;
    }

    aru::base::Result<bool> CommandHistory::redo() {
        if (cursor >= history.size()) {
            return false;
        }
        const Command&        command = history[cursor];
        const CommandHandler* handler = findHandler(command.typeId);
        if (handler == nullptr) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::NotFound,
                "No CommandHandler registered for command redo."
            );
        }
        const aru::base::Result<void> applyResult = handler->apply(handler->userState, command.payload);
        if (!applyResult.has_value()) {
            return std::unexpected(applyResult.error());
        }
        ++cursor;
        return true;
    }

    bool CommandHistory::canUndo() const noexcept {
        return cursor > 0u;
    }

    bool CommandHistory::canRedo() const noexcept {
        return cursor < history.size();
    }

    size_t CommandHistory::undoCount() const noexcept {
        return cursor;
    }

    size_t CommandHistory::redoCount() const noexcept {
        return history.size() - cursor;
    }

    std::string_view CommandHistory::lastUndoLabel() const noexcept {
        if (!canUndo()) {
            return {};
        }
        return history[cursor - 1u].label;
    }

    std::string_view CommandHistory::lastRedoLabel() const noexcept {
        if (!canRedo()) {
            return {};
        }
        return history[cursor].label;
    }

    void CommandHistory::clear() noexcept {
        history.clear();
        cursor = 0u;
    }
}
