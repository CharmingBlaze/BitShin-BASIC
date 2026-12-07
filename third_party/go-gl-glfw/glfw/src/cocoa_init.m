//========================================================================
// GLFW 3.3 macOS - www.glfw.org
//------------------------------------------------------------------------
// Copyright (c) 2009-2019 Camilla Löwy <elmindreda@glfw.org>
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
#include <sys/param.h> // For MAXPATHLEN

// Needed for _NSGetProgname
#include <crt_externs.h>

// Change to our application bundle's resources directory, if present
//
static void changeToResourcesDirectory(void)
{
    char resourcesPath[MAXPATHLEN];

    CFBundleRef bundle = CFBundleGetMainBundle();
    if (!bundle)
        return;

    CFURLRef resourcesURL = CFBundleCopyResourcesDirectoryURL(bundle);

    CFStringRef last = CFURLCopyLastPathComponent(resourcesURL);
    if (CFStringCompare(CFSTR("Resources"), last, 0) != kCFCompareEqualTo)
    {
        CFRelease(last);
        CFRelease(resourcesURL);
        return;
    }

    CFRelease(last);

    if (!CFURLGetFileSystemRepresentation(resourcesURL,
                                          true,
                                          (UInt8*) resourcesPath,
                                          MAXPATHLEN))
    {
        CFRelease(resourcesURL);
        return;
    }

    CFRelease(resourcesURL);

    chdir(resourcesPath);
}

// Set up the menu bar (manually)
// This is nasty, nasty stuff -- calls to undocumented semi-private APIs that
// could go away at any moment, lots of stuff that really should be
// localize(d|able), etc.  Add a nib to save us this horror.
//
static void createMenuBar(void)
{
    size_t i;
    NSString* appName = nil;
    NSDictionary* bundleInfo = [[NSBundle mainBundle] infoDictionary];
    NSString* nameKeys[] =
    {
        @"CFBundleDisplayName",
        @"CFBundleName",
        @"CFBundleExecutable",
    };

    // Try to figure out what the calling application is called

    for (i = 0;  i < sizeof(nameKeys) / sizeof(nameKeys[0]);  i++)
    {
        id name = bundleInfo[nameKeys[i]];
        if (name &&
            [name isKindOfClass:[NSString class]] &&
            ![name isEqualToString:@""])
        {
            appName = name;
            break;
        }
    }

    if (!appName)
    {
        char** progname = _NSGetProgname();
        if (progname && *progname)
            appName = @(*progname);
        else
            appName = @"GLFW Application";
    }

    NSMenu* bar = [[NSMenu alloc] init];
    [NSApp setMainMenu:bar];

    NSMenuItem* appMenuItem =
        [bar addItemWithTitle:@"" action:NULL keyEquivalent:@""];
    NSMenu* appMenu = [[NSMenu alloc] init];
    [appMenuItem setSubmenu:appMenu];

    [appMenu addItemWithTitle:[NSString stringWithFormat:@"About %@", appName]
                       action:@selector(orderFrontStandardAboutPanel:)
                keyEquivalent:@""];
    [appMenu addItem:[NSMenuItem separatorItem]];
    NSMenu* servicesMenu = [[NSMenu alloc] init];
    [NSApp setServicesMenu:servicesMenu];
    [[appMenu addItemWithTitle:@"Services"
                       action:NULL
                keyEquivalent:@""] setSubmenu:servicesMenu];
    [servicesMenu release];
    [appMenu addItem:[NSMenuItem separatorItem]];
    [appMenu addItemWithTitle:[NSString stringWithFormat:@"Hide %@", appName]
                       action:@selector(hide:)
                keyEquivalent:@"h"];
    [[appMenu addItemWithTitle:@"Hide Others"
                       action:@selector(hideOtherApplications:)
                keyEquivalent:@"h"]
        setKeyEquivalentModifierMask:NSEventModifierFlagOption | NSEventModifierFlagCommand];
    [appMenu addItemWithTitle:@"Show All"
                       action:@selector(unhideAllApplications:)
                keyEquivalent:@""];
    [appMenu addItem:[NSMenuItem separatorItem]];
    [appMenu addItemWithTitle:[NSString stringWithFormat:@"Quit %@", appName]
                       action:@selector(terminate:)
                keyEquivalent:@"q"];

    NSMenuItem* windowMenuItem =
        [bar addItemWithTitle:@"" action:NULL keyEquivalent:@""];
    [bar release];
    NSMenu* windowMenu = [[NSMenu alloc] initWithTitle:@"Window"];
    [NSApp setWindowsMenu:windowMenu];
    [windowMenuItem setSubmenu:windowMenu];

    [windowMenu addItemWithTitle:@"Minimize"
                          action:@selector(performMiniaturize:)
                   keyEquivalent:@"m"];
    [windowMenu addItemWithTitle:@"Zoom"
                          action:@selector(performZoom:)
                   keyEquivalent:@""];
    [windowMenu addItem:[NSMenuItem separatorItem]];
    [windowMenu addItemWithTitle:@"Bring All to Front"
                          action:@selector(arrangeInFront:)
                   keyEquivalent:@""];

    // TODO: Make this appear at the bottom of the menu (for consistency)
    [windowMenu addItem:[NSMenuItem separatorItem]];
    [[windowMenu addItemWithTitle:@"Enter Full Screen"
                           action:@selector(toggleFullScreen:)
                    keyEquivalent:@"f"]
     setKeyEquivalentModifierMask:NSEventModifierFlagControl | NSEventModifierFlagCommand];

    // Prior to Snow Leopard, we need to use this oddly-named semi-private API
    // to get the application menu working properly.
    SEL setAppleMenuSelector = NSSelectorFromString(@"setAppleMenu:");
    [NSApp performSelector:setAppleMenuSelector withObject:appMenu];
}

