//========================================================================
// GLFW 3.3 Wayland - www.glfw.org
//------------------------------------------------------------------------
// Copyright (c) 2014 Jonas Ådahl <jadahl@gmail.com>
//
// This software is provided 'as-is', without any express or implied
// warranty. In no event will the authors be held liable for any damages
// arising from the use of this software.
//
// Permission is granted to anyone to use this software for any purpose,
// including commercial applications, and to alter it and redistribute it
// freely, subject to the following restrictions:
//
// 1. The origin of this software must not be misrepresented; you must not
//    claim that you wrote the original software. If you use this software
//    in a product, an acknowledgment in the product documentation would
//    be appreciated but is not required.
//
// 2. Altered source versions must be plainly marked as such, and must not
//    be misrepresented as being the original software.
//
// 3. This notice may not be removed or altered from any source
//    distribution.
//
//========================================================================
// It is fine to use C99 in this file because it will not be built with VS
//========================================================================

#include "internal.h"

#include <assert.h>
#include <errno.h>
#include <limits.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/timerfd.h>
#include <unistd.h>
#include <wayland-client.h>


static inline int min(int n1, int n2)
{
    return n1 < n2 ? n1 : n2;
}

static _GLFWwindow* findWindowFromDecorationSurface(struct wl_surface* surface,
                                                    int* which)
{
    int focus;
    _GLFWwindow* window = gogl__glfw.windowListHead;
    if (!which)
        which = &focus;
    while (window)
    {
        if (surface == window->wl.decorations.top.surface)
        {
            *which = topDecoration;
            break;
        }
        if (surface == window->wl.decorations.left.surface)
        {
            *which = leftDecoration;
            break;
        }
        if (surface == window->wl.decorations.right.surface)
        {
            *which = rightDecoration;
            break;
        }
        if (surface == window->wl.decorations.bottom.surface)
        {
            *which = bottomDecoration;
            break;
        }
        window = window->next;
    }
    return window;
}

static void pointerHandleEnter(void* data,
                               struct wl_pointer* pointer,
                               uint32_t serial,
                               struct wl_surface* surface,
                               wl_fixed_t sx,
                               wl_fixed_t sy)
{
    // Happens in the case we just destroyed the surface.
    if (!surface)
        return;

    int focus = 0;
    _GLFWwindow* window = wl_surface_get_user_data(surface);
    if (!window)
    {
        window = findWindowFromDecorationSurface(surface, &focus);
        if (!window)
            return;
    }

    window->wl.decorations.focus = focus;
    gogl__glfw.wl.serial = serial;
    gogl__glfw.wl.pointerFocus = window;

    window->wl.hovered = GLFW_TRUE;

    gogl__glfwPlatformSetCursor(window, window->wl.currentCursor);
    gogl__glfwInputCursorEnter(window, GLFW_TRUE);
}

static void pointerHandleLeave(void* data,
                               struct wl_pointer* pointer,
                               uint32_t serial,
                               struct wl_surface* surface)
{
    _GLFWwindow* window = gogl__glfw.wl.pointerFocus;

    if (!window)
        return;

    window->wl.hovered = GLFW_FALSE;

    gogl__glfw.wl.serial = serial;
    gogl__glfw.wl.pointerFocus = NULL;
    gogl__glfwInputCursorEnter(window, GLFW_FALSE);
    gogl__glfw.wl.cursorPreviousName = NULL;
}

static void setCursor(_GLFWwindow* window, const char* name)
{
    struct wl_buffer* buffer;
    struct wl_cursor* cursor;
    struct wl_cursor_image* image;
    struct wl_surface* surface = gogl__glfw.wl.cursorSurface;
    struct wl_cursor_theme* theme = gogl__glfw.wl.cursorTheme;
    int scale = 1;

    if (window->wl.scale > 1 && gogl__glfw.wl.cursorThemeHiDPI)
    {
        // We only support up to scale=2 for now, since libwayland-cursor
        // requires us to load a different theme for each size.
        scale = 2;
        theme = gogl__glfw.wl.cursorThemeHiDPI;
    }

    cursor = wl_cursor_theme_get_cursor(theme, name);
    if (!cursor)
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Wayland: Standard cursor not found");
        return;
    }
    // TODO: handle animated cursors too.
    image = cursor->images[0];

    if (!image)
        return;

    buffer = wl_cursor_image_get_buffer(image);
    if (!buffer)
        return;
    wl_pointer_set_cursor(gogl__glfw.wl.pointer, gogl__glfw.wl.serial,
                          surface,
                          image->hotspot_x / scale,
                          image->hotspot_y / scale);
    wl_surface_set_buffer_scale(surface, scale);
    wl_surface_attach(surface, buffer, 0, 0);
    wl_surface_damage(surface, 0, 0,
                      image->width, image->height);
    wl_surface_commit(surface);
    gogl__glfw.wl.cursorPreviousName = name;
}

static void pointerHandleMotion(void* data,
                                struct wl_pointer* pointer,
                                uint32_t time,
                                wl_fixed_t sx,
                                wl_fixed_t sy)
{
    _GLFWwindow* window = gogl__glfw.wl.pointerFocus;
    const char* cursorName = NULL;
    double x, y;

    if (!window)
        return;

    if (window->cursorMode == GLFW_CURSOR_DISABLED)
        return;
    x = wl_fixed_to_double(sx);
    y = wl_fixed_to_double(sy);

    switch (window->wl.decorations.focus)
    {
        case mainWindow:
            window->wl.cursorPosX = x;
            window->wl.cursorPosY = y;
            gogl__glfwInputCursorPos(window, x, y);
            gogl__glfw.wl.cursorPreviousName = NULL;
            return;
        case topDecoration:
            if (y < _GLFW_DECORATION_WIDTH)
                cursorName = "n-resize";
            else
                cursorName = "left_ptr";
            break;
        case leftDecoration:
            if (y < _GLFW_DECORATION_WIDTH)
                cursorName = "nw-resize";
            else
                cursorName = "w-resize";
            break;
        case rightDecoration:
            if (y < _GLFW_DECORATION_WIDTH)
                cursorName = "ne-resize";
            else
                cursorName = "e-resize";
            break;
        case bottomDecoration:
            if (x < _GLFW_DECORATION_WIDTH)
                cursorName = "sw-resize";
            else if (x > window->wl.width + _GLFW_DECORATION_WIDTH)
                cursorName = "se-resize";
            else
                cursorName = "s-resize";
            break;
        default:
            assert(0);
    }
    if (gogl__glfw.wl.cursorPreviousName != cursorName)
        setCursor(window, cursorName);
}

