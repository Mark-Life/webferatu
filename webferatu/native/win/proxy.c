// Windows is set to look for the proxy of a company by itself, and Chromium does so again for each private profile, so for each page. Until that ends nothing of the page loads: with 12 pages at once it took up to 26 seconds.
// So we look once. If there is none, the browser starts without it. If there is one, or the person has set one, Chromium does it as always.
#include "win.h"
#include <winsock2.h>
#include <iphlpapi.h>
#include <winhttp.h>
#include <stdlib.h>

enum { LOOKS_NOW, AS_ALWAYS, NONE };
typedef struct { volatile LONG found; } Look;
static Look *look;
static ULONGLONG since;
static UINT_PTR timer;
static void (*after)(void);

static LONG find(void) {
    WINHTTP_CURRENT_USER_IE_PROXY_CONFIG set = { 0 };
    LONG found = AS_ALWAYS;
    if (!WinHttpGetIEProxyConfigForCurrentUser(&set)) return found;
    if (set.fAutoDetect && !set.lpszAutoConfigUrl && !set.lpszProxy) {
        wchar_t *address = NULL;
        if (!WinHttpDetectAutoProxyConfigUrl(WINHTTP_AUTO_DETECT_TYPE_DHCP | WINHTTP_AUTO_DETECT_TYPE_DNS_A, &address) && GetLastError() == ERROR_WINHTTP_AUTODETECTION_FAILED) found = NONE;
        GlobalFree(address);
    }
    GlobalFree(set.lpszAutoConfigUrl); GlobalFree(set.lpszProxy); GlobalFree(set.lpszProxyBypass);
    return found;
}

static DWORD WINAPI look_for(void *x) { InterlockedExchange(&((Look *)x)->found, find()); return 0; }

// Another network can have a proxy.
bool wf_network_changed(void) {
    static OVERLAPPED told;
    HANDLE h;
    bool changed = told.hEvent && WaitForSingleObject(told.hEvent, 0) == WAIT_OBJECT_0;
    if (!told.hEvent) told.hEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
    else if (!changed) return false;
    NotifyAddrChange(&h, &told);
    // Who still looks writes into the old one, which stays.
    if (changed) look = NULL;
    return changed;
}

// A search that takes longer is not waited for. It counts for the next browser.
static bool over(void) { enum { PATIENCE = 3000 }; return !look || look->found != LOOKS_NOW || GetTickCount64() - since >= PATIENCE; }

static void CALLBACK tick(HWND hwnd, UINT m, UINT_PTR id, DWORD t) {
    (void)hwnd; (void)m; (void)id; (void)t;
    if (!over()) return;
    KillTimer(NULL, timer);
    timer = 0;
    after();
}

bool wf_proxy_known(void (*then)(void)) {
    if (!look) {
        look = calloc(1, sizeof *look);
        since = GetTickCount64();
        HANDLE t = look ? CreateThread(NULL, 0, look_for, look, 0, NULL) : NULL;
        if (t) CloseHandle(t); else if (look) look->found = AS_ALWAYS;
    }
    if (over()) return true;
    after = then;
    if (!timer) timer = SetTimer(NULL, 0, 15, tick);
    return !timer;
}

bool wf_no_proxy(void) { return look && look->found == NONE; }