// Create key code translation tables
//
static void createKeyTables(void)
{
    int scancode;

    memset(gogl__glfw.ns.keycodes, -1, sizeof(gogl__glfw.ns.keycodes));
    memset(gogl__glfw.ns.scancodes, -1, sizeof(gogl__glfw.ns.scancodes));

    gogl__glfw.ns.keycodes[0x1D] = GLFW_KEY_0;
    gogl__glfw.ns.keycodes[0x12] = GLFW_KEY_1;
    gogl__glfw.ns.keycodes[0x13] = GLFW_KEY_2;
    gogl__glfw.ns.keycodes[0x14] = GLFW_KEY_3;
    gogl__glfw.ns.keycodes[0x15] = GLFW_KEY_4;
    gogl__glfw.ns.keycodes[0x17] = GLFW_KEY_5;
    gogl__glfw.ns.keycodes[0x16] = GLFW_KEY_6;
    gogl__glfw.ns.keycodes[0x1A] = GLFW_KEY_7;
    gogl__glfw.ns.keycodes[0x1C] = GLFW_KEY_8;
    gogl__glfw.ns.keycodes[0x19] = GLFW_KEY_9;
    gogl__glfw.ns.keycodes[0x00] = GLFW_KEY_A;
    gogl__glfw.ns.keycodes[0x0B] = GLFW_KEY_B;
    gogl__glfw.ns.keycodes[0x08] = GLFW_KEY_C;
    gogl__glfw.ns.keycodes[0x02] = GLFW_KEY_D;
    gogl__glfw.ns.keycodes[0x0E] = GLFW_KEY_E;
    gogl__glfw.ns.keycodes[0x03] = GLFW_KEY_F;
    gogl__glfw.ns.keycodes[0x05] = GLFW_KEY_G;
    gogl__glfw.ns.keycodes[0x04] = GLFW_KEY_H;
    gogl__glfw.ns.keycodes[0x22] = GLFW_KEY_I;
    gogl__glfw.ns.keycodes[0x26] = GLFW_KEY_J;
    gogl__glfw.ns.keycodes[0x28] = GLFW_KEY_K;
    gogl__glfw.ns.keycodes[0x25] = GLFW_KEY_L;
    gogl__glfw.ns.keycodes[0x2E] = GLFW_KEY_M;
    gogl__glfw.ns.keycodes[0x2D] = GLFW_KEY_N;
    gogl__glfw.ns.keycodes[0x1F] = GLFW_KEY_O;
    gogl__glfw.ns.keycodes[0x23] = GLFW_KEY_P;
    gogl__glfw.ns.keycodes[0x0C] = GLFW_KEY_Q;
    gogl__glfw.ns.keycodes[0x0F] = GLFW_KEY_R;
    gogl__glfw.ns.keycodes[0x01] = GLFW_KEY_S;
    gogl__glfw.ns.keycodes[0x11] = GLFW_KEY_T;
    gogl__glfw.ns.keycodes[0x20] = GLFW_KEY_U;
    gogl__glfw.ns.keycodes[0x09] = GLFW_KEY_V;
    gogl__glfw.ns.keycodes[0x0D] = GLFW_KEY_W;
    gogl__glfw.ns.keycodes[0x07] = GLFW_KEY_X;
    gogl__glfw.ns.keycodes[0x10] = GLFW_KEY_Y;
    gogl__glfw.ns.keycodes[0x06] = GLFW_KEY_Z;

    gogl__glfw.ns.keycodes[0x27] = GLFW_KEY_APOSTROPHE;
    gogl__glfw.ns.keycodes[0x2A] = GLFW_KEY_BACKSLASH;
    gogl__glfw.ns.keycodes[0x2B] = GLFW_KEY_COMMA;
    gogl__glfw.ns.keycodes[0x18] = GLFW_KEY_EQUAL;
    gogl__glfw.ns.keycodes[0x32] = GLFW_KEY_GRAVE_ACCENT;
    gogl__glfw.ns.keycodes[0x21] = GLFW_KEY_LEFT_BRACKET;
    gogl__glfw.ns.keycodes[0x1B] = GLFW_KEY_MINUS;
    gogl__glfw.ns.keycodes[0x2F] = GLFW_KEY_PERIOD;
    gogl__glfw.ns.keycodes[0x1E] = GLFW_KEY_RIGHT_BRACKET;
    gogl__glfw.ns.keycodes[0x29] = GLFW_KEY_SEMICOLON;
    gogl__glfw.ns.keycodes[0x2C] = GLFW_KEY_SLASH;
    gogl__glfw.ns.keycodes[0x0A] = GLFW_KEY_WORLD_1;

    gogl__glfw.ns.keycodes[0x33] = GLFW_KEY_BACKSPACE;
    gogl__glfw.ns.keycodes[0x39] = GLFW_KEY_CAPS_LOCK;
    gogl__glfw.ns.keycodes[0x75] = GLFW_KEY_DELETE;
    gogl__glfw.ns.keycodes[0x7D] = GLFW_KEY_DOWN;
    gogl__glfw.ns.keycodes[0x77] = GLFW_KEY_END;
    gogl__glfw.ns.keycodes[0x24] = GLFW_KEY_ENTER;
    gogl__glfw.ns.keycodes[0x35] = GLFW_KEY_ESCAPE;
    gogl__glfw.ns.keycodes[0x7A] = GLFW_KEY_F1;
    gogl__glfw.ns.keycodes[0x78] = GLFW_KEY_F2;
    gogl__glfw.ns.keycodes[0x63] = GLFW_KEY_F3;
    gogl__glfw.ns.keycodes[0x76] = GLFW_KEY_F4;
    gogl__glfw.ns.keycodes[0x60] = GLFW_KEY_F5;
    gogl__glfw.ns.keycodes[0x61] = GLFW_KEY_F6;
    gogl__glfw.ns.keycodes[0x62] = GLFW_KEY_F7;
    gogl__glfw.ns.keycodes[0x64] = GLFW_KEY_F8;
    gogl__glfw.ns.keycodes[0x65] = GLFW_KEY_F9;
    gogl__glfw.ns.keycodes[0x6D] = GLFW_KEY_F10;
    gogl__glfw.ns.keycodes[0x67] = GLFW_KEY_F11;
    gogl__glfw.ns.keycodes[0x6F] = GLFW_KEY_F12;
    gogl__glfw.ns.keycodes[0x69] = GLFW_KEY_F13;
    gogl__glfw.ns.keycodes[0x6B] = GLFW_KEY_F14;
    gogl__glfw.ns.keycodes[0x71] = GLFW_KEY_F15;
    gogl__glfw.ns.keycodes[0x6A] = GLFW_KEY_F16;
    gogl__glfw.ns.keycodes[0x40] = GLFW_KEY_F17;
    gogl__glfw.ns.keycodes[0x4F] = GLFW_KEY_F18;
    gogl__glfw.ns.keycodes[0x50] = GLFW_KEY_F19;
    gogl__glfw.ns.keycodes[0x5A] = GLFW_KEY_F20;
    gogl__glfw.ns.keycodes[0x73] = GLFW_KEY_HOME;
    gogl__glfw.ns.keycodes[0x72] = GLFW_KEY_INSERT;
    gogl__glfw.ns.keycodes[0x7B] = GLFW_KEY_LEFT;
    gogl__glfw.ns.keycodes[0x3A] = GLFW_KEY_LEFT_ALT;
    gogl__glfw.ns.keycodes[0x3B] = GLFW_KEY_LEFT_CONTROL;
    gogl__glfw.ns.keycodes[0x38] = GLFW_KEY_LEFT_SHIFT;
    gogl__glfw.ns.keycodes[0x37] = GLFW_KEY_LEFT_SUPER;
    gogl__glfw.ns.keycodes[0x6E] = GLFW_KEY_MENU;
    gogl__glfw.ns.keycodes[0x47] = GLFW_KEY_NUM_LOCK;
    gogl__glfw.ns.keycodes[0x79] = GLFW_KEY_PAGE_DOWN;
    gogl__glfw.ns.keycodes[0x74] = GLFW_KEY_PAGE_UP;
    gogl__glfw.ns.keycodes[0x7C] = GLFW_KEY_RIGHT;
    gogl__glfw.ns.keycodes[0x3D] = GLFW_KEY_RIGHT_ALT;
    gogl__glfw.ns.keycodes[0x3E] = GLFW_KEY_RIGHT_CONTROL;
    gogl__glfw.ns.keycodes[0x3C] = GLFW_KEY_RIGHT_SHIFT;
    gogl__glfw.ns.keycodes[0x36] = GLFW_KEY_RIGHT_SUPER;
    gogl__glfw.ns.keycodes[0x31] = GLFW_KEY_SPACE;
    gogl__glfw.ns.keycodes[0x30] = GLFW_KEY_TAB;
    gogl__glfw.ns.keycodes[0x7E] = GLFW_KEY_UP;

    gogl__glfw.ns.keycodes[0x52] = GLFW_KEY_KP_0;
    gogl__glfw.ns.keycodes[0x53] = GLFW_KEY_KP_1;
    gogl__glfw.ns.keycodes[0x54] = GLFW_KEY_KP_2;
    gogl__glfw.ns.keycodes[0x55] = GLFW_KEY_KP_3;
    gogl__glfw.ns.keycodes[0x56] = GLFW_KEY_KP_4;
    gogl__glfw.ns.keycodes[0x57] = GLFW_KEY_KP_5;
    gogl__glfw.ns.keycodes[0x58] = GLFW_KEY_KP_6;
    gogl__glfw.ns.keycodes[0x59] = GLFW_KEY_KP_7;
    gogl__glfw.ns.keycodes[0x5B] = GLFW_KEY_KP_8;
    gogl__glfw.ns.keycodes[0x5C] = GLFW_KEY_KP_9;
    gogl__glfw.ns.keycodes[0x45] = GLFW_KEY_KP_ADD;
    gogl__glfw.ns.keycodes[0x41] = GLFW_KEY_KP_DECIMAL;
    gogl__glfw.ns.keycodes[0x4B] = GLFW_KEY_KP_DIVIDE;
    gogl__glfw.ns.keycodes[0x4C] = GLFW_KEY_KP_ENTER;
    gogl__glfw.ns.keycodes[0x51] = GLFW_KEY_KP_EQUAL;
    gogl__glfw.ns.keycodes[0x43] = GLFW_KEY_KP_MULTIPLY;
    gogl__glfw.ns.keycodes[0x4E] = GLFW_KEY_KP_SUBTRACT;

    for (scancode = 0;  scancode < 256;  scancode++)
    {
        // Store the reverse translation for faster key name lookup
        if (gogl__glfw.ns.keycodes[scancode] >= 0)
            gogl__glfw.ns.scancodes[gogl__glfw.ns.keycodes[scancode]] = scancode;
    }
}

