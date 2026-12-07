#ifndef DOT_WINDOW_H
#define DOT_WINDOW_H

enum { DOT_WINDOW_TEXT_MAX = 64 };

ReflectEnum(u32, DOT_WindowModeKind, 
{
    DOT_WindowModeKind_Fullscreen,
    DOT_WindowModeKind_Maximized,
    DOT_WindowModeKind_Windowed,
});

#define DOT_WINDOW_SYSTEM_KINDS(X) \
    X(DOT_WindowSystemKind, Default) \
    X(DOT_WindowSystemKind, X11) \
    X(DOT_WindowSystemKind, Wayland)
DOT_ENUM_REFLECT_TYPED(i32, DOT_WindowSystemKind, DOT_WINDOW_SYSTEM_KINDS)

ReflectEnum(u32, DOT_KeyKind,
{
    DOT_KeyKind_Escape,
    DOT_KeyKind_Backtick,
    DOT_KeyKind_0,
    DOT_KeyKind_1,
    DOT_KeyKind_2,
    DOT_KeyKind_3,
    DOT_KeyKind_4,
    DOT_KeyKind_5,
    DOT_KeyKind_6,
    DOT_KeyKind_7,
    DOT_KeyKind_8,
    DOT_KeyKind_9,
    DOT_KeyKind_Minus,
    DOT_KeyKind_Equal,
    DOT_KeyKind_Backspace,
    DOT_KeyKind_Tab,
    DOT_KeyKind_Space,
    DOT_KeyKind_A,
    DOT_KeyKind_B,
    DOT_KeyKind_C,
    DOT_KeyKind_D,
    DOT_KeyKind_E,
    DOT_KeyKind_F,
    DOT_KeyKind_G,
    DOT_KeyKind_H,
    DOT_KeyKind_I,
    DOT_KeyKind_J,
    DOT_KeyKind_K,
    DOT_KeyKind_L,
    DOT_KeyKind_M,
    DOT_KeyKind_N,
    DOT_KeyKind_O,
    DOT_KeyKind_P,
    DOT_KeyKind_Q,
    DOT_KeyKind_R,
    DOT_KeyKind_S,
    DOT_KeyKind_T,
    DOT_KeyKind_U,
    DOT_KeyKind_V,
    DOT_KeyKind_W,
    DOT_KeyKind_X,
    DOT_KeyKind_Y,
    DOT_KeyKind_Z,
    DOT_KeyKind_Period,
    DOT_KeyKind_Comma,
    DOT_KeyKind_Slash,
    DOT_KeyKind_Bracket,
    DOT_KeyKind_CloseBracket,
    DOT_KeyKind_Semicolon,
    DOT_KeyKind_Apostrophe,
    DOT_KeyKind_BackSlash,
    DOT_KeyKind_Return,
    DOT_KeyKind_Delete,
    DOT_KeyKind_F1,
    DOT_KeyKind_F2,
    DOT_KeyKind_F3,
    DOT_KeyKind_F4,
    DOT_KeyKind_F5,
    DOT_KeyKind_F6,
    DOT_KeyKind_F7,
    DOT_KeyKind_F8,
    DOT_KeyKind_F9,
    DOT_KeyKind_F10,
    DOT_KeyKind_F11,
    DOT_KeyKind_F12,
    DOT_KeyKind_F13,
    DOT_KeyKind_F14,
    DOT_KeyKind_F15,
    DOT_KeyKind_F16,
    DOT_KeyKind_F17,
    DOT_KeyKind_F18,
    DOT_KeyKind_F19,
    DOT_KeyKind_F20,
    DOT_KeyKind_F21,
    DOT_KeyKind_F22,
    DOT_KeyKind_F23,
    DOT_KeyKind_F24,
    DOT_KeyKind_F25,
    DOT_KeyKind_CapsLock,
    DOT_KeyKind_ShiftL,
    DOT_KeyKind_ControlL,
    DOT_KeyKind_AltL,
    DOT_KeyKind_SuperL,
    DOT_KeyKind_ShiftR,
    DOT_KeyKind_ControlR,
    DOT_KeyKind_AltR,
    DOT_KeyKind_SuperR,
    DOT_KeyKind_Up,
    DOT_KeyKind_Down,
    DOT_KeyKind_Left,
    DOT_KeyKind_Right,
    DOT_KeyKind_Insert,
    DOT_KeyKind_Menu,
    DOT_KeyKind_End,
    DOT_KeyKind_Home,
    DOT_KeyKind_PageUp,
    DOT_KeyKind_PageDown,
    DOT_KeyKind_NumLock,
    DOT_KeyKind_PadSlash,
    DOT_KeyKind_PadMultiply,
    DOT_KeyKind_PadPlus,
    DOT_KeyKind_PadMinus,
    DOT_KeyKind_PadEqual,
    DOT_KeyKind_Pad1,
    DOT_KeyKind_Pad2,
    DOT_KeyKind_Pad3,
    DOT_KeyKind_Pad4,
    DOT_KeyKind_Pad5,
    DOT_KeyKind_Pad6,
    DOT_KeyKind_Pad7,
    DOT_KeyKind_Pad8,
    DOT_KeyKind_Pad9,
    DOT_KeyKind_Pad0,
    DOT_KeyKind_PadPeriod,
    DOT_KeyKind_PadReturn,
    DOT_KeyKind_ScrollLock,
    DOT_KeyKind_PrintScreen,
    DOT_KeyKind_Pause,
    DOT_KeyKind_World1,
    DOT_KeyKind_World2,
    DOT_KeyKind_Count,
});

