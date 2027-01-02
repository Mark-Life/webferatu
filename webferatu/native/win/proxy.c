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

// What a person or a program has set in Windows. No search.
static bool has_set(bool *searches) {
    WINHTTP_CURRENT_USER_IE_PROXY_CONFIG set = { 0 };
    if (!WinHttpGetIEProxyConfigForCurrentUser(&set)) return true;
    bool some = set.lpszAutoConfigUrl || set.lpszProxy;
    *searches = set.fAutoDetect;
    GlobalFree(set.lpszAutoConfigUrl); GlobalFree(set.lpszProxy); GlobalFree(set.lpszProxyBypass);
    return some;
}

static LONG find(void) {
    bool searches = false;
    wchar_t *address = NULL;
    if (has_set(&searches) || !searches) return AS_ALWAYS;
    bool none = !WinHttpDetectAutoProxyConfigUrl(WINHTTP_AUTO_DETECT_TYPE_DHCP | WINHTTP_AUTO_DETECT_TYPE_DNS_A, &address) && GetLastError() == ERROR_WINHTTP_AUTODETECTION_FAILED;
    GlobalFree(address);
    return none ? NONE : AS_ALWAYS;
}

static DWORD WINAPI look_for(void *x) { InterlockedExchange(&((Look *)x)->found, find()); return 0; }

static bool other_network(void) {
    static OVERLAPPED told;
    HANDLE h;
    bool first = !told.hEvent;
    if (first) told.hEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
    else if (WaitForSingleObject(told.hEvent, 0) != WAIT_OBJECT_0) return false;
    NotifyAddrChange(&h, &told);
    return !first;
}

uint32_t wf_proxy_turn(void) {
    static uint32_t turn;
    bool searches;
    // A browser that was started without a proxy never looks at the settings again.
    if (other_network() || (wf_no_proxy() && has_set(&searches))) {
        // Who still looks writes into the old one, which stays.
        look = NULL;
        turn++;
    }
    return turn;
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