// Retrieve Unicode data for the current keyboard layout
//
static GLFWbool updateUnicodeDataNS(void)
{
    if (gogl__glfw.ns.inputSource)
    {
        CFRelease(gogl__glfw.ns.inputSource);
        gogl__glfw.ns.inputSource = NULL;
        gogl__glfw.ns.unicodeData = nil;
    }

    gogl__glfw.ns.inputSource = TISCopyCurrentKeyboardLayoutInputSource();
    if (!gogl__glfw.ns.inputSource)
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Cocoa: Failed to retrieve keyboard layout input source");
        return GLFW_FALSE;
    }

    gogl__glfw.ns.unicodeData =
        TISGetInputSourceProperty(gogl__glfw.ns.inputSource,
                                  kTISPropertyUnicodeKeyLayoutData);
    if (!gogl__glfw.ns.unicodeData)
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Cocoa: Failed to retrieve keyboard layout Unicode data");
        return GLFW_FALSE;
    }

    return GLFW_TRUE;
}

// Load HIToolbox.framework and the TIS symbols we need from it
//
static GLFWbool initializeTIS(void)
{
    // This works only because Cocoa has already loaded it properly
    gogl__glfw.ns.tis.bundle =
        CFBundleGetBundleWithIdentifier(CFSTR("com.apple.HIToolbox"));
    if (!gogl__glfw.ns.tis.bundle)
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Cocoa: Failed to load HIToolbox.framework");
        return GLFW_FALSE;
    }

    CFStringRef* kPropertyUnicodeKeyLayoutData =
        CFBundleGetDataPointerForName(gogl__glfw.ns.tis.bundle,
                                      CFSTR("kTISPropertyUnicodeKeyLayoutData"));
    gogl__glfw.ns.tis.CopyCurrentKeyboardLayoutInputSource =
        CFBundleGetFunctionPointerForName(gogl__glfw.ns.tis.bundle,
                                          CFSTR("TISCopyCurrentKeyboardLayoutInputSource"));
    gogl__glfw.ns.tis.GetInputSourceProperty =
        CFBundleGetFunctionPointerForName(gogl__glfw.ns.tis.bundle,
                                          CFSTR("TISGetInputSourceProperty"));
    gogl__glfw.ns.tis.GetKbdType =
        CFBundleGetFunctionPointerForName(gogl__glfw.ns.tis.bundle,
                                          CFSTR("LMGetKbdType"));

    if (!kPropertyUnicodeKeyLayoutData ||
        !TISCopyCurrentKeyboardLayoutInputSource ||
        !TISGetInputSourceProperty ||
        !LMGetKbdType)
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Cocoa: Failed to load TIS API symbols");
        return GLFW_FALSE;
    }

    gogl__glfw.ns.tis.kPropertyUnicodeKeyLayoutData =
        *kPropertyUnicodeKeyLayoutData;

    return updateUnicodeDataNS();
}

