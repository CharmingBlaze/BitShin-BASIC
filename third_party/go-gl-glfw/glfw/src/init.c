//========================================================================
// GLFW 3.3 - www.glfw.org
//------------------------------------------------------------------------
// Copyright (c) 2002-2006 Marcus Geelnard
// Copyright (c) 2006-2018 Camilla Löwy <elmindreda@glfw.org>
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
// Please use C89 style variable declarations in this file because VS 2010
//========================================================================

#include "internal.h"
#include "mappings.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <assert.h>


// The global variables below comprise all mutable global data in GLFW
//
// Any other global variable is a bug

// Global state shared between compilation units of GLFW
//
_GLFWlibrary gogl__glfw = { GLFW_FALSE };

// These are outside of gogl__glfw so they can be used before initialization and
// after termination
//
static _GLFWerror gogl__glfwMainThreadError;
static GLFWerrorfun gogl__glfwErrorCallback;
static _GLFWinitconfig gogl__glfwInitHints =
{
    GLFW_TRUE,      // hat buttons
    {
        GLFW_TRUE,  // macOS menu bar
        GLFW_TRUE   // macOS bundle chdir
    }
};

// Terminate the library
//
static void terminate(void)
{
    int i;

    memset(&gogl__glfw.callbacks, 0, sizeof(gogl__glfw.callbacks));

    while (gogl__glfw.windowListHead)
        gogl_glfwDestroyWindow((GLFWwindow*) gogl__glfw.windowListHead);

    while (gogl__glfw.cursorListHead)
        gogl_glfwDestroyCursor((GLFWcursor*) gogl__glfw.cursorListHead);

    for (i = 0;  i < gogl__glfw.monitorCount;  i++)
    {
        _GLFWmonitor* monitor = gogl__glfw.monitors[i];
        if (monitor->originalRamp.size)
            gogl__glfwPlatformSetGammaRamp(monitor, &monitor->originalRamp);
        gogl__glfwFreeMonitor(monitor);
    }

    free(gogl__glfw.monitors);
    gogl__glfw.monitors = NULL;
    gogl__glfw.monitorCount = 0;

    free(gogl__glfw.mappings);
    gogl__glfw.mappings = NULL;
    gogl__glfw.mappingCount = 0;

    gogl__glfwTerminateVulkan();
    gogl__glfwPlatformTerminate();

    gogl__glfw.initialized = GLFW_FALSE;

    while (gogl__glfw.errorListHead)
    {
        _GLFWerror* error = gogl__glfw.errorListHead;
        gogl__glfw.errorListHead = error->next;
        free(error);
    }

    gogl__glfwPlatformDestroyTls(&gogl__glfw.contextSlot);
    gogl__glfwPlatformDestroyTls(&gogl__glfw.errorSlot);
    gogl__glfwPlatformDestroyMutex(&gogl__glfw.errorLock);

    memset(&gogl__glfw, 0, sizeof(gogl__glfw));
}


//////////////////////////////////////////////////////////////////////////
//////                       GLFW internal API                      //////
//////////////////////////////////////////////////////////////////////////

char* gogl__glfw_strdup(const char* source)
{
    const size_t length = strlen(source);
    char* result = calloc(length + 1, 1);
    strcpy(result, source);
    return result;
}

float gogl__glfw_fminf(float a, float b)
{
    if (a != a)
        return b;
    else if (b != b)
        return a;
    else if (a < b)
        return a;
    else
        return b;
}

float gogl__glfw_fmaxf(float a, float b)
{
    if (a != a)
        return b;
    else if (b != b)
        return a;
    else if (a > b)
        return a;
    else
        return b;
}


//////////////////////////////////////////////////////////////////////////
//////                         GLFW event API                       //////
//////////////////////////////////////////////////////////////////////////