static void pointerHandleButton(void* data,
                                struct wl_pointer* pointer,
                                uint32_t serial,
                                uint32_t time,
                                uint32_t button,
                                uint32_t state)
{
    _GLFWwindow* window = gogl__glfw.wl.pointerFocus;
    int gogl_glfwButton;

    // Both xdg-shell and wl_shell use the same values.
    uint32_t edges = WL_SHELL_SURFACE_RESIZE_NONE;

    if (!window)
        return;
    if (button == BTN_LEFT)
    {
        switch (window->wl.decorations.focus)
        {
            case mainWindow:
                break;
            case topDecoration:
                if (window->wl.cursorPosY < _GLFW_DECORATION_WIDTH)
                    edges = WL_SHELL_SURFACE_RESIZE_TOP;
                else
                {
                    if (window->wl.xdg.toplevel)
                        xdg_toplevel_move(window->wl.xdg.toplevel, gogl__glfw.wl.seat, serial);
                    else
                        wl_shell_surface_move(window->wl.shellSurface, gogl__glfw.wl.seat, serial);
                }
                break;
            case leftDecoration:
                if (window->wl.cursorPosY < _GLFW_DECORATION_WIDTH)
                    edges = WL_SHELL_SURFACE_RESIZE_TOP_LEFT;
                else
                    edges = WL_SHELL_SURFACE_RESIZE_LEFT;
                break;
            case rightDecoration:
                if (window->wl.cursorPosY < _GLFW_DECORATION_WIDTH)
                    edges = WL_SHELL_SURFACE_RESIZE_TOP_RIGHT;
                else
                    edges = WL_SHELL_SURFACE_RESIZE_RIGHT;
                break;
            case bottomDecoration:
                if (window->wl.cursorPosX < _GLFW_DECORATION_WIDTH)
                    edges = WL_SHELL_SURFACE_RESIZE_BOTTOM_LEFT;
                else if (window->wl.cursorPosX > window->wl.width + _GLFW_DECORATION_WIDTH)
                    edges = WL_SHELL_SURFACE_RESIZE_BOTTOM_RIGHT;
                else
                    edges = WL_SHELL_SURFACE_RESIZE_BOTTOM;
                break;
            default:
                assert(0);
        }
        if (edges != WL_SHELL_SURFACE_RESIZE_NONE)
        {
            if (window->wl.xdg.toplevel)
                xdg_toplevel_resize(window->wl.xdg.toplevel, gogl__glfw.wl.seat,
                                    serial, edges);
            else
                wl_shell_surface_resize(window->wl.shellSurface, gogl__glfw.wl.seat,
                                        serial, edges);
        }
    }
    else if (button == BTN_RIGHT)
    {
        if (window->wl.decorations.focus != mainWindow && window->wl.xdg.toplevel)
        {
            xdg_toplevel_show_window_menu(window->wl.xdg.toplevel,
                                          gogl__glfw.wl.seat, serial,
                                          window->wl.cursorPosX,
                                          window->wl.cursorPosY);
            return;
        }
    }

    // Don’t pass the button to the user if it was related to a decoration.
    if (window->wl.decorations.focus != mainWindow)
        return;

    gogl__glfw.wl.serial = serial;

    /* Makes left, right and middle 0, 1 and 2. Overall order follows evdev
     * codes. */
    gogl_glfwButton = button - BTN_LEFT;

    gogl__glfwInputMouseClick(window,
                         gogl_glfwButton,
                         state == WL_POINTER_BUTTON_STATE_PRESSED
                                ? GLFW_PRESS
                                : GLFW_RELEASE,
                         gogl__glfw.wl.xkb.modifiers);
}

static void pointerHandleAxis(void* data,
                              struct wl_pointer* pointer,
                              uint32_t time,
                              uint32_t axis,
                              wl_fixed_t value)
{
    _GLFWwindow* window = gogl__glfw.wl.pointerFocus;
    double x = 0.0, y = 0.0;
    // Wayland scroll events are in pointer motion coordinate space (think two
    // finger scroll).  The factor 10 is commonly used to convert to "scroll
    // step means 1.0.
    const double scrollFactor = 1.0 / 10.0;

    if (!window)
        return;

    assert(axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL ||
           axis == WL_POINTER_AXIS_VERTICAL_SCROLL);

    if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL)
        x = -wl_fixed_to_double(value) * scrollFactor;
    else if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL)
        y = -wl_fixed_to_double(value) * scrollFactor;

    gogl__glfwInputScroll(window, x, y);
}

static const struct wl_pointer_listener pointerListener = {
    pointerHandleEnter,
    pointerHandleLeave,
    pointerHandleMotion,
    pointerHandleButton,
    pointerHandleAxis,
};

static void keyboardHandleKeymap(void* data,
                                 struct wl_keyboard* keyboard,
                                 uint32_t format,
                                 int fd,
                                 uint32_t size)
{
    struct xkb_keymap* keymap;
    struct xkb_state* state;

#ifdef HAVE_XKBCOMMON_COMPOSE_H
    struct xkb_compose_table* composeTable;
    struct xkb_compose_state* composeState;
#endif

    char* mapStr;
    const char* locale;

    if (format != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1)
    {
        close(fd);
        return;
    }

    mapStr = mmap(NULL, size, PROT_READ, MAP_SHARED, fd, 0);
    if (mapStr == MAP_FAILED) {
        close(fd);
        return;
    }

    keymap = xkb_keymap_new_from_string(gogl__glfw.wl.xkb.context,
                                        mapStr,
                                        XKB_KEYMAP_FORMAT_TEXT_V1,
                                        0);
    munmap(mapStr, size);
    close(fd);

    if (!keymap)
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Wayland: Failed to compile keymap");
        return;
    }

    state = xkb_state_new(keymap);
    if (!state)
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Wayland: Failed to create XKB state");
        xkb_keymap_unref(keymap);
        return;
    }

    // Look up the preferred locale, falling back to "C" as default.
    locale = getenv("LC_ALL");
    if (!locale)
        locale = getenv("LC_CTYPE");
    if (!locale)
        locale = getenv("LANG");
    if (!locale)
        locale = "C";

#ifdef HAVE_XKBCOMMON_COMPOSE_H
    composeTable =
        xkb_compose_table_new_from_locale(gogl__glfw.wl.xkb.context, locale,
                                          XKB_COMPOSE_COMPILE_NO_FLAGS);
    if (composeTable)
    {
        composeState =
            xkb_compose_state_new(composeTable, XKB_COMPOSE_STATE_NO_FLAGS);
        xkb_compose_table_unref(composeTable);
        if (composeState)
            gogl__glfw.wl.xkb.composeState = composeState;
        else
            gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                            "Wayland: Failed to create XKB compose state");
    }
    else
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Wayland: Failed to create XKB compose table");
    }
#endif

    xkb_keymap_unref(gogl__glfw.wl.xkb.keymap);
    xkb_state_unref(gogl__glfw.wl.xkb.state);
    gogl__glfw.wl.xkb.keymap = keymap;
    gogl__glfw.wl.xkb.state = state;

    gogl__glfw.wl.xkb.controlMask =
        1 << xkb_keymap_mod_get_index(gogl__glfw.wl.xkb.keymap, "Control");
    gogl__glfw.wl.xkb.altMask =
        1 << xkb_keymap_mod_get_index(gogl__glfw.wl.xkb.keymap, "Mod1");
    gogl__glfw.wl.xkb.shiftMask =
        1 << xkb_keymap_mod_get_index(gogl__glfw.wl.xkb.keymap, "Shift");
    gogl__glfw.wl.xkb.superMask =
        1 << xkb_keymap_mod_get_index(gogl__glfw.wl.xkb.keymap, "Mod4");
    gogl__glfw.wl.xkb.capsLockMask =
        1 << xkb_keymap_mod_get_index(gogl__glfw.wl.xkb.keymap, "Lock");
    gogl__glfw.wl.xkb.numLockMask =
        1 << xkb_keymap_mod_get_index(gogl__glfw.wl.xkb.keymap, "Mod2");
}

