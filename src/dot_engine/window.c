DOT_BOOT_SETTING(u32,"Window", dot_g_window_mode, DOT_WindowModeKind_Windowed);
DOT_BOOT_SETTING(u32,"Window", dot_g_window_system, DOT_WindowSystemKind_Default);
DOT_BOOT_SETTING(i32x2,"Window", dot_g_window_dimension, { 720, 1080 });

internal read_only RGFW_key dot_window_rgfw_keys[DOT_KeyKind_Count] = {
    [DOT_KeyKind_Escape]       = RGFW_keyEscape,
    [DOT_KeyKind_Backtick]     = RGFW_keyBacktick,
    [DOT_KeyKind_0]            = RGFW_key0,
    [DOT_KeyKind_1]            = RGFW_key1,
    [DOT_KeyKind_2]            = RGFW_key2,
    [DOT_KeyKind_3]            = RGFW_key3,
    [DOT_KeyKind_4]            = RGFW_key4,
    [DOT_KeyKind_5]            = RGFW_key5,
    [DOT_KeyKind_6]            = RGFW_key6,
    [DOT_KeyKind_7]            = RGFW_key7,
    [DOT_KeyKind_8]            = RGFW_key8,
    [DOT_KeyKind_9]            = RGFW_key9,
    [DOT_KeyKind_Minus]        = RGFW_keyMinus,
    [DOT_KeyKind_Equal]        = RGFW_keyEqual,
    [DOT_KeyKind_Backspace]    = RGFW_keyBackSpace,
    [DOT_KeyKind_Tab]          = RGFW_keyTab,
    [DOT_KeyKind_Space]        = RGFW_keySpace,
    [DOT_KeyKind_A]            = RGFW_keyA,
    [DOT_KeyKind_B]            = RGFW_keyB,
    [DOT_KeyKind_C]            = RGFW_keyC,
    [DOT_KeyKind_D]            = RGFW_keyD,
    [DOT_KeyKind_E]            = RGFW_keyE,
    [DOT_KeyKind_F]            = RGFW_keyF,
    [DOT_KeyKind_G]            = RGFW_keyG,
    [DOT_KeyKind_H]            = RGFW_keyH,
    [DOT_KeyKind_I]            = RGFW_keyI,
    [DOT_KeyKind_J]            = RGFW_keyJ,
    [DOT_KeyKind_K]            = RGFW_keyK,
    [DOT_KeyKind_L]            = RGFW_keyL,
    [DOT_KeyKind_M]            = RGFW_keyM,
    [DOT_KeyKind_N]            = RGFW_keyN,
    [DOT_KeyKind_O]            = RGFW_keyO,
    [DOT_KeyKind_P]            = RGFW_keyP,
    [DOT_KeyKind_Q]            = RGFW_keyQ,
    [DOT_KeyKind_R]            = RGFW_keyR,
    [DOT_KeyKind_S]            = RGFW_keyS,
    [DOT_KeyKind_T]            = RGFW_keyT,
    [DOT_KeyKind_U]            = RGFW_keyU,
    [DOT_KeyKind_V]            = RGFW_keyV,
    [DOT_KeyKind_W]            = RGFW_keyW,
    [DOT_KeyKind_X]            = RGFW_keyX,
    [DOT_KeyKind_Y]            = RGFW_keyY,
    [DOT_KeyKind_Z]            = RGFW_keyZ,
    [DOT_KeyKind_Period]       = RGFW_keyPeriod,
    [DOT_KeyKind_Comma]        = RGFW_keyComma,
    [DOT_KeyKind_Slash]        = RGFW_keySlash,
    [DOT_KeyKind_Bracket]      = RGFW_keyBracket,
    [DOT_KeyKind_CloseBracket] = RGFW_keyCloseBracket,
    [DOT_KeyKind_Semicolon]    = RGFW_keySemicolon,
    [DOT_KeyKind_Apostrophe]   = RGFW_keyApostrophe,
    [DOT_KeyKind_BackSlash]    = RGFW_keyBackSlash,
    [DOT_KeyKind_Return]       = RGFW_keyReturn,
    [DOT_KeyKind_Delete]       = RGFW_keyDelete,
    [DOT_KeyKind_F1]           = RGFW_keyF1,
    [DOT_KeyKind_F2]           = RGFW_keyF2,
    [DOT_KeyKind_F3]           = RGFW_keyF3,
    [DOT_KeyKind_F4]           = RGFW_keyF4,
    [DOT_KeyKind_F5]           = RGFW_keyF5,
    [DOT_KeyKind_F6]           = RGFW_keyF6,
    [DOT_KeyKind_F7]           = RGFW_keyF7,
    [DOT_KeyKind_F8]           = RGFW_keyF8,
    [DOT_KeyKind_F9]           = RGFW_keyF9,
    [DOT_KeyKind_F10]          = RGFW_keyF10,
    [DOT_KeyKind_F11]          = RGFW_keyF11,
    [DOT_KeyKind_F12]          = RGFW_keyF12,
    [DOT_KeyKind_F13]          = RGFW_keyF13,
    [DOT_KeyKind_F14]          = RGFW_keyF14,
    [DOT_KeyKind_F15]          = RGFW_keyF15,
    [DOT_KeyKind_F16]          = RGFW_keyF16,
    [DOT_KeyKind_F17]          = RGFW_keyF17,
    [DOT_KeyKind_F18]          = RGFW_keyF18,
    [DOT_KeyKind_F19]          = RGFW_keyF19,
    [DOT_KeyKind_F20]          = RGFW_keyF20,
    [DOT_KeyKind_F21]          = RGFW_keyF21,
    [DOT_KeyKind_F22]          = RGFW_keyF22,
    [DOT_KeyKind_F23]          = RGFW_keyF23,
    [DOT_KeyKind_F24]          = RGFW_keyF24,
    [DOT_KeyKind_F25]          = RGFW_keyF25,
    [DOT_KeyKind_CapsLock]     = RGFW_keyCapsLock,
    [DOT_KeyKind_ShiftL]       = RGFW_keyShiftL,
    [DOT_KeyKind_ControlL]     = RGFW_keyControlL,
    [DOT_KeyKind_AltL]         = RGFW_keyAltL,
    [DOT_KeyKind_SuperL]       = RGFW_keySuperL,
    [DOT_KeyKind_ShiftR]       = RGFW_keyShiftR,
    [DOT_KeyKind_ControlR]     = RGFW_keyControlR,
    [DOT_KeyKind_AltR]         = RGFW_keyAltR,
    [DOT_KeyKind_SuperR]       = RGFW_keySuperR,
    [DOT_KeyKind_Up]           = RGFW_keyUp,
    [DOT_KeyKind_Down]         = RGFW_keyDown,
    [DOT_KeyKind_Left]         = RGFW_keyLeft,
    [DOT_KeyKind_Right]        = RGFW_keyRight,
    [DOT_KeyKind_Insert]       = RGFW_keyInsert,
    [DOT_KeyKind_Menu]         = RGFW_keyMenu,
    [DOT_KeyKind_End]          = RGFW_keyEnd,
    [DOT_KeyKind_Home]         = RGFW_keyHome,
    [DOT_KeyKind_PageUp]       = RGFW_keyPageUp,
    [DOT_KeyKind_PageDown]     = RGFW_keyPageDown,
    [DOT_KeyKind_NumLock]      = RGFW_keyNumLock,
    [DOT_KeyKind_PadSlash]     = RGFW_keyPadSlash,
    [DOT_KeyKind_PadMultiply]  = RGFW_keyPadMultiply,
    [DOT_KeyKind_PadPlus]      = RGFW_keyPadPlus,
    [DOT_KeyKind_PadMinus]     = RGFW_keyPadMinus,
    [DOT_KeyKind_PadEqual]     = RGFW_keyPadEqual,
    [DOT_KeyKind_Pad1]         = RGFW_keyPad1,
    [DOT_KeyKind_Pad2]         = RGFW_keyPad2,
    [DOT_KeyKind_Pad3]         = RGFW_keyPad3,
    [DOT_KeyKind_Pad4]         = RGFW_keyPad4,
    [DOT_KeyKind_Pad5]         = RGFW_keyPad5,
    [DOT_KeyKind_Pad6]         = RGFW_keyPad6,
    [DOT_KeyKind_Pad7]         = RGFW_keyPad7,
    [DOT_KeyKind_Pad8]         = RGFW_keyPad8,
    [DOT_KeyKind_Pad9]         = RGFW_keyPad9,
    [DOT_KeyKind_Pad0]         = RGFW_keyPad0,
    [DOT_KeyKind_PadPeriod]    = RGFW_keyPadPeriod,
    [DOT_KeyKind_PadReturn]    = RGFW_keyPadReturn,
    [DOT_KeyKind_ScrollLock]   = RGFW_keyScrollLock,
    [DOT_KeyKind_PrintScreen]  = RGFW_keyPrintScreen,
    [DOT_KeyKind_Pause]        = RGFW_keyPause,
    [DOT_KeyKind_World1]       = RGFW_keyWorld1,
    [DOT_KeyKind_World2]       = RGFW_keyWorld2,
};

