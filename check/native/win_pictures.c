// Windows: looks into pictures, and at the pages that nobody sees.
#include "../../webferatu/native/win/win.h"
#include <objbase.h>
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <tlhelp32.h>

// GDI+ has its C functions only in a header for C++.
typedef struct { UINT32 version; void *debug; BOOL no_thread, no_codecs; } Start;
int __stdcall GdiplusStartup(ULONG_PTR *token, const Start *in, void *out);
int __stdcall GdipCreateBitmapFromStream(IStream *from, void **out);
int __stdcall GdipGetImageWidth(void *image, UINT *out);
int __stdcall GdipGetImageHeight(void *image, UINT *out);
int __stdcall GdipBitmapGetPixel(void *image, INT x, INT y, DWORD *out);
int __stdcall GdipDisposeImage(void *image);

typedef struct { void *image; UINT w, h; } Png;
static Png open_png(const uint8_t *png, size_t len) {
    static ULONG_PTR token;
    Start start = { .version = 1 };
    Png p = { 0 };
    if (!token) GdiplusStartup(&token, &start, NULL);
    IStream *s = len ? SHCreateMemStream(png, (UINT)len) : NULL;
    if (!s) return p;
    if (!GdipCreateBitmapFromStream(s, &p.image)) { GdipGetImageWidth(p.image, &p.w); GdipGetImageHeight(p.image, &p.h); }
    s->lpVtbl->Release(s);
    return p;
}

// 0xRRGGBB, or 1 << 24 when there is no such pixel, and more when it is clear.
uint32_t check_pixel(const uint8_t *png, size_t len, uint32_t x, uint32_t y) {
    Png p = open_png(png, len);
    DWORD c = 1 << 24;
    if (p.image && x < p.w && y < p.h && !GdipBitmapGetPixel(p.image, (INT)x, (INT)y, &c)) c = c >> 24 == 255 ? c & 0xffffff : 1 << 25;
    if (p.image) GdipDisposeImage(p.image);
    return c;
}

static int apart(DWORD a, DWORD b) {
    int most = 0;
    for (int i = 0; i < 32; i += 8) { int d = abs((int)(a >> i & 255) - (int)(b >> i & 255)); if (d > most) most = d; }
    return most;
}

// The percentage of pixels that differ by `more` of 255 in a color.
float check_unlike(const uint8_t *a, size_t la, const uint8_t *b, size_t lb, uint32_t more) {
    Png p = open_png(a, la), q = open_png(b, lb);
    size_t n = 0; int most = 0;
    bool same = p.image && q.image && p.w == q.w && p.h == q.h;
    for (UINT y = 0; same && y < p.h; y++) for (UINT x = 0; x < p.w; x++) {
        DWORD c = 0, d = 0;
        GdipBitmapGetPixel(p.image, (INT)x, (INT)y, &c); GdipBitmapGetPixel(q.image, (INT)x, (INT)y, &d);
        int by = apart(c, d);
        n += by > (int)more; if (by > most) most = by;
    }
    fprintf(stderr, "       %u x %u and %u x %u: %zu pixels differ by more than %u of 255, the most by %d\n", p.w, p.h, q.w, q.h, n, more, most);
    float out = same ? 100.0f * (float)n / (float)(p.w * p.h) : 100;
    if (p.image) GdipDisposeImage(p.image);
    if (q.image) GdipDisposeImage(q.image);
    return out;
}

static Slot *first_unseen(void) { Slot *s = wf_slots(); while (s && !s->room) s = s->next; return s; }
uint32_t check_unseen(uint64_t h) { (void)h; uint32_t n = 0; for (Slot *s = wf_slots(); s; s = s->next) n += s->room > 0; return n; }
uint32_t check_kill_unseen(uint64_t h) {
    (void)h;
    Slot *s = first_unseen();
    return s && s->view && SUCCEEDED(CALL(s->view, VIEW_TOOLS, (void *, const wchar_t *, const wchar_t *, void *), L"Page.crash", L"{}", NULL));
}

uint32_t check_browser(void) { for (Slot *s = wf_slots(); s; s = s->next) if (!s->room) return s->process; return 0; }

static uint64_t ms(FILETIME t) { return ((uint64_t)t.dwHighDateTime << 32 | t.dwLowDateTime) / 10000; }
// Another check can run beside this one, with browsers of its own.
bool check_ours(DWORD id) {
    enum { DEEP = 4 };
    HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    for (int i = 0; i < DEEP && id && id != GetCurrentProcessId(); i++) {
        PROCESSENTRY32W e = { .dwSize = sizeof e };
        DWORD parent = 0;
        for (BOOL more = Process32FirstW(list, &e); more && !parent; more = Process32NextW(list, &e)) if (e.th32ProcessID == id) parent = e.th32ParentProcessID;
        id = parent;
    }
    CloseHandle(list);
    return id == GetCurrentProcessId();
}
uint32_t check_busy(void) {
    uint64_t all = 0;
    PROCESSENTRY32W e = { .dwSize = sizeof e };
    HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    for (BOOL more = Process32FirstW(list, &e); more; more = Process32NextW(list, &e)) {
        if (_wcsicmp(e.szExeFile, L"msedgewebview2.exe") || !check_ours(e.th32ProcessID)) continue;
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID);
        FILETIME made, ended, kernel, user;
        if (p && GetProcessTimes(p, &made, &ended, &kernel, &user)) all += ms(kernel) + ms(user);
        if (p) CloseHandle(p);
    }
    CloseHandle(list);
    return (uint32_t)all;
}

// How many windows of browser processes a person could see or click on.
static BOOL CALLBACK count_one(HWND w, LPARAM p) {
    DWORD of = 0, size = MAX_PATH;
    wchar_t name[MAX_PATH] = L"";
    RECT r, all = { GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN) };
    all.right = all.left + GetSystemMetrics(SM_CXVIRTUALSCREEN); all.bottom = all.top + GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (!IsWindowVisible(w) || !GetWindowRect(w, &r) || !IntersectRect(&r, &r, &all)) return TRUE;
    GetWindowThreadProcessId(w, &of);
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, of);
    if (h && QueryFullProcessImageNameW(h, 0, name, &size) && StrStrIW(name, L"msedgewebview2.exe") && check_ours(of)) ++*(uint32_t *)p;
    if (h) CloseHandle(h);
    return TRUE;
}
uint32_t check_on_screen(void) { uint32_t n = 0; EnumWindows(count_one, (LPARAM)&n); return n; }
