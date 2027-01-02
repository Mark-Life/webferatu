// Windows: what stands on the screen, real input of this computer, and a small web server.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <dwmapi.h>
#include "../../webferatu/native/win/win.h"
#include <stdio.h>
#include <stdlib.h>

extern void *blood_win_hwnd_for_host(uint64_t host);
static HWND window(uint64_t h) { return blood_win_hwnd_for_host(h); }
static float dots(uint64_t h) { return GetDpiForWindow(window(h)) / 96.0f; }
static Slot *last_slot(uint64_t h) { Slot *found = NULL; for (Slot *s = wf_slots(); s; s = s->next) if (s->window == h) found = s; return found; }

extern const wchar_t *wf_more_arguments;
uint32_t check_mac(void) {
    // A computer without a camera says no before a page can be asked. This one is made up.
    wf_more_arguments = L" --use-fake-device-for-media-stream";
    return 2;
}

void check_front(uint64_t h) {
    HWND w = window(h);
    // Windows lets only a program that has just had input come to the front.
    INPUT alt[2] = { { .type = INPUT_KEYBOARD, .ki.wVk = VK_MENU }, { .type = INPUT_KEYBOARD, .ki = { .wVk = VK_MENU, .dwFlags = KEYEVENTF_KEYUP } } };
    SendInput(2, alt, sizeof *alt);
    SetWindowPos(w, HWND_TOPMOST, 20, 20, 0, 0, SWP_NOSIZE);
    SetForegroundWindow(w);
    SetFocus(w);
}
uint32_t check_visible(uint64_t h) { return GetForegroundWindow() == window(h); }
// A page has the keys.
uint32_t check_focused(uint64_t h) {
    GUITHREADINFO i = { .cbSize = sizeof i };
    return GetGUIThreadInfo(0, &i) && i.hwndFocus && i.hwndFocus != window(h);
}
float check_where(uint64_t h, uint32_t what) {
    Slot *s = last_slot(h);
    if (!s) return -1;
    const float all[] = { s->page.x, s->page.y, s->page.w, s->page.h };
    return all[what & 3];
}

static void send_mouse(uint64_t h, float x, float y, DWORD flags, DWORD data) {
    POINT p = { (LONG)(x * dots(h)), (LONG)(y * dots(h)) };
    ClientToScreen(window(h), &p);
    INPUT i = { .type = INPUT_MOUSE, .mi = { .dx = (p.x * 65536 + 32768) / GetSystemMetrics(SM_CXSCREEN), .dy = (p.y * 65536 + 32768) / GetSystemMetrics(SM_CYSCREEN), .mouseData = data, .dwFlags = flags | MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE } };
    SendInput(1, &i, sizeof i);
}
// kind: 0 down, 1 moved, 2 up.
void check_mouse(uint64_t h, float x, float y, uint32_t kind) { send_mouse(h, x, y, kind == 0 ? MOUSEEVENTF_LEFTDOWN : kind == 2 ? MOUSEEVENTF_LEFTUP : 0, 0); }
void check_button(uint64_t h, float x, float y, uint32_t kind) { check_mouse(h, x, y, kind); }
// 120 is one notch.
void check_wheel(uint64_t h, float x, float y, int32_t right, int32_t down, uint32_t phase) {
    (void)phase;
    send_mouse(h, x, y, 0, 0);
    if (down) send_mouse(h, x, y, MOUSEEVENTF_WHEEL, (DWORD)-down);
    if (right) send_mouse(h, x, y, MOUSEEVENTF_HWHEEL, (DWORD)right);
}
// `letter` is the code of a key: a capital, or 27. `command` 1: with Control.
void check_key(uint64_t h, uint32_t letter, uint32_t code, uint32_t command) {
    (void)h; (void)code;
    INPUT all[4]; UINT n = 0;
    if (letter >= 'a' && letter <= 'z') letter -= 'a' - 'A';
    WORD scan = (WORD)MapVirtualKeyW(letter, MAPVK_VK_TO_VSC);
    if (command) all[n++] = (INPUT){ .type = INPUT_KEYBOARD, .ki.wVk = VK_CONTROL };
    all[n++] = (INPUT){ .type = INPUT_KEYBOARD, .ki = { .wVk = (WORD)letter, .wScan = scan } };
    all[n++] = (INPUT){ .type = INPUT_KEYBOARD, .ki = { .wVk = (WORD)letter, .wScan = scan, .dwFlags = KEYEVENTF_KEYUP } };
    if (command) all[n++] = (INPUT){ .type = INPUT_KEYBOARD, .ki = { .wVk = VK_CONTROL, .dwFlags = KEYEVENTF_KEYUP } };
    SendInput(n, all, sizeof *all);
}