internal read_only RGFW_mouseButton dot_window_rgfw_mouse_buttons[DOT_MouseButtonKind_Count] = {
    [DOT_MouseButtonKind_Left]   = RGFW_mouseLeft,
    [DOT_MouseButtonKind_Middle] = RGFW_mouseMiddle,
    [DOT_MouseButtonKind_Right]  = RGFW_mouseRight,
    [DOT_MouseButtonKind_Misc1]  = RGFW_mouseMisc1,
    [DOT_MouseButtonKind_Misc2]  = RGFW_mouseMisc2,
    [DOT_MouseButtonKind_Misc3]  = RGFW_mouseMisc3,
    [DOT_MouseButtonKind_Misc4]  = RGFW_mouseMisc4,
    [DOT_MouseButtonKind_Misc5]  = RGFW_mouseMisc5,
};

internal DOT_KeyModFlags
dot_key_mod_flags_from_rgfw_keymod(RGFW_keymod mod)
{
    DOT_KeyModFlags flags = 0;
    if(mod & RGFW_modCapsLock){   flags |= DOT_KeyModBit_CapsLock;   }
    if(mod & RGFW_modNumLock){    flags |= DOT_KeyModBit_NumLock;    }
    if(mod & RGFW_modControl){    flags |= DOT_KeyModBit_Control;    }
    if(mod & RGFW_modAlt){        flags |= DOT_KeyModBit_Alt;        }
    if(mod & RGFW_modShift){      flags |= DOT_KeyModBit_Shift;      }
    if(mod & RGFW_modSuper){      flags |= DOT_KeyModBit_Super;      }
    if(mod & RGFW_modScrollLock){ flags |= DOT_KeyModBit_ScrollLock; }
    return(flags);
}

