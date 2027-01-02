#define _GNU_SOURCE
#include "wire.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static bool room(uint8_t **at, size_t *have, size_t want) {
    if (want <= *have) return true;
    size_t more = *have ? *have : 65536;
    while (more < want) more *= 2;
    uint8_t *all = realloc(*at, more);
    if (!all) return false;
    *at = all; *have = more;
    return true;
}

void wf_send(Wire *w, Head h, const void *text, int fd) {
    if (w->over) { if (fd >= 0) close(fd); return; }
    // One file at a time: the one before must be on its way.
    if (fd >= 0 && w->give >= 0) wf_flush(w);
    if (!text) h.len = 0;
    if (!room(&w->out, &w->out_room, w->out_len + sizeof h + h.len) || (fd >= 0 && w->give >= 0)) { w->over = true; if (fd >= 0) close(fd); return; }
    if (fd >= 0) { w->give = fd; w->give_at = w->out_len; }
    memcpy(w->out + w->out_len, &h, sizeof h);
    if (h.len) memcpy(w->out + w->out_len + sizeof h, text, h.len);
    w->out_len += sizeof h + h.len;
}

// A file goes with the first byte of its message. True when all is out.
bool wf_flush(Wire *w) {
    size_t at = 0;
    while (at < w->out_len && !w->over) {
        bool gives = w->give >= 0 && w->give_at == at;
        size_t until = w->give >= 0 && w->give_at > at ? w->give_at : w->out_len;
        struct iovec part = { w->out + at, until - at };
        union { char room[CMSG_SPACE(sizeof(int))]; struct cmsghdr align; } box = { 0 };
        struct msghdr m = { .msg_iov = &part, .msg_iovlen = 1 };
        if (gives) {
            m.msg_control = box.room; m.msg_controllen = sizeof box.room;
            struct cmsghdr *c = CMSG_FIRSTHDR(&m);
            *c = (struct cmsghdr){ .cmsg_len = CMSG_LEN(sizeof(int)), .cmsg_level = SOL_SOCKET, .cmsg_type = SCM_RIGHTS };
            memcpy(CMSG_DATA(c), &w->give, sizeof(int));
        }
        ssize_t n = sendmsg(w->fd, &m, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) { if (errno != EAGAIN && errno != EWOULDBLOCK) w->over = true; break; }
        if (gives) { close(w->give); w->give = -1; }
        at += (size_t)n;
    }
    memmove(w->out, w->out + at, w->out_len - at);
    w->out_len -= at;
    if (w->give >= 0) w->give_at -= at;
    return !w->out_len;
}

void wf_receive(Wire *w, size_t most) {
    for (size_t got = 0; got < most && !w->over;) {
        if (!room(&w->in, &w->in_room, w->in_len + 65536)) { w->over = true; return; }
        struct iovec part = { w->in + w->in_len, w->in_room - w->in_len };
        union { char room[CMSG_SPACE(8 * sizeof(int))]; struct cmsghdr align; } box;
        struct msghdr m = { .msg_iov = &part, .msg_iovlen = 1, .msg_control = box.room, .msg_controllen = sizeof box.room };
        ssize_t n = recvmsg(w->fd, &m, MSG_DONTWAIT | MSG_CMSG_CLOEXEC);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return;
        if (n <= 0) { w->over = true; return; }
        for (struct cmsghdr *c = CMSG_FIRSTHDR(&m); c; c = CMSG_NXTHDR(&m, c)) {
            if (c->cmsg_level != SOL_SOCKET || c->cmsg_type != SCM_RIGHTS) continue;
            for (size_t i = 0; i < (c->cmsg_len - CMSG_LEN(0)) / sizeof(int); i++) {
                int fd; memcpy(&fd, CMSG_DATA(c) + i * sizeof fd, sizeof fd);
                if (w->fd_count < 16) w->fds[w->fd_count++] = fd; else close(fd);
            }
        }
        w->in_len += (size_t)n; got += (size_t)n;
    }
}

bool wf_first(Wire *w, Head *h, const char **text, size_t *at) {
    if (w->in_len - *at < sizeof *h) return false;
    memcpy(h, w->in + *at, sizeof *h);
    if (w->in_len - *at - sizeof *h < h->len) { if (!room(&w->in, &w->in_room, w->in_len + h->len)) w->over = true; return false; }
    *text = (const char *)w->in + *at + sizeof *h;
    *at += sizeof *h + h->len;
    return true;
}

void wf_done(Wire *w, size_t at) { memmove(w->in, w->in + at, w->in_len - at); w->in_len -= at; }

int wf_take_fd(Wire *w) {
    if (!w->fd_count) return -1;
    int fd = w->fds[0];
    memmove(w->fds, w->fds + 1, (size_t)--w->fd_count * sizeof fd);
    return fd;
}
