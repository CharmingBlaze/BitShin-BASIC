//========================================================================
// GLFW 3.3 - www.glfw.org
//------------------------------------------------------------------------
// Copyright (c) 2016 Google Inc.
// Copyright (c) 2016-2019 Camilla Löwy <elmindreda@glfw.org>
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


static int createNativeWindow(_GLFWwindow* window,
                              const _GLFWwndconfig* wndconfig)
{
    window->null.width = wndconfig->width;
    window->null.height = wndconfig->height;

    return GLFW_TRUE;
}


//////////////////////////////////////////////////////////////////////////
//////                       GLFW platform API                      //////
//////////////////////////////////////////////////////////////////////////

int gogl__glfwPlatformCreateWindow(_GLFWwindow* window,
                              const _GLFWwndconfig* wndconfig,
                              const _GLFWctxconfig* ctxconfig,
                              const _GLFWfbconfig* fbconfig)
{
    if (!createNativeWindow(window, wndconfig))
        return GLFW_FALSE;

    if (ctxconfig->client != GLFW_NO_API)
    {
        if (ctxconfig->source == GLFW_NATIVE_CONTEXT_API ||
            ctxconfig->source == GLFW_OSMESA_CONTEXT_API)
        {
            if (!gogl__glfwInitOSMesa())
                return GLFW_FALSE;
            if (!gogl__glfwCreateContextOSMesa(window, ctxconfig, fbconfig))
                return GLFW_FALSE;
        }
        else
        {
            gogl__glfwInputError(GLFW_API_UNAVAILABLE, "Null: EGL not available");
            return GLFW_FALSE;
        }
    }

    return GLFW_TRUE;
}

void gogl__glfwPlatformDestroyWindow(_GLFWwindow* window)
{
    if (window->context.destroy)
        window->context.destroy(window);
}

void gogl__glfwPlatformSetWindowTitle(_GLFWwindow* window, const char* title)
{
}

void gogl__glfwPlatformSetWindowIcon(_GLFWwindow* window, int count,
                                const GLFWimage* images)
{
}

void gogl__glfwPlatformSetWindowMonitor(_GLFWwindow* window,
                                   _GLFWmonitor* monitor,
                                   int xpos, int ypos,
                                   int width, int height,
                                   int refreshRate)
{
}

void gogl__glfwPlatformGetWindowPos(_GLFWwindow* window, int* xpos, int* ypos)
{
}

void gogl__glfwPlatformSetWindowPos(_GLFWwindow* window, int xpos, int ypos)
{
}

void gogl__glfwPlatformGetWindowSize(_GLFWwindow* window, int* width, int* height)
{
    if (width)
        *width = window->null.width;
    if (height)
        *height = window->null.height;
}

void gogl__glfwPlatformSetWindowSize(_GLFWwindow* window, int width, int height)
{
    window->null.width = width;
    window->null.height = height;
}

void gogl__glfwPlatformSetWindowSizeLimits(_GLFWwindow* window,
                                      int minwidth, int minheight,
                                      int maxwidth, int maxheight)
{
}

void gogl__glfwPlatformSetWindowAspectRatio(_GLFWwindow* window, int n, int d)
{
}

void gogl__glfwPlatformGetFramebufferSize(_GLFWwindow* window, int* width, int* height)
{
    if (width)
        *width = window->null.width;
    if (height)
        *height = window->null.height;
}

void gogl__glfwPlatformGetWindowFrameSize(_GLFWwindow* window,
                                     int* left, int* top,
                                     int* right, int* bottom)
{
}

void gogl__glfwPlatformGetWindowContentScale(_GLFWwindow* window,
                                        float* xscale, float* yscale)
{
    if (xscale)
        *xscale = 1.f;
    if (yscale)
        *yscale = 1.f;
}

void gogl__glfwPlatformIconifyWindow(_GLFWwindow* window)
{
}

void gogl__glfwPlatformRestoreWindow(_GLFWwindow* window)
{
}

void gogl__glfwPlatformMaximizeWindow(_GLFWwindow* window)
{
}

int gogl__glfwPlatformWindowMaximized(_GLFWwindow* window)
{
    return GLFW_FALSE;
}