static void keyboardHandleEnter(void* data,
                                struct wl_keyboard* keyboard,
                                uint32_t serial,
                                struct wl_surface* surface,
                                struct wl_array* keys)
{
    // Happens in the case we just destroyed the surface.
    if (!surface)
        return;

    _GLFWwindow* window = wl_surface_get_user_data(surface);
    if (!window)
    {
        window = findWindowFromDecorationSurface(surface, NULL);
        if (!window)
            return;
    }

    gogl__glfw.wl.serial = serial;
    gogl__glfw.wl.keyboardFocus = window;
    gogl__glfwInputWindowFocus(window, GLFW_TRUE);
}

static void keyboardHandleLeave(void* data,
                                struct wl_keyboard* keyboard,
                                uint32_t serial,
                                struct wl_surface* surface)
{
    _GLFWwindow* window = gogl__glfw.wl.keyboardFocus;

    if (!window)
        return;

    gogl__glfw.wl.serial = serial;
    gogl__glfw.wl.keyboardFocus = NULL;
    gogl__glfwInputWindowFocus(window, GLFW_FALSE);
}

static int toGLFWKeyCode(uint32_t key)
{
    if (key < sizeof(gogl__glfw.wl.keycodes) / sizeof(gogl__glfw.wl.keycodes[0]))
        return gogl__glfw.wl.keycodes[key];

    return GLFW_KEY_UNKNOWN;
}

#ifdef HAVE_XKBCOMMON_COMPOSE_H
static xkb_keysym_t composeSymbol(xkb_keysym_t sym)
{
    if (sym == XKB_KEY_NoSymbol || !gogl__glfw.wl.xkb.composeState)
        return sym;
    if (xkb_compose_state_feed(gogl__glfw.wl.xkb.composeState, sym)
            != XKB_COMPOSE_FEED_ACCEPTED)
        return sym;
    switch (xkb_compose_state_get_status(gogl__glfw.wl.xkb.composeState))
    {
        case XKB_COMPOSE_COMPOSED:
            return xkb_compose_state_get_one_sym(gogl__glfw.wl.xkb.composeState);
        case XKB_COMPOSE_COMPOSING:
        case XKB_COMPOSE_CANCELLED:
            return XKB_KEY_NoSymbol;
        case XKB_COMPOSE_NOTHING:
        default:
            return sym;
    }
}
#endif

static GLFWbool inputChar(_GLFWwindow* window, uint32_t key)
{
    uint32_t code, numSyms;
    long cp;
    const xkb_keysym_t *syms;
    xkb_keysym_t sym;

    code = key + 8;
    numSyms = xkb_state_key_get_syms(gogl__glfw.wl.xkb.state, code, &syms);

    if (numSyms == 1)
    {
#ifdef HAVE_XKBCOMMON_COMPOSE_H
        sym = composeSymbol(syms[0]);
#else
        sym = syms[0];
#endif
        cp = gogl__glfwKeySym2Unicode(sym);
        if (cp != -1)
        {
            const int mods = gogl__glfw.wl.xkb.modifiers;
            const int plain = !(mods & (GLFW_MOD_CONTROL | GLFW_MOD_ALT));
            gogl__glfwInputChar(window, cp, mods, plain);
        }
    }

    return xkb_keymap_key_repeats(gogl__glfw.wl.xkb.keymap, syms[0]);
}

static void keyboardHandleKey(void* data,
                              struct wl_keyboard* keyboard,
                              uint32_t serial,
                              uint32_t time,
                              uint32_t key,
                              uint32_t state)
{
    int keyCode;
    int action;
    _GLFWwindow* window = gogl__glfw.wl.keyboardFocus;
    GLFWbool shouldRepeat;
    struct itimerspec timer = {};

    if (!window)
        return;

    keyCode = toGLFWKeyCode(key);
    action = state == WL_KEYBOARD_KEY_STATE_PRESSED
            ? GLFW_PRESS : GLFW_RELEASE;

    gogl__glfw.wl.serial = serial;
    gogl__glfwInputKey(window, keyCode, key, action,
                  gogl__glfw.wl.xkb.modifiers);

    if (action == GLFW_PRESS)
    {
        shouldRepeat = inputChar(window, key);

        if (shouldRepeat && gogl__glfw.wl.keyboardRepeatRate > 0)
        {
            gogl__glfw.wl.keyboardLastKey = keyCode;
            gogl__glfw.wl.keyboardLastScancode = key;
            if (gogl__glfw.wl.keyboardRepeatRate > 1)
                timer.it_interval.tv_nsec = 1000000000 / gogl__glfw.wl.keyboardRepeatRate;
            else
                timer.it_interval.tv_sec = 1;
            timer.it_value.tv_sec = gogl__glfw.wl.keyboardRepeatDelay / 1000;
            timer.it_value.tv_nsec = (gogl__glfw.wl.keyboardRepeatDelay % 1000) * 1000000;
        }
    }
    timerfd_settime(gogl__glfw.wl.timerfd, 0, &timer, NULL);
}

static void keyboardHandleModifiers(void* data,
                                    struct wl_keyboard* keyboard,
                                    uint32_t serial,
                                    uint32_t modsDepressed,
                                    uint32_t modsLatched,
                                    uint32_t modsLocked,
                                    uint32_t group)
{
    xkb_mod_mask_t mask;
    unsigned int modifiers = 0;

    gogl__glfw.wl.serial = serial;

    if (!gogl__glfw.wl.xkb.keymap)
        return;

    xkb_state_update_mask(gogl__glfw.wl.xkb.state,
                          modsDepressed,
                          modsLatched,
                          modsLocked,
                          0,
                          0,
                          group);

    mask = xkb_state_serialize_mods(gogl__glfw.wl.xkb.state,
                                    XKB_STATE_MODS_DEPRESSED |
                                    XKB_STATE_LAYOUT_DEPRESSED |
                                    XKB_STATE_MODS_LATCHED |
                                    XKB_STATE_LAYOUT_LATCHED);
    if (mask & gogl__glfw.wl.xkb.controlMask)
        modifiers |= GLFW_MOD_CONTROL;
    if (mask & gogl__glfw.wl.xkb.altMask)
        modifiers |= GLFW_MOD_ALT;
    if (mask & gogl__glfw.wl.xkb.shiftMask)
        modifiers |= GLFW_MOD_SHIFT;
    if (mask & gogl__glfw.wl.xkb.superMask)
        modifiers |= GLFW_MOD_SUPER;
    if (mask & gogl__glfw.wl.xkb.capsLockMask)
        modifiers |= GLFW_MOD_CAPS_LOCK;
    if (mask & gogl__glfw.wl.xkb.numLockMask)
        modifiers |= GLFW_MOD_NUM_LOCK;
    gogl__glfw.wl.xkb.modifiers = modifiers;
}