// 0xRRGGBB rows of the screen, from the top left of the window. The caller frees them.
static uint32_t *screen(HWND w, int x, int y, int wide, int high) {
    POINT p = { x, y };
    ClientToScreen(w, &p);
    BITMAPINFO i = { .bmiHeader = { .biSize = sizeof i.bmiHeader, .biWidth = wide, .biHeight = -high, .biPlanes = 1, .biBitCount = 32 } };
    void *bits = NULL;
    uint32_t *out = malloc((size_t)wide * (size_t)high * 4);
    HDC from = GetDC(NULL), to = CreateCompatibleDC(from);
    HBITMAP b = CreateDIBSection(to, &i, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ before = SelectObject(to, b);
    BOOL good = out && b && BitBlt(to, 0, 0, wide, high, from, p.x, p.y, SRCCOPY);
    GdiFlush();
    if (good) for (int k = 0; k < wide * high; k++) out[k] = ((uint32_t *)bits)[k] & 0xffffff;
    SelectObject(to, before); DeleteObject(b); DeleteDC(to); ReleaseDC(NULL, from);
    if (!good) { free(out); return NULL; }
    return out;
}
uint32_t check_color(uint64_t h, float x, float y) {
    uint32_t *c = screen(window(h), (int)(x * dots(h)), (int)(y * dots(h)), 1, 1), out = c ? *c : 0;
    free(c);
    return out;
}

// GDI+ has its C functions only in a header for C++.
typedef struct { UINT32 version; void *debug; BOOL no_thread, no_codecs; } Start;
int __stdcall GdiplusStartup(ULONG_PTR *token, const Start *in, void *out);
int __stdcall GdipCreateBitmapFromScan0(INT w, INT h, INT stride, INT format, BYTE *bits, void **out);
int __stdcall GdipSaveImageToFile(void *image, const WCHAR *path, const CLSID *encoder, const void *options);
int __stdcall GdipDisposeImage(void *image);
uint32_t check_picture(uint64_t h, const uint8_t *path, size_t len) {
    static ULONG_PTR token;
    const CLSID png = { 0x557cf406, 0x1a04, 0x11d3, { 0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e } };
    enum { RGB32 = 0x22009 };
    RECT r; void *image = NULL;
    Start start = { .version = 1 };
    if (!token) GdiplusStartup(&token, &start, NULL);
    GetClientRect(window(h), &r);
    uint32_t *all = screen(window(h), 0, 0, r.right, r.bottom);
    wchar_t *to = wf_wide((const char *)path, len);
    bool good = all && !GdipCreateBitmapFromScan0(r.right, r.bottom, r.right * 4, RGB32, (BYTE *)all, &image) && !GdipSaveImageToFile(image, to, &png, NULL);
    if (image) GdipDisposeImage(image);
    free(to); free(all);
    return good;
}

// Looks at one column of the screen as often as it can, for a widget that is all magenta and 200 points high.
static volatile LONG looking;
static HANDLE looker;
static uint32_t pictures, beside, most, places, stands;
static uint32_t magenta(HWND w, uint32_t *top) {
    RECT r; uint32_t n = 0;
    GetClientRect(w, &r);
    uint32_t *c = screen(w, 300, 0, 1, r.bottom);
    *top = 0;
    for (int i = 0; c && i < r.bottom; i++) if (c[i] == 0xff00ff) { if (!n) *top = (uint32_t)i; n++; }
    free(c);
    return n;
}
static DWORD WINAPI look(void *arg) {
    uint32_t before = 0, top;
    while (looking) {
        uint32_t n = magenta(arg, &top), full = (uint32_t)(200 * GetDpiForWindow(arg) / 96);
        if (top != before) { places++; before = top; }
        pictures++;
        if (n < full) { beside++; if (full - n > most) most = full - n; }
        DwmFlush();
    }
    return 0;
}
uint32_t check_strips(uint64_t h, uint32_t what) {
    uint32_t top;
    switch (what) {
        case 0: looking = 0; if (looker) { WaitForSingleObject(looker, 2000); CloseHandle(looker); looker = NULL; } return 0;
        case 1: pictures = beside = most = places = 0; looking = 1; looker = CreateThread(NULL, 0, look, window(h), 0, NULL); return 1;
        case 2: return pictures;
        case 3: return beside;
        case 4: return most;
        case 5: return places;
        default: stands = magenta(window(h), &top); return stands;
    }
}

// A window of the system stops the app, so another thread looks for it and closes it.
static volatile LONG opened;
static BOOL CALLBACK close_one(HWND w, LPARAM p) {
    wchar_t kind[64] = L""; DWORD of = 0;
    GetClassNameW(w, kind, 64);
    GetWindowThreadProcessId(w, &of);
    bool ours = !wcscmp(kind, L"#32770") && of == GetCurrentProcessId();
    if (IsWindowVisible(w) && (ours || !wcscmp(kind, L"Credential Dialog Xaml Host"))) { InterlockedIncrement(&opened); PostMessageW(w, WM_CLOSE, 0, 0); }
    return TRUE;
}
static DWORD WINAPI close_all(void *arg) { for (;;) { EnumWindows(close_one, 0); Sleep(300); } }
uint32_t check_windows(void) {
    static HANDLE closer;
    if (!closer) closer = CreateThread(NULL, 0, close_all, NULL, 0, NULL);
    return (uint32_t)InterlockedExchange(&opened, 0);
}
void check_ticks(uint64_t h) { for (int i = 0; i < 2; i++) SendMessageW(window(h), WM_TIMER, WATCH, 0); }

uint32_t check_kill(uint64_t h) {
    // A panel stands first, as on macOS.
    Slot *s = last_slot(h);
    for (Slot *p = wf_slots(); p; p = p->next) if (p->window == h && p->panel) { s = p; break; }
    return s && s->view && SUCCEEDED(CALL(s->view, VIEW_TOOLS, (void *, const wchar_t *, const wchar_t *, void *), L"Page.crash", L"{}", NULL));
}

// A web server on 127.0.0.1 that writes down who came.
static char seen[1 << 16];
static SRWLOCK lock = SRWLOCK_INIT;
static void note(const char *path) {
    AcquireSRWLockExclusive(&lock);
    if (strlen(seen) + strlen(path) + 2 < sizeof seen) { strcat(seen, path); strcat(seen, " "); }
    ReleaseSRWLockExclusive(&lock);
}
static DWORD WINAPI answer(void *arg) {
    SOCKET c = (SOCKET)arg; char b[8192], out[1024]; int n = 0, got; DWORD wait = 2000;
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, (const char *)&wait, sizeof wait);
    while (n < (int)sizeof b - 1 && (got = recv(c, b + n, (int)sizeof b - 1 - n, 0)) > 0) { n += got; b[n] = 0; if (strstr(b, "\r\n\r\n")) break; }
    // Chromium opens connections ahead. They reach nothing outside by themselves, but are told.
    char path[512] = "(nothing-sent)";
    if (n) { b[n] = 0; sscanf(b, "%*s %511s", path); }
    note(path);
    const char *type = strstr(path, "frame") ? "text/html" : strstr(path, "js") ? "text/javascript" : strstr(path, "css") ? "text/css" : strstr(path, "svg") ? "image/svg+xml" : "text/plain";
    const char *body = strstr(path, "file-frame") ? "<input type=file style='position:fixed;inset:0;width:100%;height:100%'>" : strstr(path, "frame") ? "<script>parent.postMessage('frame runs','*')</script>"
        : strstr(path, "step") ? "step()" : strstr(path, "js-worker") ? "fetch('/wait=1').then(()=>postMessage(1))" : strstr(path, "svg") ? "<svg xmlns='http://www.w3.org/2000/svg' width='600' height='100'><rect width='600' height='100' fill='#0f0'/></svg>" : "";
    const char *wait_for = strstr(path, "wait=");
    if (wait_for) Sleep((DWORD)(atof(wait_for + 5) * 1000));
    if (strstr(path, "slow")) Sleep(1000);
    if (strstr(path, "later")) Sleep(3000);
    if (strstr(path, "never")) Sleep(60000);
    if (n) {
        int size = snprintf(out, sizeof out, "HTTP/1.1 %s\r\nContent-Type: %s\r\nAccess-Control-Allow-Origin: *\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s", strstr(path, "gone") ? "404 Not Found" : "200 OK", type, strlen(body), body);
        send(c, out, size, 0);
    }
    shutdown(c, SD_SEND);
    closesocket(c);
    return 0;
}
static DWORD WINAPI serve(void *arg) { for (;;) { SOCKET c = accept((SOCKET)arg, NULL, NULL); if (c != INVALID_SOCKET) CloseHandle(CreateThread(NULL, 0, answer, (void *)c, 0, NULL)); } }
static DWORD WINAPI hear(void *arg) { char b[2048]; for (;;) if (recv((SOCKET)arg, b, sizeof b, 0) > 0) note("(udp)"); }
// The port, for TCP and UDP. The one that is free for TCP can be taken for UDP: then another one.
static uint32_t listen_once(void) {
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) }; int l = sizeof a;
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0), u = socket(AF_INET, SOCK_DGRAM, 0);
    if (bind(s, (void *)&a, sizeof a) || getsockname(s, (void *)&a, &l) || listen(s, 64) || bind(u, (void *)&a, sizeof a)) { closesocket(s); closesocket(u); return 0; }
    CreateThread(NULL, 0, serve, (void *)s, 0, NULL); CreateThread(NULL, 0, hear, (void *)u, 0, NULL);
    return ntohs(a.sin_port);
}
uint32_t check_listen(void) {
    WSADATA d; uint32_t port = 0;
    WSAStartup(MAKEWORD(2, 2), &d);
    for (int i = 0; i < 50 && !port; i++) port = listen_once();
    return port;
}
uint32_t check_hits(uint8_t *out, size_t len) {
    AcquireSRWLockExclusive(&lock);
    size_t n = strlen(seen) < len ? strlen(seen) : len;
    memcpy(out, seen, n); seen[0] = 0;
    ReleaseSRWLockExclusive(&lock);
    return (uint32_t)n;
}
