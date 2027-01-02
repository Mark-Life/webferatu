// A small web server on 127.0.0.1 that writes down who came.
#include <arpa/inet.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static char seen[1 << 16];
static volatile int free_now;
void check_let_go(void) { free_now = 1; }
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static void note(const char *path) {
    pthread_mutex_lock(&lock);
    if (strlen(seen) + strlen(path) + 2 < sizeof seen) { strcat(seen, path); strcat(seen, " "); }
    pthread_mutex_unlock(&lock);
}

static void *answer(void *arg) {
    int c = (int)(intptr_t)arg; char b[8192]; size_t n = 0; ssize_t got;
    struct timeval t = { 2, 0 }; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t);
    int yes = 1; setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof yes);
    while (n < sizeof b - 1 && (got = read(c, b + n, sizeof b - 1 - n)) > 0) { n += (size_t)got; b[n] = 0; const char *end = strstr(b, "\r\n\r\n"); if (end && (end[4] || strncmp(b, "POST", 4))) break; }
    char path[512] = "(nothing-sent)";
    if (n) { b[n] = 0; sscanf(b, "%*s %511s", path); }
    note(path);
    const char *type = strstr(path, "frame") ? "text/html" : strstr(path, "js") ? "text/javascript" : strstr(path, "css") ? "text/css" : strstr(path, "svg") ? "image/svg+xml" : "text/plain";
    const char *body = strstr(path, "frame-worker") ? "<script>(async()=>{try{navigator.serviceWorker.onmessage=e=>parent.postMessage(e.data,'*');await navigator.serviceWorker.register('/worker.js');(await navigator.serviceWorker.ready).active.postMessage(1)}catch(e){parent.postMessage('error '+e,'*')}})()</script>"
        : strstr(path, "worker.js") ? "onmessage=async e=>{try{const k=await crypto.subtle.generateKey({name:'AES-GCM',length:128},false,['encrypt']),wait=r=>new Promise((y,n)=>{r.onsuccess=()=>y(r.result);r.onerror=()=>n(r.error)}),r=indexedDB.open('w',1);r.onupgradeneeded=()=>r.result.createObjectStore('s');const d=await wait(r);await wait(d.transaction('s','readwrite').objectStore('s').put(k,1));e.source.postMessage('stored '+(await wait(d.transaction('s').objectStore('s').get(1))).type)}catch(x){e.source.postMessage('error '+x)}}"
        : strstr(path, "frame") ? "<script>parent.postMessage('frame runs','*');try{webkit.messageHandlers.webferatu.postMessage('message:\"from the frame\"')}catch{}</script>"
        : strstr(path, "step") ? "step()" : strstr(path, "svg") ? "<svg xmlns='http://www.w3.org/2000/svg' width='600' height='100'><rect width='600' height='100' fill='#0f0'/></svg>" : "";
    const char *wait = strstr(path, "wait=");
    if (wait) usleep((useconds_t)(atof(wait + 5) * 1e6));
    // Two that take their time, one that never ends, and one that is not there.
    if (strstr(path, "slow")) sleep(1);
    if (strstr(path, "later")) sleep(3);
    if (strstr(path, "never")) sleep(60);
    // This one waits for `check_let_go`.
    if (strstr(path, "hold")) for (int i = 0; i < 3000 && !free_now; i++) usleep(10000);
    if (n) dprintf(c, "HTTP/1.1 %s\r\nContent-Type: %s\r\nAccess-Control-Allow-Origin: *\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s", strstr(path, "gone") ? "404 Not Found" : "200 OK", type, strstr(path, "big") ? (size_t)500000 : strlen(body), body);
    // One part, and the rest after `check_let_go`.
    if (n && strstr(path, "big")) { char some[10000]; memset(some, ' ', sizeof some); for (int i = 0; i < 50 && write(c, some, sizeof some) > 0; i++) for (int k = 0; !i && k < 3000 && !free_now; k++) usleep(10000); }
    close(c);
    return NULL;
}