@interface GoglGLFWHelper : NSObject
@end

@implementation GoglGLFWHelper

- (void)selectedKeyboardInputSourceChanged:(NSObject* )object
{
    updateUnicodeDataNS();
}

- (void)doNothing:(id)object
{
}

@end // GoglGLFWHelper

@interface GoglGLFWApplicationDelegate : NSObject <NSApplicationDelegate>
@end

@implementation GoglGLFWApplicationDelegate

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender
{
    _GLFWwindow* window;

    for (window = gogl__glfw.windowListHead;  window;  window = window->next)
        gogl__glfwInputWindowCloseRequest(window);

    return NSTerminateCancel;
}

- (void)applicationDidChangeScreenParameters:(NSNotification *) notification
{
    _GLFWwindow* window;

    for (window = gogl__glfw.windowListHead;  window;  window = window->next)
    {
        if (window->context.client != GLFW_NO_API)
            [window->context.nsgl.object update];
    }

    gogl__glfwPollMonitorsNS();
}

- (void)applicationWillFinishLaunching:(NSNotification *)notification
{
    if (gogl__glfw.hints.init.ns.menubar)
    {
        // Menu bar setup must go between sharedApplication and finishLaunching
        // in order to properly emulate the behavior of NSApplicationMain

        if ([[NSBundle mainBundle] pathForResource:@"MainMenu" ofType:@"nib"])
        {
            [[NSBundle mainBundle] loadNibNamed:@"MainMenu"
                                          owner:NSApp
                                topLevelObjects:&gogl__glfw.ns.nibObjects];
        }
        else
            createMenuBar();
    }
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification
{
    gogl__glfw.ns.finishedLaunching = GLFW_TRUE;
    gogl__glfwPlatformPostEmptyEvent();

    // In case we are unbundled, make us a proper UI application
    if (gogl__glfw.hints.init.ns.menubar)
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];

    [NSApp stop:nil];
}