#ifdef WL_KEYBOARD_REPEAT_INFO_SINCE_VERSION
static void keyboardHandleRepeatInfo(void* data,
                                     struct wl_keyboard* keyboard,
                                     int32_t rate,
                                     int32_t delay)
{
    if (keyboard != gogl__glfw.wl.keyboard)
        return;

    gogl__glfw.wl.keyboardRepeatRate = rate;
    gogl__glfw.wl.keyboardRepeatDelay = delay;
}
#endif

static const struct wl_keyboard_listener keyboardListener = {
    keyboardHandleKeymap,
    keyboardHandleEnter,
    keyboardHandleLeave,
    keyboardHandleKey,
    keyboardHandleModifiers,
#ifdef WL_KEYBOARD_REPEAT_INFO_SINCE_VERSION
    keyboardHandleRepeatInfo,
#endif
};

static void seatHandleCapabilities(void* data,
                                   struct wl_seat* seat,
                                   enum wl_seat_capability caps)
{
    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !gogl__glfw.wl.pointer)
    {
        gogl__glfw.wl.pointer = wl_seat_get_pointer(seat);
        wl_pointer_add_listener(gogl__glfw.wl.pointer, &pointerListener, NULL);
    }
    else if (!(caps & WL_SEAT_CAPABILITY_POINTER) && gogl__glfw.wl.pointer)
    {
        wl_pointer_destroy(gogl__glfw.wl.pointer);
        gogl__glfw.wl.pointer = NULL;
    }

    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !gogl__glfw.wl.keyboard)
    {
        gogl__glfw.wl.keyboard = wl_seat_get_keyboard(seat);
        wl_keyboard_add_listener(gogl__glfw.wl.keyboard, &keyboardListener, NULL);
    }
    else if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && gogl__glfw.wl.keyboard)
    {
        wl_keyboard_destroy(gogl__glfw.wl.keyboard);
        gogl__glfw.wl.keyboard = NULL;
    }
}

static void seatHandleName(void* data,
                           struct wl_seat* seat,
                           const char* name)
{
}

static const struct wl_seat_listener seatListener = {
    seatHandleCapabilities,
    seatHandleName,
};

static void dataOfferHandleOffer(void* data,
                                 struct wl_data_offer* dataOffer,
                                 const char* mimeType)
{
}

static const struct wl_data_offer_listener dataOfferListener = {
    dataOfferHandleOffer,
};

static void dataDeviceHandleDataOffer(void* data,
                                      struct wl_data_device* dataDevice,
                                      struct wl_data_offer* id)
{
    if (gogl__glfw.wl.dataOffer)
        wl_data_offer_destroy(gogl__glfw.wl.dataOffer);

    gogl__glfw.wl.dataOffer = id;
    wl_data_offer_add_listener(gogl__glfw.wl.dataOffer, &dataOfferListener, NULL);
}

static void dataDeviceHandleEnter(void* data,
                                  struct wl_data_device* dataDevice,
                                  uint32_t serial,
                                  struct wl_surface *surface,
                                  wl_fixed_t x,
                                  wl_fixed_t y,
                                  struct wl_data_offer *id)
{
}

static void dataDeviceHandleLeave(void* data,
                                  struct wl_data_device* dataDevice)
{
}

static void dataDeviceHandleMotion(void* data,
                                   struct wl_data_device* dataDevice,
                                   uint32_t time,
                                   wl_fixed_t x,
                                   wl_fixed_t y)
{
}

static void dataDeviceHandleDrop(void* data,
                                 struct wl_data_device* dataDevice)
{
}

static void dataDeviceHandleSelection(void* data,
                                      struct wl_data_device* dataDevice,
                                      struct wl_data_offer* id)
{
}

static const struct wl_data_device_listener dataDeviceListener = {
    dataDeviceHandleDataOffer,
    dataDeviceHandleEnter,
    dataDeviceHandleLeave,
    dataDeviceHandleMotion,
    dataDeviceHandleDrop,
    dataDeviceHandleSelection,
};

static void wmBaseHandlePing(void* data,
                             struct xdg_wm_base* wmBase,
                             uint32_t serial)
{
    xdg_wm_base_pong(wmBase, serial);
}

static const struct xdg_wm_base_listener wmBaseListener = {
    wmBaseHandlePing
};

static void registryHandleGlobal(void* data,
                                 struct wl_registry* registry,
                                 uint32_t name,
                                 const char* interface,
                                 uint32_t version)
{
    if (strcmp(interface, "wl_compositor") == 0)
    {
        gogl__glfw.wl.compositorVersion = min(3, version);
        gogl__glfw.wl.compositor =
            wl_registry_bind(registry, name, &wl_compositor_interface,
                             gogl__glfw.wl.compositorVersion);
    }
    else if (strcmp(interface, "wl_subcompositor") == 0)
    {
        gogl__glfw.wl.subcompositor =
            wl_registry_bind(registry, name, &wl_subcompositor_interface, 1);
    }
    else if (strcmp(interface, "wl_shm") == 0)
    {
        gogl__glfw.wl.shm =
            wl_registry_bind(registry, name, &wl_shm_interface, 1);
    }
    else if (strcmp(interface, "wl_shell") == 0)
    {
        gogl__glfw.wl.shell =
            wl_registry_bind(registry, name, &wl_shell_interface, 1);
    }
    else if (strcmp(interface, "wl_output") == 0)
    {
        gogl__glfwAddOutputWayland(name, version);
    }
    else if (strcmp(interface, "wl_seat") == 0)
    {
        if (!gogl__glfw.wl.seat)
        {
            gogl__glfw.wl.seatVersion = min(4, version);
            gogl__glfw.wl.seat =
                wl_registry_bind(registry, name, &wl_seat_interface,
                                 gogl__glfw.wl.seatVersion);
            wl_seat_add_listener(gogl__glfw.wl.seat, &seatListener, NULL);
        }
    }
    else if (strcmp(interface, "wl_data_device_manager") == 0)
    {
        if (!gogl__glfw.wl.dataDeviceManager)
        {
            gogl__glfw.wl.dataDeviceManager =
                wl_registry_bind(registry, name,
                                 &wl_data_device_manager_interface, 1);
        }
    }
    else if (strcmp(interface, "xdg_wm_base") == 0)
    {
        gogl__glfw.wl.wmBase =
            wl_registry_bind(registry, name, &xdg_wm_base_interface, 1);
        xdg_wm_base_add_listener(gogl__glfw.wl.wmBase, &wmBaseListener, NULL);
    }
    else if (strcmp(interface, "zxdg_decoration_manager_v1") == 0)
    {
        gogl__glfw.wl.decorationManager =
            wl_registry_bind(registry, name,
                             &zxdg_decoration_manager_v1_interface,
                             1);
    }
    else if (strcmp(interface, "wp_viewporter") == 0)
    {
        gogl__glfw.wl.viewporter =
            wl_registry_bind(registry, name, &wp_viewporter_interface, 1);
    }
    else if (strcmp(interface, "zwp_relative_pointer_manager_v1") == 0)
    {
        gogl__glfw.wl.relativePointerManager =
            wl_registry_bind(registry, name,
                             &zwp_relative_pointer_manager_v1_interface,
                             1);
    }
    else if (strcmp(interface, "zwp_pointer_constraints_v1") == 0)
    {
        gogl__glfw.wl.pointerConstraints =
            wl_registry_bind(registry, name,
                             &zwp_pointer_constraints_v1_interface,
                             1);
    }
    else if (strcmp(interface, "zwp_idle_inhibit_manager_v1") == 0)
    {
        gogl__glfw.wl.idleInhibitManager =
            wl_registry_bind(registry, name,
                             &zwp_idle_inhibit_manager_v1_interface,
                             1);
    }
}