int gogl__glfwPlatformWindowHovered(_GLFWwindow* window)
{
    return GLFW_FALSE;
}

int gogl__glfwPlatformFramebufferTransparent(_GLFWwindow* window)
{
    return GLFW_FALSE;
}

void gogl__glfwPlatformSetWindowResizable(_GLFWwindow* window, GLFWbool enabled)
{
}

void gogl__glfwPlatformSetWindowDecorated(_GLFWwindow* window, GLFWbool enabled)
{
}

void gogl__glfwPlatformSetWindowFloating(_GLFWwindow* window, GLFWbool enabled)
{
}

float gogl__glfwPlatformGetWindowOpacity(_GLFWwindow* window)
{
    return 1.f;
}

void gogl__glfwPlatformSetWindowOpacity(_GLFWwindow* window, float opacity)
{
}

void gogl__glfwPlatformSetRawMouseMotion(_GLFWwindow *window, GLFWbool enabled)
{
}

GLFWbool gogl__glfwPlatformRawMouseMotionSupported(void)
{
    return GLFW_FALSE;
}

void gogl__glfwPlatformShowWindow(_GLFWwindow* window)
{
}


void gogl__glfwPlatformRequestWindowAttention(_GLFWwindow* window)
{
}

void gogl__glfwPlatformUnhideWindow(_GLFWwindow* window)
{
}

void gogl__glfwPlatformHideWindow(_GLFWwindow* window)
{
}

void gogl__glfwPlatformFocusWindow(_GLFWwindow* window)
{
}

int gogl__glfwPlatformWindowFocused(_GLFWwindow* window)
{
    return GLFW_FALSE;
}

int gogl__glfwPlatformWindowIconified(_GLFWwindow* window)
{
    return GLFW_FALSE;
}

int gogl__glfwPlatformWindowVisible(_GLFWwindow* window)
{
    return GLFW_FALSE;
}

void gogl__glfwPlatformPollEvents(void)
{
}

void gogl__glfwPlatformWaitEvents(void)
{
}

void gogl__glfwPlatformWaitEventsTimeout(double timeout)
{
}

void gogl__glfwPlatformPostEmptyEvent(void)
{
}

void gogl__glfwPlatformGetCursorPos(_GLFWwindow* window, double* xpos, double* ypos)
{
}

void gogl__glfwPlatformSetCursorPos(_GLFWwindow* window, double x, double y)
{
}

void gogl__glfwPlatformSetCursorMode(_GLFWwindow* window, int mode)
{
}

int gogl__glfwPlatformCreateCursor(_GLFWcursor* cursor,
                              const GLFWimage* image,
                              int xhot, int yhot)
{
    return GLFW_TRUE;
}

int gogl__glfwPlatformCreateStandardCursor(_GLFWcursor* cursor, int shape)
{
    return GLFW_TRUE;
}

void gogl__glfwPlatformDestroyCursor(_GLFWcursor* cursor)
{
}

void gogl__glfwPlatformSetCursor(_GLFWwindow* window, _GLFWcursor* cursor)
{
}

void gogl__glfwPlatformSetClipboardString(const char* string)
{
}

const char* gogl__glfwPlatformGetClipboardString(void)
{
    return NULL;
}

const char* gogl__glfwPlatformGetScancodeName(int scancode)
{
    return "";
}

int gogl__glfwPlatformGetKeyScancode(int key)
{
    return -1;
}

void gogl__glfwPlatformGetRequiredInstanceExtensions(char** extensions)
{
}

int gogl__glfwPlatformGetPhysicalDevicePresentationSupport(VkInstance instance,
                                                      VkPhysicalDevice device,
                                                      uint32_t queuefamily)
{
    return GLFW_FALSE;
}

VkResult gogl__glfwPlatformCreateWindowSurface(VkInstance instance,
                                          _GLFWwindow* window,
                                          const VkAllocationCallbacks* allocator,
                                          VkSurfaceKHR* surface)
{
    // This seems like the most appropriate error to return here
    return VK_ERROR_INITIALIZATION_FAILED;
}

