// A screen that is not there: GTK does not start without one, and a server has none. So this speaks as much of Wayland as GTK asks before its first window.
// Pages for pictures are drawn into memory and never open a window, so no more is ever asked.
#define _GNU_SOURCE
#include "helper.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

enum { DISPLAY = 1, WIDE = 1920, HIGH = 1080 };
typedef struct { uint32_t words[64]; int count; } Event;

static void put_text(Event *e, const char *s) {
    uint32_t size = (uint32_t)strlen(s) + 1;
    e->words[e->count++] = size;
    memcpy(e->words + e->count, s, size);
    e->count += (int)(size + 3) / 4;
}

static void tell(int fd, uint32_t object, uint32_t what, Event e) {
    uint32_t all[66] = { object, (uint32_t)(e.count * 4 + 8) << 16 | what };
    memcpy(all + 2, e.words, (size_t)e.count * 4);
    send(fd, all, (size_t)e.count * 4 + 8, MSG_NOSIGNAL);
}

static const struct { const char *name; uint32_t version; } HAS[] = { { "wl_compositor", 4 }, { "wl_subcompositor", 1 }, { "wl_shm", 1 }, { "wl_output", 2 }, { "wl_data_device_manager", 3 }, { "wl_seat", 5 }, { "xdg_wm_base", 2 } };
enum { SHM = 2, OUTPUT = 3, SEAT = 5, COUNT = 7 };

static void bound(int fd, uint32_t name, uint32_t id) {
    if (name == SHM) for (uint32_t format = 0; format < 2; format++) tell(fd, id, 0, (Event){ { format }, 1 });
    if (name == SEAT) tell(fd, id, 0, (Event){ { 0 }, 1 });
    if (name != OUTPUT) return;
    Event about = { { 0, 0, 508, 286, 0 }, 5 };
    put_text(&about, "none"); put_text(&about, "none");
    about.words[about.count++] = 0;
    tell(fd, id, 0, about);
    tell(fd, id, 1, (Event){ { 3, WIDE, HIGH, 60000 }, 4 });
    tell(fd, id, 3, (Event){ { 1 }, 1 });
    tell(fd, id, 2, (Event){ 0 });
}

static void asked(int fd, uint32_t *registry, uint32_t object, uint32_t what, const uint32_t *w, uint32_t count) {
    enum { SYNC, GET_REGISTRY };
    if (object == DISPLAY && what == SYNC && count) {
        tell(fd, w[0], 0, (Event){ { 1 }, 1 });
        tell(fd, DISPLAY, 1, (Event){ { w[0] }, 1 });
    } else if (object == DISPLAY && what == GET_REGISTRY && count) {
        *registry = w[0];
        for (uint32_t i = 0; i < COUNT; i++) { Event e = { { i }, 1 }; put_text(&e, HAS[i].name); e.words[e.count++] = HAS[i].version; tell(fd, *registry, 0, e); }
    } else if (object == *registry && count > 3) bound(fd, w[0], w[count - 1]);
}

static void *serve(void *arg) {
    int fd = (int)(intptr_t)arg;
    static _Alignas(4) uint8_t b[1 << 17];
    size_t have = 0;
    uint32_t registry = 0;
    for (;;) {
        union { char room[CMSG_SPACE(28 * sizeof(int))]; struct cmsghdr align; } box;
        struct iovec part = { b + have, sizeof b - have };
        struct msghdr m = { .msg_iov = &part, .msg_iovlen = 1, .msg_control = box.room, .msg_controllen = sizeof box.room };
        ssize_t n = recvmsg(fd, &m, MSG_CMSG_CLOEXEC);
        if (n <= 0) { close(fd); return NULL; }
        for (struct cmsghdr *c = CMSG_FIRSTHDR(&m); c; c = CMSG_NXTHDR(&m, c))
            for (size_t i = 0; i < (c->cmsg_len - CMSG_LEN(0)) / sizeof(int); i++) { int f; memcpy(&f, CMSG_DATA(c) + i * sizeof f, sizeof f); close(f); }
        have += (size_t)n;
        size_t at = 0;
        while (have - at >= 8) {
            uint32_t head[2];
            memcpy(head, b + at, 8);
            uint32_t size = head[1] >> 16;
            if (size < 8 || have - at < size) break;
            asked(fd, &registry, head[0], head[1] & 0xffff, (const uint32_t *)(b + at + 8), size / 4 - 2);
            at += size;
        }
        memmove(b, b + at, have - at);
        have -= at;
    }
}

bool wf_no_screen(void) {
    int ends[2];
    pthread_t t;
    char number[16];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends)) return false;
    snprintf(number, sizeof number, "%d", ends[0]);
    setenv("WAYLAND_SOCKET", number, 1);
    setenv("GDK_BACKEND", "wayland", 1);
    // Without this folder GTK asks no Wayland at all. Cron and a closed room have none, so it is what GLib takes then.
    setenv("XDG_RUNTIME_DIR", g_get_user_runtime_dir(), 0);
    unsetenv("DISPLAY");
    unsetenv("WAYLAND_DISPLAY");
    // The sizes of a desktop are not those of a picture.
    unsetenv("GDK_SCALE");
    unsetenv("GDK_DPI_SCALE");
    return !pthread_create(&t, NULL, serve, (void *)(intptr_t)ends[1]) && !pthread_detach(t);
}