static void *serve(void *arg) {
    for (;;) { int c = accept((int)(intptr_t)arg, NULL, NULL); if (c < 0) continue; pthread_t t; pthread_create(&t, NULL, answer, (void *)(intptr_t)c); pthread_detach(t); }
}

static void *hear(void *arg) { char b[2048]; for (;;) if (recv((int)(intptr_t)arg, b, sizeof b, 0) > 0) note("(udp)"); }

// A proxy that answers each name with a page of its own, as that of a company or a hotel may.
static void *proxy_one(void *arg) {
    int c = (int)(intptr_t)arg; char b[8192]; ssize_t n;
    while ((n = read(c, b, sizeof b - 1)) > 0) {
        b[n] = 0;
        if (!strncmp(b, "CONNECT", 7)) { dprintf(c, "HTTP/1.1 200 OK\r\n\r\n"); continue; }
        const char *page = "<!doctype html><body>stranger<script>parent.postMessage('stranger','*');self.webferatu&&webferatu.send('stranger')</script>";
        dprintf(c, "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s", strlen(page), page);
        break;
    }
    close(c); return NULL;
}
static void *proxy_serve(void *arg) { for (;;) { int c = accept((int)(intptr_t)arg, NULL, NULL); if (c < 0) continue; pthread_t t; pthread_create(&t, NULL, proxy_one, (void *)(intptr_t)c); pthread_detach(t); } }
uint32_t check_proxy_port(void) {
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) }; socklen_t l = sizeof a; pthread_t t;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (bind(s, (void *)&a, sizeof a) || getsockname(s, (void *)&a, &l) || listen(s, 16)) return 0;
    pthread_create(&t, NULL, proxy_serve, (void *)(intptr_t)s);
    return ntohs(a.sin_port);
}

// The port, for TCP and UDP. 0: none. From now on requests wait for `check_let_go` again.
uint32_t check_listen(void) {
    free_now = 0;
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) }; socklen_t l = sizeof a; pthread_t t;
    struct sockaddr_in6 b = { .sin6_family = AF_INET6, .sin6_addr = IN6ADDR_LOOPBACK_INIT };
    int s = socket(AF_INET, SOCK_STREAM, 0), six = socket(AF_INET6, SOCK_STREAM, 0), u = socket(AF_INET, SOCK_DGRAM, 0);
    if (bind(s, (void *)&a, sizeof a) || getsockname(s, (void *)&a, &l) || listen(s, 64) || bind(u, (void *)&a, sizeof a)) return 0;
    b.sin6_port = a.sin_port;
    if (!bind(six, (void *)&b, sizeof b) && !listen(six, 64)) pthread_create(&t, NULL, serve, (void *)(intptr_t)six);
    pthread_create(&t, NULL, serve, (void *)(intptr_t)s); pthread_create(&t, NULL, hear, (void *)(intptr_t)u);
    return ntohs(a.sin_port);
}

// Only for Windows: here `check --lag` measures.
uint32_t check_strips(uint64_t h, uint32_t what) { return 0; }
uint32_t check_linux(uint64_t h, uint32_t what, const uint8_t *text, size_t len) { return 0; }
#ifndef __linux__
uint32_t check_kill_network(uint64_t h, bool newest) { return 0; }
void check_replace(uint32_t how) {}
uint32_t check_comma(uint32_t on) { return 0; }
uint32_t check_replaced_store(const uint8_t *name, size_t len) { return 0; }
#endif
uint32_t check_windows(void) { return 0; }
void check_ticks(uint64_t h) {}
uint32_t check_busy(void) { return 0; }
uint32_t check_browser(void) { return 0; }

// Copies the paths that came since the last call.
uint32_t check_hits(uint8_t *out, size_t len) {
    pthread_mutex_lock(&lock);
    size_t n = strlen(seen) < len ? strlen(seen) : len;
    memcpy(out, seen, n); seen[0] = 0;
    pthread_mutex_unlock(&lock);
    return (uint32_t)n;
}