static void registryHandleGlobalRemove(void *data,
                                       struct wl_registry *registry,
                                       uint32_t name)
{
    int i;
    _GLFWmonitor* monitor;

    for (i = 0; i < gogl__glfw.monitorCount; ++i)
    {
        monitor = gogl__glfw.monitors[i];
        if (monitor->wl.name == name)
        {
            gogl__glfwInputMonitor(monitor, GLFW_DISCONNECTED, 0);
            return;
        }
    }
}


static const struct wl_registry_listener registryListener = {
    registryHandleGlobal,
    registryHandleGlobalRemove
};

// Create key code translation tables
//
static void createKeyTables(void)
{
    int scancode;

    memset(gogl__glfw.wl.keycodes, -1, sizeof(gogl__glfw.wl.keycodes));
    memset(gogl__glfw.wl.scancodes, -1, sizeof(gogl__glfw.wl.scancodes));

    gogl__glfw.wl.keycodes[KEY_GRAVE]      = GLFW_KEY_GRAVE_ACCENT;
    gogl__glfw.wl.keycodes[KEY_1]          = GLFW_KEY_1;
    gogl__glfw.wl.keycodes[KEY_2]          = GLFW_KEY_2;
    gogl__glfw.wl.keycodes[KEY_3]          = GLFW_KEY_3;
    gogl__glfw.wl.keycodes[KEY_4]          = GLFW_KEY_4;
    gogl__glfw.wl.keycodes[KEY_5]          = GLFW_KEY_5;
    gogl__glfw.wl.keycodes[KEY_6]          = GLFW_KEY_6;
    gogl__glfw.wl.keycodes[KEY_7]          = GLFW_KEY_7;
    gogl__glfw.wl.keycodes[KEY_8]          = GLFW_KEY_8;
    gogl__glfw.wl.keycodes[KEY_9]          = GLFW_KEY_9;
    gogl__glfw.wl.keycodes[KEY_0]          = GLFW_KEY_0;
    gogl__glfw.wl.keycodes[KEY_SPACE]      = GLFW_KEY_SPACE;
    gogl__glfw.wl.keycodes[KEY_MINUS]      = GLFW_KEY_MINUS;
    gogl__glfw.wl.keycodes[KEY_EQUAL]      = GLFW_KEY_EQUAL;
    gogl__glfw.wl.keycodes[KEY_Q]          = GLFW_KEY_Q;
    gogl__glfw.wl.keycodes[KEY_W]          = GLFW_KEY_W;
    gogl__glfw.wl.keycodes[KEY_E]          = GLFW_KEY_E;
    gogl__glfw.wl.keycodes[KEY_R]          = GLFW_KEY_R;
    gogl__glfw.wl.keycodes[KEY_T]          = GLFW_KEY_T;
    gogl__glfw.wl.keycodes[KEY_Y]          = GLFW_KEY_Y;
    gogl__glfw.wl.keycodes[KEY_U]          = GLFW_KEY_U;
    gogl__glfw.wl.keycodes[KEY_I]          = GLFW_KEY_I;
    gogl__glfw.wl.keycodes[KEY_O]          = GLFW_KEY_O;
    gogl__glfw.wl.keycodes[KEY_P]          = GLFW_KEY_P;
    gogl__glfw.wl.keycodes[KEY_LEFTBRACE]  = GLFW_KEY_LEFT_BRACKET;
    gogl__glfw.wl.keycodes[KEY_RIGHTBRACE] = GLFW_KEY_RIGHT_BRACKET;
    gogl__glfw.wl.keycodes[KEY_A]          = GLFW_KEY_A;
    gogl__glfw.wl.keycodes[KEY_S]          = GLFW_KEY_S;
    gogl__glfw.wl.keycodes[KEY_D]          = GLFW_KEY_D;
    gogl__glfw.wl.keycodes[KEY_F]          = GLFW_KEY_F;
    gogl__glfw.wl.keycodes[KEY_G]          = GLFW_KEY_G;
    gogl__glfw.wl.keycodes[KEY_H]          = GLFW_KEY_H;
    gogl__glfw.wl.keycodes[KEY_J]          = GLFW_KEY_J;
    gogl__glfw.wl.keycodes[KEY_K]          = GLFW_KEY_K;
    gogl__glfw.wl.keycodes[KEY_L]          = GLFW_KEY_L;
    gogl__glfw.wl.keycodes[KEY_SEMICOLON]  = GLFW_KEY_SEMICOLON;
    gogl__glfw.wl.keycodes[KEY_APOSTROPHE] = GLFW_KEY_APOSTROPHE;
    gogl__glfw.wl.keycodes[KEY_Z]          = GLFW_KEY_Z;
    gogl__glfw.wl.keycodes[KEY_X]          = GLFW_KEY_X;
    gogl__glfw.wl.keycodes[KEY_C]          = GLFW_KEY_C;
    gogl__glfw.wl.keycodes[KEY_V]          = GLFW_KEY_V;
    gogl__glfw.wl.keycodes[KEY_B]          = GLFW_KEY_B;
    gogl__glfw.wl.keycodes[KEY_N]          = GLFW_KEY_N;
    gogl__glfw.wl.keycodes[KEY_M]          = GLFW_KEY_M;
    gogl__glfw.wl.keycodes[KEY_COMMA]      = GLFW_KEY_COMMA;
    gogl__glfw.wl.keycodes[KEY_DOT]        = GLFW_KEY_PERIOD;
    gogl__glfw.wl.keycodes[KEY_SLASH]      = GLFW_KEY_SLASH;
    gogl__glfw.wl.keycodes[KEY_BACKSLASH]  = GLFW_KEY_BACKSLASH;
    gogl__glfw.wl.keycodes[KEY_ESC]        = GLFW_KEY_ESCAPE;
    gogl__glfw.wl.keycodes[KEY_TAB]        = GLFW_KEY_TAB;
    gogl__glfw.wl.keycodes[KEY_LEFTSHIFT]  = GLFW_KEY_LEFT_SHIFT;
    gogl__glfw.wl.keycodes[KEY_RIGHTSHIFT] = GLFW_KEY_RIGHT_SHIFT;
    gogl__glfw.wl.keycodes[KEY_LEFTCTRL]   = GLFW_KEY_LEFT_CONTROL;
    gogl__glfw.wl.keycodes[KEY_RIGHTCTRL]  = GLFW_KEY_RIGHT_CONTROL;
    gogl__glfw.wl.keycodes[KEY_LEFTALT]    = GLFW_KEY_LEFT_ALT;
    gogl__glfw.wl.keycodes[KEY_RIGHTALT]   = GLFW_KEY_RIGHT_ALT;
    gogl__glfw.wl.keycodes[KEY_LEFTMETA]   = GLFW_KEY_LEFT_SUPER;
    gogl__glfw.wl.keycodes[KEY_RIGHTMETA]  = GLFW_KEY_RIGHT_SUPER;
    gogl__glfw.wl.keycodes[KEY_MENU]       = GLFW_KEY_MENU;
    gogl__glfw.wl.keycodes[KEY_NUMLOCK]    = GLFW_KEY_NUM_LOCK;
    gogl__glfw.wl.keycodes[KEY_CAPSLOCK]   = GLFW_KEY_CAPS_LOCK;
    gogl__glfw.wl.keycodes[KEY_PRINT]      = GLFW_KEY_PRINT_SCREEN;
    gogl__glfw.wl.keycodes[KEY_SCROLLLOCK] = GLFW_KEY_SCROLL_LOCK;
    gogl__glfw.wl.keycodes[KEY_PAUSE]      = GLFW_KEY_PAUSE;
    gogl__glfw.wl.keycodes[KEY_DELETE]     = GLFW_KEY_DELETE;
    gogl__glfw.wl.keycodes[KEY_BACKSPACE]  = GLFW_KEY_BACKSPACE;
    gogl__glfw.wl.keycodes[KEY_ENTER]      = GLFW_KEY_ENTER;
    gogl__glfw.wl.keycodes[KEY_HOME]       = GLFW_KEY_HOME;
    gogl__glfw.wl.keycodes[KEY_END]        = GLFW_KEY_END;
    gogl__glfw.wl.keycodes[KEY_PAGEUP]     = GLFW_KEY_PAGE_UP;
    gogl__glfw.wl.keycodes[KEY_PAGEDOWN]   = GLFW_KEY_PAGE_DOWN;
    gogl__glfw.wl.keycodes[KEY_INSERT]     = GLFW_KEY_INSERT;
    gogl__glfw.wl.keycodes[KEY_LEFT]       = GLFW_KEY_LEFT;
    gogl__glfw.wl.keycodes[KEY_RIGHT]      = GLFW_KEY_RIGHT;
    gogl__glfw.wl.keycodes[KEY_DOWN]       = GLFW_KEY_DOWN;
    gogl__glfw.wl.keycodes[KEY_UP]         = GLFW_KEY_UP;
    gogl__glfw.wl.keycodes[KEY_F1]         = GLFW_KEY_F1;
    gogl__glfw.wl.keycodes[KEY_F2]         = GLFW_KEY_F2;
    gogl__glfw.wl.keycodes[KEY_F3]         = GLFW_KEY_F3;
    gogl__glfw.wl.keycodes[KEY_F4]         = GLFW_KEY_F4;
    gogl__glfw.wl.keycodes[KEY_F5]         = GLFW_KEY_F5;
    gogl__glfw.wl.keycodes[KEY_F6]         = GLFW_KEY_F6;
    gogl__glfw.wl.keycodes[KEY_F7]         = GLFW_KEY_F7;
    gogl__glfw.wl.keycodes[KEY_F8]         = GLFW_KEY_F8;
    gogl__glfw.wl.keycodes[KEY_F9]         = GLFW_KEY_F9;
    gogl__glfw.wl.keycodes[KEY_F10]        = GLFW_KEY_F10;
    gogl__glfw.wl.keycodes[KEY_F11]        = GLFW_KEY_F11;
    gogl__glfw.wl.keycodes[KEY_F12]        = GLFW_KEY_F12;
    gogl__glfw.wl.keycodes[KEY_F13]        = GLFW_KEY_F13;
    gogl__glfw.wl.keycodes[KEY_F14]        = GLFW_KEY_F14;
    gogl__glfw.wl.keycodes[KEY_F15]        = GLFW_KEY_F15;
    gogl__glfw.wl.keycodes[KEY_F16]        = GLFW_KEY_F16;
    gogl__glfw.wl.keycodes[KEY_F17]        = GLFW_KEY_F17;
    gogl__glfw.wl.keycodes[KEY_F18]        = GLFW_KEY_F18;
    gogl__glfw.wl.keycodes[KEY_F19]        = GLFW_KEY_F19;
    gogl__glfw.wl.keycodes[KEY_F20]        = GLFW_KEY_F20;
    gogl__glfw.wl.keycodes[KEY_F21]        = GLFW_KEY_F21;
    gogl__glfw.wl.keycodes[KEY_F22]        = GLFW_KEY_F22;
    gogl__glfw.wl.keycodes[KEY_F23]        = GLFW_KEY_F23;
    gogl__glfw.wl.keycodes[KEY_F24]        = GLFW_KEY_F24;
    gogl__glfw.wl.keycodes[KEY_KPSLASH]    = GLFW_KEY_KP_DIVIDE;
    gogl__glfw.wl.keycodes[KEY_KPDOT]      = GLFW_KEY_KP_MULTIPLY;
    gogl__glfw.wl.keycodes[KEY_KPMINUS]    = GLFW_KEY_KP_SUBTRACT;
    gogl__glfw.wl.keycodes[KEY_KPPLUS]     = GLFW_KEY_KP_ADD;
    gogl__glfw.wl.keycodes[KEY_KP0]        = GLFW_KEY_KP_0;
    gogl__glfw.wl.keycodes[KEY_KP1]        = GLFW_KEY_KP_1;
    gogl__glfw.wl.keycodes[KEY_KP2]        = GLFW_KEY_KP_2;
    gogl__glfw.wl.keycodes[KEY_KP3]        = GLFW_KEY_KP_3;
    gogl__glfw.wl.keycodes[KEY_KP4]        = GLFW_KEY_KP_4;
    gogl__glfw.wl.keycodes[KEY_KP5]        = GLFW_KEY_KP_5;
    gogl__glfw.wl.keycodes[KEY_KP6]        = GLFW_KEY_KP_6;
    gogl__glfw.wl.keycodes[KEY_KP7]        = GLFW_KEY_KP_7;
    gogl__glfw.wl.keycodes[KEY_KP8]        = GLFW_KEY_KP_8;
    gogl__glfw.wl.keycodes[KEY_KP9]        = GLFW_KEY_KP_9;
    gogl__glfw.wl.keycodes[KEY_KPCOMMA]    = GLFW_KEY_KP_DECIMAL;
    gogl__glfw.wl.keycodes[KEY_KPEQUAL]    = GLFW_KEY_KP_EQUAL;
    gogl__glfw.wl.keycodes[KEY_KPENTER]    = GLFW_KEY_KP_ENTER;

    for (scancode = 0;  scancode < 256;  scancode++)
    {
        if (gogl__glfw.wl.keycodes[scancode] > 0)
            gogl__glfw.wl.scancodes[gogl__glfw.wl.keycodes[scancode]] = scancode;
    }
}


