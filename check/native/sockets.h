// What `site.c` needs of POSIX, for Windows.
#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>

typedef intptr_t ssize_t;
typedef HANDLE pthread_t;
typedef struct { void *(*f)(void *); void *arg; } Starts;

static DWORD WINAPI wf_runs(void *p) { Starts s = *(Starts *)p; HeapFree(GetProcessHeap(), 0, p); s.f(s.arg); return 0; }
static int pthread_create(pthread_t *t, void *none, void *(*f)(void *), void *arg) {
    (void)none;
    Starts *s = HeapAlloc(GetProcessHeap(), 0, sizeof *s);
    if (!s) return 1;
    *s = (Starts){ f, arg };
    return !(*t = CreateThread(NULL, 0, wf_runs, s, 0, NULL));
}
static void pthread_detach(pthread_t t) { CloseHandle(t); }
static int wf_socket(int a, int b, int c) { WSADATA d; WSAStartup(MAKEWORD(2, 2), &d); return (int)socket(a, b, c); }
static int wf_close(int s) { shutdown(s, SD_SEND); return closesocket(s); }
static void wf_patient(int s) { DWORD wait = 2000; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&wait, sizeof wait); }
static void dprintf(int s, const char *how, ...) {
    static __thread char out[32768];
    va_list v;
    va_start(v, how);
    int n = vsnprintf(out, sizeof out, how, v);
    va_end(v);
    for (int i = 0, sent; i < n && (sent = send(s, out + i, n - i, 0)) > 0; i += sent) {}
}
#define socket wf_socket
#define close wf_close
#define read(s, b, n) recv(s, b, (int)(n), 0)
#define write(s, b, n) send(s, b, (int)(n), 0)
#define usleep(n) Sleep((n) / 1000)
