module;
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

export module aru.ui:Command;

import aru.core;

export namespace aru::ui {
    using CommandTypeId = uint32_t;

    inline constexpr size_t maxCommandPayloadBytes = 64u;

    struct CommandPayload {
        std::array<std::byte, maxCommandPayloadBytes> bytes{};
        uint32_t                                      size{0u};
    };

    template <typename T>
    [[nodiscard]] CommandPayload packCommandPayload(const T& value) noexcept {
        static_assert(std::is_trivially_copyable_v<T>, "Command payload type must be trivially copyable.");
        static_assert(sizeof(T) <= maxCommandPayloadBytes, "Command payload type exceeds maxCommandPayloadBytes.");

        CommandPayload payload{};
        std::memcpy(payload.bytes.data(), &value, sizeof(T));
        payload.size = static_cast<uint32_t>(sizeof(T));
        return payload;
    }

    template <typename T>
    [[nodiscard]] std::optional<T> unpackCommandPayload(const CommandPayload& payload) noexcept {
        static_assert(std::is_trivially_copyable_v<T>, "Command payload type must be trivially copyable.");
        static_assert(sizeof(T) <= maxCommandPayloadBytes, "Command payload type exceeds maxCommandPayloadBytes.");

        if (payload.size != static_cast<uint32_t>(sizeof(T))) {
            return std::nullopt;
        }
        T out{};
        std::memcpy(&out, payload.bytes.data(), sizeof(T));
        return out;
    }

    struct Command {
        CommandTypeId  typeId{0u};
        std::string    label{};
        CommandPayload payload{};
    };

    using CommandApplyFn = aru::base::Result<void> (*)(void* userState, const CommandPayload& payload);
    using CommandUndoFn  = aru::base::Result<void> (*)(void* userState, const CommandPayload& payload);

    struct CommandHandler {
        CommandTypeId  typeId{0u};
        CommandApplyFn apply{};
        CommandUndoFn  undo{};
        void*          userState{};
    };

    class CommandHistory {
        std::vector<CommandHandler> handlers{};
        std::vector<Command>        history{};
        size_t                      cursor{0u};
        size_t                      maxDepth{128u};

        [[nodiscard]] const CommandHandler* findHandler(CommandTypeId typeId) const noexcept;

        public:
        explicit CommandHistory(size_t maxDepthLimit = 128u) noexcept;

        [[nodiscard]] aru::base::Result<void> registerHandler(CommandHandler handler);
        [[nodiscard]] aru::base::Result<void> execute(const Command& command);
        [[nodiscard]] aru::base::Result<bool> undo();
        [[nodiscard]] aru::base::Result<bool> redo();

        [[nodiscard]] bool             canUndo() const noexcept;
        [[nodiscard]] bool             canRedo() const noexcept;
        [[nodiscard]] size_t           undoCount() const noexcept;
        [[nodiscard]] size_t           redoCount() const noexcept;
        [[nodiscard]] std::string_view lastUndoLabel() const noexcept;
        [[nodiscard]] std::string_view lastRedoLabel() const noexcept;

        void clear() noexcept;
    };
}