//////////////////////////////////////////////////////////////////////////
//////                       GLFW platform API                      //////
//////////////////////////////////////////////////////////////////////////

int gogl__glfwPlatformInit(void)
{
    const char *cursorTheme;
    const char *cursorSizeStr;
    char *cursorSizeEnd;
    long cursorSizeLong;
    int cursorSize;

    gogl__glfw.wl.cursor.handle = gogl__glfw_dlopen("libwayland-cursor.so.0");
    if (!gogl__glfw.wl.cursor.handle)
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Wayland: Failed to open libwayland-cursor");
        return GLFW_FALSE;
    }

    gogl__glfw.wl.cursor.theme_load = (PFN_wl_cursor_theme_load)
        gogl__glfw_dlsym(gogl__glfw.wl.cursor.handle, "wl_cursor_theme_load");
    gogl__glfw.wl.cursor.theme_destroy = (PFN_wl_cursor_theme_destroy)
        gogl__glfw_dlsym(gogl__glfw.wl.cursor.handle, "wl_cursor_theme_destroy");
    gogl__glfw.wl.cursor.theme_get_cursor = (PFN_wl_cursor_theme_get_cursor)
        gogl__glfw_dlsym(gogl__glfw.wl.cursor.handle, "wl_cursor_theme_get_cursor");
    gogl__glfw.wl.cursor.image_get_buffer = (PFN_wl_cursor_image_get_buffer)
        gogl__glfw_dlsym(gogl__glfw.wl.cursor.handle, "wl_cursor_image_get_buffer");

    gogl__glfw.wl.egl.handle = gogl__glfw_dlopen("libwayland-egl.so.1");
    if (!gogl__glfw.wl.egl.handle)
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Wayland: Failed to open libwayland-egl");
        return GLFW_FALSE;
    }

    gogl__glfw.wl.egl.window_create = (PFN_wl_egl_window_create)
        gogl__glfw_dlsym(gogl__glfw.wl.egl.handle, "wl_egl_window_create");
    gogl__glfw.wl.egl.window_destroy = (PFN_wl_egl_window_destroy)
        gogl__glfw_dlsym(gogl__glfw.wl.egl.handle, "wl_egl_window_destroy");
    gogl__glfw.wl.egl.window_resize = (PFN_wl_egl_window_resize)
        gogl__glfw_dlsym(gogl__glfw.wl.egl.handle, "wl_egl_window_resize");

    gogl__glfw.wl.xkb.handle = gogl__glfw_dlopen("libxkbcommon.so.0");
    if (!gogl__glfw.wl.xkb.handle)
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Wayland: Failed to open libxkbcommon");
        return GLFW_FALSE;
    }

    gogl__glfw.wl.xkb.context_new = (PFN_xkb_context_new)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_context_new");
    gogl__glfw.wl.xkb.context_unref = (PFN_xkb_context_unref)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_context_unref");
    gogl__glfw.wl.xkb.keymap_new_from_string = (PFN_xkb_keymap_new_from_string)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_keymap_new_from_string");
    gogl__glfw.wl.xkb.keymap_unref = (PFN_xkb_keymap_unref)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_keymap_unref");
    gogl__glfw.wl.xkb.keymap_mod_get_index = (PFN_xkb_keymap_mod_get_index)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_keymap_mod_get_index");
    gogl__glfw.wl.xkb.keymap_key_repeats = (PFN_xkb_keymap_key_repeats)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_keymap_key_repeats");
    gogl__glfw.wl.xkb.state_new = (PFN_xkb_state_new)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_state_new");
    gogl__glfw.wl.xkb.state_unref = (PFN_xkb_state_unref)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_state_unref");
    gogl__glfw.wl.xkb.state_key_get_syms = (PFN_xkb_state_key_get_syms)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_state_key_get_syms");
    gogl__glfw.wl.xkb.state_update_mask = (PFN_xkb_state_update_mask)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_state_update_mask");
    gogl__glfw.wl.xkb.state_serialize_mods = (PFN_xkb_state_serialize_mods)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_state_serialize_mods");