ReflectEnum(u32, DOT_MouseButtonKind,
{
    DOT_MouseButtonKind_Left,
    DOT_MouseButtonKind_Middle,
    DOT_MouseButtonKind_Right,
    DOT_MouseButtonKind_Misc1,
    DOT_MouseButtonKind_Misc2,
    DOT_MouseButtonKind_Misc3,
    DOT_MouseButtonKind_Misc4,
    DOT_MouseButtonKind_Misc5,
    DOT_MouseButtonKind_Count,
});

typedef u32 DOT_KeyModFlags;
enum
{
    DOT_KeyModBit_CapsLock   = 1 << 0,
    DOT_KeyModBit_NumLock    = 1 << 1,
    DOT_KeyModBit_Control    = 1 << 2,
    DOT_KeyModBit_Alt        = 1 << 3,
    DOT_KeyModBit_Shift      = 1 << 4,
    DOT_KeyModBit_Super      = 1 << 5,
    DOT_KeyModBit_ScrollLock = 1 << 6,
};

// Input state of one poll, plain data the game can read
typedef struct DOT_Input
{
    // Sum of this poll's raw mouse motion. RGFW_getMousef32xtor keeps only the last event.
    f32x2           mouse_delta;
    f32x2           scroll;
    i32x2           mouse_pos;
    u32             text[DOT_WINDOW_TEXT_MAX];
    u32             text_len;
    DOT_KeyModFlags key_mods;
    b8              key_down[DOT_KeyKind_Count];
    b8              key_pressed[DOT_KeyKind_Count];
    b8              mouse_down[DOT_MouseButtonKind_Count];
    b8              mouse_pressed[DOT_MouseButtonKind_Count];
    b8              mouse_captured;
}DOT_Input;

typedef struct DOT_Window
{
    void     *backend;
    DOT_Input input;
}DOT_Window;

DOT_ENGINE_API i32x2 dot_window_get_size(DOT_Window *window);
DOT_ENGINE_API void  dot_window_set_mouse_capture(DOT_Window *window, b32 capture);

internal void            dot_window_set_system(i32 kind);
internal void            dot_window_init(DOT_Window *window, String8 window_name);
internal void            dot_window_shutdown(DOT_Window *window);
internal void            dot_window_poll_events(DOT_Window *window);
internal b32             dot_window_should_close(DOT_Window *window);
internal b32             dot_window_is_minimized(DOT_Window *window);
internal i32x2           dot_window_get_framebuffer_size(DOT_Window *window);
internal OS_NativeWindow dot_window_get_native(DOT_Window *window);
internal String8         dot_window_get_clipboard(void);
internal void            dot_window_set_clipboard(String8 text);

#endif // !DOT_WINDOW_H