internal RGFW_window*
dot_window_rgfw(DOT_Window *window)
{
    return(cast(RGFW_window*)window->backend);
}

internal void
dot_window_set_system(i32 kind)
{
    dot_g_window_system = cast(u32) kind;
}

internal void
dot_window_init(DOT_Window *window, String8 window_name)
{
    DOT_WindowSystemKind window_system = cast(DOT_WindowSystemKind) dot_g_window_system;
    RGFW_initFlags init_flags = 0;
    if(window_system == DOT_WindowSystemKind_X11){
        init_flags = RGFW_initX11;
    }
    i32 init_result = RGFW_init(window_name.cstr, init_flags);
    Assert(init_result >= 0, "RGFW_init failed ({})", fmt_int(init_result));
    if(window_system == DOT_WindowSystemKind_Wayland && !RGFW_usingWayland()){
        log_warning("Wayland was requested but is unavailable, using X11");
    }
    RGFW_windowFlags flags = RGFW_windowAllowDND;
    switch(cast(DOT_WindowModeKind) dot_g_window_mode){
    case DOT_WindowModeKind_Fullscreen: flags |= RGFW_windowFullscreen; break;
    case DOT_WindowModeKind_Maximized:  flags |= RGFW_windowMaximize;   break;
    case DOT_WindowModeKind_Windowed:
        // Centering reads the primary monitor, and upstream RGFW has no monitors on Wayland yet.
        // Wayland compositors place windows themselves anyway.
        if(!RGFW_usingWayland()){
            flags |= RGFW_windowCenter;
        }
    break;
    default: log_warning("Unknown window mode {}", fmt_uint(dot_g_window_mode)); break;
    }
    dot_g_window_dimension.x = DOT_MAX(dot_g_window_dimension.x, 500);
    dot_g_window_dimension.y = DOT_MAX(dot_g_window_dimension.y, 500);
    RGFW_window *rgfw = RGFW_createWindow("Super Final DOT Engine", 0, 0, dot_g_window_dimension.x, dot_g_window_dimension.y, flags);
    RGFW_window_setExitKey(rgfw, RGFW_keyEscape);
    window->backend = rgfw;
}

internal void
dot_window_shutdown(DOT_Window *window)
{
    RGFW_window_close(dot_window_rgfw(window));
    RGFW_deinit();
}

internal i32x2
dot_window_get_framebuffer_size(DOT_Window *window)
{
    // Without a monitor RGFW has no pixel ratio (and asking dereferences a null monitor), which
    // happens on Wayland because upstream drops the outputs at init: assume a ratio of 1.
    i32x2 e = {0};
    size_t monitor_count = 0;
    RGFW_getMonitorsPtr(0, NULL, &monitor_count);
    RGFW_window *rgfw = dot_window_rgfw(window);
    b32 got_pixel_size = monitor_count != 0 && RGFW_window_getSizeInPixels(rgfw, &e.x, &e.y);
    if(!got_pixel_size){
        RGFW_window_getSize(rgfw, &e.x, &e.y);
    }
    return e;
}

i32x2
dot_window_get_size(DOT_Window *window)
{
    i32x2 e = {0};
    RGFW_window_getSize(dot_window_rgfw(window), &e.x, &e.y);
    return e;
}