#ifdef HAVE_XKBCOMMON_COMPOSE_H
    gogl__glfw.wl.xkb.compose_table_new_from_locale = (PFN_xkb_compose_table_new_from_locale)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_compose_table_new_from_locale");
    gogl__glfw.wl.xkb.compose_table_unref = (PFN_xkb_compose_table_unref)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_compose_table_unref");
    gogl__glfw.wl.xkb.compose_state_new = (PFN_xkb_compose_state_new)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_compose_state_new");
    gogl__glfw.wl.xkb.compose_state_unref = (PFN_xkb_compose_state_unref)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_compose_state_unref");
    gogl__glfw.wl.xkb.compose_state_feed = (PFN_xkb_compose_state_feed)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_compose_state_feed");
    gogl__glfw.wl.xkb.compose_state_get_status = (PFN_xkb_compose_state_get_status)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_compose_state_get_status");
    gogl__glfw.wl.xkb.compose_state_get_one_sym = (PFN_xkb_compose_state_get_one_sym)
        gogl__glfw_dlsym(gogl__glfw.wl.xkb.handle, "xkb_compose_state_get_one_sym");
#endif

    gogl__glfw.wl.display = wl_display_connect(NULL);
    if (!gogl__glfw.wl.display)
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Wayland: Failed to connect to display");
        return GLFW_FALSE;
    }

    gogl__glfw.wl.registry = wl_display_get_registry(gogl__glfw.wl.display);
    wl_registry_add_listener(gogl__glfw.wl.registry, &registryListener, NULL);

    createKeyTables();

    gogl__glfw.wl.xkb.context = xkb_context_new(0);
    if (!gogl__glfw.wl.xkb.context)
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Wayland: Failed to initialize xkb context");
        return GLFW_FALSE;
    }

    // Sync so we got all registry objects
    wl_display_roundtrip(gogl__glfw.wl.display);

    // Sync so we got all initial output events
    wl_display_roundtrip(gogl__glfw.wl.display);

#ifdef __linux__
    if (!gogl__glfwInitJoysticksLinux())
        return GLFW_FALSE;
