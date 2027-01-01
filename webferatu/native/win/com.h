// WebView2 and DirectComposition from C. Only the methods that we call, by their place in the table of each interface.
// The places and identifiers are those of WebView2.h 1.0.4443.33 and dcomp.h: see licenses/WebView2-BSD.txt. They never change, a new method gets a new interface.
#pragma once
#include <windows.h>
#include <stdint.h>

// `CALL(object, place, (void *, TYPES), values)`
#define CALL(o, place, types, ...) ((HRESULT (STDMETHODCALLTYPE *) types)((*(void ***)(o))[place]))((o)__VA_OPT__(, ) __VA_ARGS__)
#define QUERY(o, iid, out) CALL(o, 0, (void *, const IID *, void **), iid, (void **)(out))
#define RELEASE(o) do { if (o) { CALL(o, 2, (void *)); (o) = NULL; } } while (0)

enum { ENV_MAKE_RESPONSE = 4, ENV_CONTROLLER_OPTIONS = 20, ENV_MAKE_COMPOSITION = 22 };
enum { OPTIONS_PROFILE = 4, OPTIONS_PRIVATE = 6 };
enum {
    CONTROLLER_VISIBLE = 4, CONTROLLER_BOUNDS = 6, CONTROLLER_FOCUS = 12, CONTROLLER_ON_FOCUS_OUT = 13, CONTROLLER_ON_FOCUS = 15, CONTROLLER_ON_KEY = 19,
    CONTROLLER_MOVED = 23, CONTROLLER_CLOSE = 24, CONTROLLER_VIEW = 25, CONTROLLER_BACKGROUND = 27, CONTROLLER_SCALE = 29, CONTROLLER_OWN_SCALE = 31,
};
enum { COMPOSITION_TARGET = 4, COMPOSITION_MOUSE = 5, COMPOSITION_CURSOR = 7, COMPOSITION_ON_CURSOR = 9 };
enum {
    VIEW_SETTINGS = 3, VIEW_NAVIGATE = 5, VIEW_ON_NAVIGATION = 7, VIEW_ON_FRAME = 17, VIEW_ON_PERMISSION = 23, VIEW_ON_FAILED = 25, VIEW_ADD_SCRIPT = 27,
    VIEW_ON_MESSAGE = 34, VIEW_TOOLS = 36, VIEW_TOOLS_EVENT = 42, VIEW_ON_WINDOW = 44, VIEW_ON_REQUEST = 55, VIEW_ON_DOWNLOAD = 75, VIEW_TOOLS_IN = 99, VIEW_PROFILE = 105, VIEW_FILTER = 123,
};
enum { SETTINGS_DIALOGS = 8, SETTINGS_STATUS = 10, SETTINGS_TOOLS = 12, SETTINGS_MENUS = 14, SETTINGS_HOST_OBJECTS = 16, SETTINGS_ZOOM = 18, SETTINGS_BROWSER_KEYS = 24, SETTINGS_PASSWORDS = 26, SETTINGS_FILL_IN = 28, SETTINGS_PINCH = 30, SETTINGS_SWIPE = 32 };
enum { TOOLS_ON = 3, TOOLS_JSON = 3 };
enum { PROFILE_DELETE = 24 };
enum { NAVIGATION_ADDRESS = 3, NAVIGATION_BY_PERSON = 4, NAVIGATION_CANCEL = 8 };
enum { WINDOW_ADDRESS = 3, WINDOW_HANDLED = 6, WINDOW_BY_PERSON = 8 };
enum { MESSAGE_TEXT = 5, PERMISSION_STATE = 7, FAILED_KIND = 3, DOWNLOAD_CANCEL = 5, DOWNLOAD_HANDLED = 9 };
enum { REQUEST_REQUEST = 3, REQUEST_RESPONSE = 5, REQUEST_CONTEXT = 7, REQUEST_ADDRESS = 3 };
enum { KEY_KIND = 3, KEY_CODE = 4, KEY_LPARAM = 5, KEY_HANDLED = 8, FOCUS_HANDLED = 5 };

enum { DEVICE_COMMIT = 3, DEVICE_TARGET = 6, DEVICE_VISUAL = 7, DEVICE_CLIP = 24, TARGET_ROOT = 3 };
enum { VISUAL_X = 4, VISUAL_Y = 6, VISUAL_CLIP = 13, VISUAL_ADD = 16, VISUAL_REMOVE = 17 };
// Left, top, right, bottom, then across and down for each of the four corners.
enum { CLIP_SIDES = 4, CLIP_CORNERS = 12 };

typedef struct { BYTE a, r, g, b; } Color;

extern const IID WF_ENVIRONMENT_10, WF_CONTROLLER_3, WF_VIEW_22, WF_SETTINGS_6, WF_PROFILE_8, WF_DCOMP_DEVICE;