// Notifies shared code of an error
//
void gogl__glfwInputError(int code, const char* format, ...)
{
    _GLFWerror* error;
    char description[_GLFW_MESSAGE_SIZE];

    if (format)
    {
        va_list vl;

        va_start(vl, format);
        vsnprintf(description, sizeof(description), format, vl);
        va_end(vl);

        description[sizeof(description) - 1] = '\0';
    }
    else
    {
        if (code == GLFW_NOT_INITIALIZED)
            strcpy(description, "The GLFW library is not initialized");
        else if (code == GLFW_NO_CURRENT_CONTEXT)
            strcpy(description, "There is no current context");
        else if (code == GLFW_INVALID_ENUM)
            strcpy(description, "Invalid argument for enum parameter");
        else if (code == GLFW_INVALID_VALUE)
            strcpy(description, "Invalid value for parameter");
        else if (code == GLFW_OUT_OF_MEMORY)
            strcpy(description, "Out of memory");
        else if (code == GLFW_API_UNAVAILABLE)
            strcpy(description, "The requested API is unavailable");
        else if (code == GLFW_VERSION_UNAVAILABLE)
            strcpy(description, "The requested API version is unavailable");
        else if (code == GLFW_PLATFORM_ERROR)
            strcpy(description, "A platform-specific error occurred");
        else if (code == GLFW_FORMAT_UNAVAILABLE)
            strcpy(description, "The requested format is unavailable");
        else if (code == GLFW_NO_WINDOW_CONTEXT)
            strcpy(description, "The specified window has no context");
        else
            strcpy(description, "ERROR: UNKNOWN GLFW ERROR");
    }

    if (gogl__glfw.initialized)
    {
        error = gogl__glfwPlatformGetTls(&gogl__glfw.errorSlot);
        if (!error)
        {
            error = calloc(1, sizeof(_GLFWerror));
            gogl__glfwPlatformSetTls(&gogl__glfw.errorSlot, error);
            gogl__glfwPlatformLockMutex(&gogl__glfw.errorLock);
            error->next = gogl__glfw.errorListHead;
            gogl__glfw.errorListHead = error;
            gogl__glfwPlatformUnlockMutex(&gogl__glfw.errorLock);
        }
    }
    else
        error = &gogl__glfwMainThreadError;

    error->code = code;
    strcpy(error->description, description);

    if (gogl__glfwErrorCallback)
        gogl__glfwErrorCallback(code, description);
}


//////////////////////////////////////////////////////////////////////////
//////                        GLFW public API                       //////
//////////////////////////////////////////////////////////////////////////

GLFWAPI int gogl_glfwInit(void)
{
    if (gogl__glfw.initialized)
        return GLFW_TRUE;

    memset(&gogl__glfw, 0, sizeof(gogl__glfw));
    gogl__glfw.hints.init = gogl__glfwInitHints;

    if (!gogl__glfwPlatformInit())
    {
        terminate();
        return GLFW_FALSE;
    }

    if (!gogl__glfwPlatformCreateMutex(&gogl__glfw.errorLock) ||
        !gogl__glfwPlatformCreateTls(&gogl__glfw.errorSlot) ||
        !gogl__glfwPlatformCreateTls(&gogl__glfw.contextSlot))
    {
        terminate();
        return GLFW_FALSE;
    }

    gogl__glfwPlatformSetTls(&gogl__glfw.errorSlot, &gogl__glfwMainThreadError);

    gogl__glfw.initialized = GLFW_TRUE;
    gogl__glfw.timer.offset = gogl__glfwPlatformGetTimerValue();

    gogl_glfwDefaultWindowHints();

    {
        int i;

        for (i = 0;  gogl__glfwDefaultMappings[i];  i++)
        {
            if (!gogl_glfwUpdateGamepadMappings(gogl__glfwDefaultMappings[i]))
            {
                terminate();
                return GLFW_FALSE;
            }
        }
    }

    return GLFW_TRUE;
}

GLFWAPI void gogl_glfwTerminate(void)
{
    if (!gogl__glfw.initialized)
        return;

    terminate();
}

GLFWAPI void gogl_glfwInitHint(int hint, int value)
{
    switch (hint)
    {
        case GLFW_JOYSTICK_HAT_BUTTONS:
            gogl__glfwInitHints.hatButtons = value;
            return;
        case GLFW_COCOA_CHDIR_RESOURCES:
            gogl__glfwInitHints.ns.chdir = value;
            return;
        case GLFW_COCOA_MENUBAR:
            gogl__glfwInitHints.ns.menubar = value;
            return;
    }

    gogl__glfwInputError(GLFW_INVALID_ENUM,
                    "Invalid init hint 0x%08X", hint);
}

GLFWAPI void gogl_glfwGetVersion(int* major, int* minor, int* rev)
{
    if (major != NULL)
        *major = GLFW_VERSION_MAJOR;
    if (minor != NULL)
        *minor = GLFW_VERSION_MINOR;
    if (rev != NULL)
        *rev = GLFW_VERSION_REVISION;
}

GLFWAPI const char* gogl_glfwGetVersionString(void)
{
    return gogl__glfwPlatformGetVersionString();
}

GLFWAPI int gogl_glfwGetError(const char** description)
{
    _GLFWerror* error;
    int code = GLFW_NO_ERROR;

    if (description)
        *description = NULL;

    if (gogl__glfw.initialized)
        error = gogl__glfwPlatformGetTls(&gogl__glfw.errorSlot);
    else
        error = &gogl__glfwMainThreadError;

    if (error)
    {
        code = error->code;
        error->code = GLFW_NO_ERROR;
        if (description && code)
            *description = error->description;
    }

    return code;
}

GLFWAPI GLFWerrorfun gogl_glfwSetErrorCallback(GLFWerrorfun cbfun)
{
    _GLFW_SWAP_POINTERS(gogl__glfwErrorCallback, cbfun);
    return cbfun;
}