internal void
dot_window_poll_events(DOT_Window *window)
{
    RGFW_window *rgfw = dot_window_rgfw(window);
    DOT_Input *input = &window->input;
    RGFW_event event;
    input->mouse_delta = (f32x2){0};
    input->scroll      = (f32x2){0};
    input->text_len    = 0;
    while(RGFW_window_checkEvent(rgfw, &event)){
        if(event.type == RGFW_mouseScroll){
            input->scroll.x += event.delta.x;
            input->scroll.y += event.delta.y;
        }
        if(event.type == RGFW_keyChar && input->text_len < DOT_WINDOW_TEXT_MAX){
            input->text[input->text_len++] = event.keyChar.value;
        }
        if(event.type == RGFW_mouseRawMotion){
            input->mouse_delta.x += event.delta.x;
            input->mouse_delta.y += event.delta.y;
        }
        if(event.type == RGFW_keyPressed || event.type == RGFW_keyReleased){
            input->key_mods = dot_key_mod_flags_from_rgfw_keymod(event.key.mod);
        }
        // RGFW's built-in exit key relies on RGFW_window_isKeyDown, which is
        // gated behind RGFW_window_isInFocus -- on this Wayland backend that
        // focus flag isn't being set reliably, so the exit key silently never
        // fires. React to the raw key press instead: it only depends on the
        // event actually reaching us, not on RGFW's internal focus bookkeeping.
        if(event.type == RGFW_keyPressed && event.key.value == RGFW_keyEscape){
            RGFW_window_setShouldClose(rgfw, RGFW_TRUE);
        }
    }

    for(u32 i = 0; i < DOT_KeyKind_Count; ++i){
        input->key_down[i]    = cast(b8)RGFW_isKeyDown(dot_window_rgfw_keys[i]);
        input->key_pressed[i] = cast(b8)RGFW_isKeyPressed(dot_window_rgfw_keys[i]);
    }
    for(u32 i = 0; i < DOT_MouseButtonKind_Count; ++i){
        input->mouse_down[i]    = cast(b8)RGFW_isMouseDown(dot_window_rgfw_mouse_buttons[i]);
        input->mouse_pressed[i] = cast(b8)RGFW_isMousePressed(dot_window_rgfw_mouse_buttons[i]);
    }
    RGFW_window_getMouse(rgfw, &input->mouse_pos.x, &input->mouse_pos.y);
    input->mouse_captured = cast(b8)RGFW_window_isCaptured(rgfw);
}

internal b32
dot_window_should_close(DOT_Window *window)
{
    return RGFW_window_shouldClose(dot_window_rgfw(window)) == true;
}

internal b32
dot_window_is_minimized(DOT_Window *window)
{
    return RGFW_window_isMinimized(dot_window_rgfw(window)) == true;
}

void
dot_window_set_mouse_capture(DOT_Window *window, b32 capture)
{
    RGFW_window *rgfw = dot_window_rgfw(window);
    b32 is_captured     = RGFW_window_isCaptured(rgfw);
    b32 capture_changed = capture != is_captured;
    if(capture_changed){
        RGFW_window_captureRawMouse(rgfw, cast(RGFW_bool)capture);
        RGFW_window_showMouse(rgfw, cast(RGFW_bool)!capture);
    }
    window->input.mouse_captured = cast(b8)capture;
}

internal OS_NativeWindow
dot_window_get_native(DOT_Window *window)
{
    OS_NativeWindow native = {0};
#if DOT_OS_WINDOWS
    native.kind   = OS_WindowSystemKind_Win32;
    native.window = RGFW_window_getHWND(dot_window_rgfw(window));
#elif DOT_OS_LINUX
    if(RGFW_usingWayland()){
        native.kind    = OS_WindowSystemKind_Wayland;
        native.display = RGFW_getDisplay_Wayland();
        native.window  = RGFW_window_getWindow_Wayland(dot_window_rgfw(window));
    }else{
        native.kind    = OS_WindowSystemKind_Xlib;
        native.display = RGFW_getDisplay_X11();
        native.window  = cast(void*) RGFW_window_getWindow_X11(dot_window_rgfw(window));
    }
#endif
    return(native);
}

internal String8
dot_window_get_clipboard(void)
{
    String8 result = {0};
    const RGFW_dataTransfer *clip = RGFW_readClipboardString();
    if(clip && clip->data && clip->length){
        usize len = clip->length;
        if(clip->data[len - 1] == '\0') len -= 1;
        result = str8_make(cast(u8*)clip->data, cast(u64)len);
    }
    return(result);
}

internal void
dot_window_set_clipboard(String8 text)
{
    if(!text.size) return;
    RGFW_dataTransfer clip = { .data = text.cstr, .length = cast(size_t)text.size, .type = RGFW_dataText };
    RGFW_writeClipboard(&clip);
}