- (void)applicationDidHide:(NSNotification *)notification
{
    int i;

    for (i = 0;  i < gogl__glfw.monitorCount;  i++)
        gogl__glfwRestoreVideoModeNS(gogl__glfw.monitors[i]);
}

@end // GoglGLFWApplicationDelegate


//////////////////////////////////////////////////////////////////////////
//////                       GLFW internal API                      //////
//////////////////////////////////////////////////////////////////////////

void* gogl__glfwLoadLocalVulkanLoaderNS(void)
{
    CFBundleRef bundle = CFBundleGetMainBundle();
    if (!bundle)
        return NULL;

    CFURLRef url =
        CFBundleCopyAuxiliaryExecutableURL(bundle, CFSTR("libvulkan.1.dylib"));
    if (!url)
        return NULL;

    char path[PATH_MAX];
    void* handle = NULL;

    if (CFURLGetFileSystemRepresentation(url, true, (UInt8*) path, sizeof(path) - 1))
        handle = gogl__glfw_dlopen(path);

    CFRelease(url);
    return handle;
}


//////////////////////////////////////////////////////////////////////////
//////                       GLFW platform API                      //////
//////////////////////////////////////////////////////////////////////////

int gogl__glfwPlatformInit(void)
{
    @autoreleasepool {

    gogl__glfw.ns.helper = [[GoglGLFWHelper alloc] init];

    [NSThread detachNewThreadSelector:@selector(doNothing:)
                             toTarget:gogl__glfw.ns.helper
                           withObject:nil];

    if (NSApp)
        gogl__glfw.ns.finishedLaunching = GLFW_TRUE;

    [NSApplication sharedApplication];

    gogl__glfw.ns.delegate = [[GoglGLFWApplicationDelegate alloc] init];
    if (gogl__glfw.ns.delegate == nil)
    {
        gogl__glfwInputError(GLFW_PLATFORM_ERROR,
                        "Cocoa: Failed to create application delegate");
        return GLFW_FALSE;
    }

    [NSApp setDelegate:gogl__glfw.ns.delegate];

    NSEvent* (^block)(NSEvent*) = ^ NSEvent* (NSEvent* event)
    {
        if ([event modifierFlags] & NSEventModifierFlagCommand)
            [[NSApp keyWindow] sendEvent:event];

        return event;
    };

    gogl__glfw.ns.keyUpMonitor =
        [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyUp
                                              handler:block];

    if (gogl__glfw.hints.init.ns.chdir)
        changeToResourcesDirectory();

    // Press and Hold prevents some keys from emitting repeated characters
    NSDictionary* defaults = @{@"ApplePressAndHoldEnabled":@NO};
    [[NSUserDefaults standardUserDefaults] registerDefaults:defaults];

    [[NSNotificationCenter defaultCenter]
        addObserver:gogl__glfw.ns.helper
           selector:@selector(selectedKeyboardInputSourceChanged:)
               name:NSTextInputContextKeyboardSelectionDidChangeNotification
             object:nil];

    createKeyTables();

    gogl__glfw.ns.eventSource = CGEventSourceCreate(kCGEventSourceStateHIDSystemState);
    if (!gogl__glfw.ns.eventSource)
        return GLFW_FALSE;

    CGEventSourceSetLocalEventsSuppressionInterval(gogl__glfw.ns.eventSource, 0.0);

    if (!initializeTIS())
        return GLFW_FALSE;

    gogl__glfwInitTimerNS();
    gogl__glfwInitJoysticksNS();

    gogl__glfwPollMonitorsNS();
    return GLFW_TRUE;

    } // autoreleasepool
}