#endif

    gogl__glfwInitTimerPOSIX();

    gogl__glfw.wl.timerfd = -1;
    if (gogl__glfw.wl.seatVersion >= 4)
        gogl__glfw.wl.timerfd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC);

    if (gogl__glfw.wl.pointer && gogl__glfw.wl.shm)
    {
        cursorTheme = getenv("XCURSOR_THEME");
        cursorSizeStr = getenv("XCURSOR_SIZE");
        cursorSize = 32;
        if (cursorSizeStr)
        {
            errno = 0;
            cursorSizeLong = strtol(cursorSizeStr, &cursorSizeEnd, 10);
            if (!*cursorSizeEnd && !errno && cursorSizeLong > 0 && cursorSizeLong <= INT_MAX)
                cursorSize = (int)cursorSizeLong;
        }
        gogl__glfw.wl.cursorTheme =
            wl_cursor_theme_load(cursorTheme, cursorSize, gogl__glfw.wl.shm);
        if (!gogl__glfw.wl.cursorTheme)
        {
            gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                            "Wayland: Unable to load default cursor theme");
            return GLFW_FALSE;
        }
        // If this happens to be NULL, we just fallback to the scale=1 version.
        gogl__glfw.wl.cursorThemeHiDPI =
            wl_cursor_theme_load(cursorTheme, 2 * cursorSize, gogl__glfw.wl.shm);
        gogl__glfw.wl.cursorSurface =
            wl_compositor_create_surface(gogl__glfw.wl.compositor);
        gogl__glfw.wl.cursorTimerfd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC);
    }

    if (gogl__glfw.wl.seat && gogl__glfw.wl.dataDeviceManager)
    {
        gogl__glfw.wl.dataDevice =
            wl_data_device_manager_get_data_device(gogl__glfw.wl.dataDeviceManager,
                                                   gogl__glfw.wl.seat);
        wl_data_device_add_listener(gogl__glfw.wl.dataDevice, &dataDeviceListener, NULL);
        gogl__glfw.wl.clipboardString = malloc(4096);
        if (!gogl__glfw.wl.clipboardString)
        {
            gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                            "Wayland: Unable to allocate clipboard memory");
            return GLFW_FALSE;
        }
        gogl__glfw.wl.clipboardSize = 4096;
    }

    return GLFW_TRUE;
}

void gogl__glfwPlatformTerminate(void)
{
#ifdef __linux__
    gogl__glfwTerminateJoysticksLinux();
#endif
    gogl__glfwTerminateEGL();
    if (gogl__glfw.wl.egl.handle)
    {
        gogl__glfw_dlclose(gogl__glfw.wl.egl.handle);
        gogl__glfw.wl.egl.handle = NULL;
    }

#ifdef HAVE_XKBCOMMON_COMPOSE_H
    if (gogl__glfw.wl.xkb.composeState)
        xkb_compose_state_unref(gogl__glfw.wl.xkb.composeState);
#endif
    if (gogl__glfw.wl.xkb.keymap)
        xkb_keymap_unref(gogl__glfw.wl.xkb.keymap);
    if (gogl__glfw.wl.xkb.state)
        xkb_state_unref(gogl__glfw.wl.xkb.state);
    if (gogl__glfw.wl.xkb.context)
        xkb_context_unref(gogl__glfw.wl.xkb.context);
    if (gogl__glfw.wl.xkb.handle)
    {
        gogl__glfw_dlclose(gogl__glfw.wl.xkb.handle);
        gogl__glfw.wl.xkb.handle = NULL;
    }

    if (gogl__glfw.wl.cursorTheme)
        wl_cursor_theme_destroy(gogl__glfw.wl.cursorTheme);
    if (gogl__glfw.wl.cursorThemeHiDPI)
        wl_cursor_theme_destroy(gogl__glfw.wl.cursorThemeHiDPI);
    if (gogl__glfw.wl.cursor.handle)
    {
        gogl__glfw_dlclose(gogl__glfw.wl.cursor.handle);
        gogl__glfw.wl.cursor.handle = NULL;
    }

    if (gogl__glfw.wl.cursorSurface)
        wl_surface_destroy(gogl__glfw.wl.cursorSurface);
    if (gogl__glfw.wl.subcompositor)
        wl_subcompositor_destroy(gogl__glfw.wl.subcompositor);
    if (gogl__glfw.wl.compositor)
        wl_compositor_destroy(gogl__glfw.wl.compositor);
    if (gogl__glfw.wl.shm)
        wl_shm_destroy(gogl__glfw.wl.shm);
    if (gogl__glfw.wl.shell)
        wl_shell_destroy(gogl__glfw.wl.shell);
    if (gogl__glfw.wl.viewporter)
        wp_viewporter_destroy(gogl__glfw.wl.viewporter);
    if (gogl__glfw.wl.decorationManager)
        zxdg_decoration_manager_v1_destroy(gogl__glfw.wl.decorationManager);
    if (gogl__glfw.wl.wmBase)
        xdg_wm_base_destroy(gogl__glfw.wl.wmBase);
    if (gogl__glfw.wl.dataSource)
        wl_data_source_destroy(gogl__glfw.wl.dataSource);
    if (gogl__glfw.wl.dataDevice)
        wl_data_device_destroy(gogl__glfw.wl.dataDevice);
    if (gogl__glfw.wl.dataOffer)
        wl_data_offer_destroy(gogl__glfw.wl.dataOffer);
    if (gogl__glfw.wl.dataDeviceManager)
        wl_data_device_manager_destroy(gogl__glfw.wl.dataDeviceManager);
    if (gogl__glfw.wl.pointer)
        wl_pointer_destroy(gogl__glfw.wl.pointer);
    if (gogl__glfw.wl.keyboard)
        wl_keyboard_destroy(gogl__glfw.wl.keyboard);
    if (gogl__glfw.wl.seat)
        wl_seat_destroy(gogl__glfw.wl.seat);
    if (gogl__glfw.wl.relativePointerManager)
        zwp_relative_pointer_manager_v1_destroy(gogl__glfw.wl.relativePointerManager);
    if (gogl__glfw.wl.pointerConstraints)
        zwp_pointer_constraints_v1_destroy(gogl__glfw.wl.pointerConstraints);
    if (gogl__glfw.wl.idleInhibitManager)
        zwp_idle_inhibit_manager_v1_destroy(gogl__glfw.wl.idleInhibitManager);
    if (gogl__glfw.wl.registry)
        wl_registry_destroy(gogl__glfw.wl.registry);
    if (gogl__glfw.wl.display)
    {
        wl_display_flush(gogl__glfw.wl.display);
        wl_display_disconnect(gogl__glfw.wl.display);
    }

    if (gogl__glfw.wl.timerfd >= 0)
        close(gogl__glfw.wl.timerfd);
    if (gogl__glfw.wl.cursorTimerfd >= 0)
        close(gogl__glfw.wl.cursorTimerfd);

    if (gogl__glfw.wl.clipboardString)
        free(gogl__glfw.wl.clipboardString);
    if (gogl__glfw.wl.clipboardSendString)
        free(gogl__glfw.wl.clipboardSendString);
}

const char* gogl__glfwPlatformGetVersionString(void)
{
    return _GLFW_VERSION_NUMBER " Wayland EGL OSMesa"
#if defined(_POSIX_TIMERS) && defined(_POSIX_MONOTONIC_CLOCK)
        " clock_gettime"
#else
        " gettimeofday"
#endif
        " evdev"
#if defined(_GLFW_BUILD_DLL)
        " shared"
#endif
        ;
}
