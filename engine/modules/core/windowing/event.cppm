module;
#include <cstdint>

export module aru.core:windowing.Event;

export namespace aru::windowing {
    enum class KeyCode : uint32_t {
        Unknown      = 0,
        Escape       = 1,
        Enter        = 2,
        Space        = 3,
        Tab          = 4,
        Backspace    = 5,
        Left         = 6,
        Right        = 7,
        Up           = 8,
        Down         = 9,
        A            = 10,
        B            = 11,
        C            = 12,
        D            = 13,
        E            = 14,
        F            = 15,
        G            = 16,
        H            = 17,
        I            = 18,
        J            = 19,
        K            = 20,
        L            = 21,
        M            = 22,
        N            = 23,
        O            = 24,
        P            = 25,
        Q            = 26,
        R            = 27,
        S            = 28,
        T            = 29,
        U            = 30,
        V            = 31,
        W            = 32,
        X            = 33,
        Y            = 34,
        Z            = 35,
        Num0         = 36,
        Num1         = 37,
        Num2         = 38,
        Num3         = 39,
        Num4         = 40,
        Num5         = 41,
        Num6         = 42,
        Num7         = 43,
        Num8         = 44,
        Num9         = 45,
        F1           = 46,
        F2           = 47,
        F3           = 48,
        F4           = 49,
        F5           = 50,
        F6           = 51,
        F7           = 52,
        F8           = 53,
        F9           = 54,
        F10          = 55,
        F11          = 56,
        F12          = 57,
        LeftShift    = 58,
        RightShift   = 59,
        LeftControl  = 60,
        RightControl = 61,
        LeftAlt      = 62,
        RightAlt     = 63,
        Delete       = 64,
        Count        = 65
    };

    enum class MouseButton : uint32_t {
        Left   = 0,
        Right  = 1,
        Middle = 2,
        Extra1 = 3,
        Extra2 = 4,
        Count  = 5
    };

    enum class KeyModifier : uint32_t {
        None    = 0x00000000,
        Shift   = 0x00000001,
        Control = 0x00000002,
        Alt     = 0x00000004,
        Super   = 0x00000008,
        FlagMax = 0xFFFFFFFF
    };

    using KeyModifierFlagBits = uint32_t;

    enum class EventType : uint32_t {
        None                 = 0,
        WindowCloseRequested = 1,
        WindowResized        = 2,
        WindowMinimized      = 3,
        WindowRestored       = 4,
        WindowFocused        = 5,
        WindowUnfocused      = 6,
        KeyDown              = 7,
        KeyUp                = 8,
        MouseMoved           = 9,
        MouseButtonDown      = 10,
        MouseButtonUp        = 11,
        MouseScrolled        = 12,
        TextInput            = 13
    };

    inline constexpr auto infinite_wait_ms = uint32_t{0xFFFFFFFFu};

    struct Event {
        EventType           type{EventType::None};
        uint32_t            window_id{0u};
        uint32_t            width{0u};
        uint32_t            height{0u};
        KeyCode             key{KeyCode::Unknown};
        KeyModifierFlagBits modifiers{0u};
        MouseButton         mouse_button{MouseButton::Left};
        int32_t             mouse_x{0};
        int32_t             mouse_y{0};
        float               scroll_delta_x{0.0f};
        float               scroll_delta_y{0.0f};
        uint32_t            codepoint{0u};
        bool                repeated{false};
    };
}