void gogl__glfwPlatformTerminate(void)
{
    @autoreleasepool {

    if (gogl__glfw.ns.inputSource)
    {
        CFRelease(gogl__glfw.ns.inputSource);
        gogl__glfw.ns.inputSource = NULL;
        gogl__glfw.ns.unicodeData = nil;
    }

    if (gogl__glfw.ns.eventSource)
    {
        CFRelease(gogl__glfw.ns.eventSource);
        gogl__glfw.ns.eventSource = NULL;
    }

    if (gogl__glfw.ns.delegate)
    {
        [NSApp setDelegate:nil];
        [gogl__glfw.ns.delegate release];
        gogl__glfw.ns.delegate = nil;
    }

    if (gogl__glfw.ns.helper)
    {
        [[NSNotificationCenter defaultCenter]
            removeObserver:gogl__glfw.ns.helper
                      name:NSTextInputContextKeyboardSelectionDidChangeNotification
                    object:nil];
        [[NSNotificationCenter defaultCenter]
            removeObserver:gogl__glfw.ns.helper];
        [gogl__glfw.ns.helper release];
        gogl__glfw.ns.helper = nil;
    }

    if (gogl__glfw.ns.keyUpMonitor)
        [NSEvent removeMonitor:gogl__glfw.ns.keyUpMonitor];

    free(gogl__glfw.ns.clipboardString);

    gogl__glfwTerminateNSGL();
    gogl__glfwTerminateJoysticksNS();

    } // autoreleasepool
}

const char* gogl__glfwPlatformGetVersionString(void)
{
    return _GLFW_VERSION_NUMBER " Cocoa NSGL EGL OSMesa"
#if defined(_GLFW_BUILD_DLL)
        " dynamic"
#endif
        ;
}

