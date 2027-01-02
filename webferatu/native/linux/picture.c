// Pictures of pages for a model. The helper takes them: see shot.c.
#define _GNU_SOURCE
#include "app.h"
#include <math.h>
#include <poll.h>

void webferatu_picture(uint64_t window, uint32_t n, float within, const uint8_t *color, size_t len) {
    Slot *s = wf_slots();
    while (s && (s->window != window || s->n != n)) s = s->next;
    if (s) wf_send_text(s, (Head){ 0, SHOOT, len, within, lround(s->page.h * s->scale), 0, 0 }, color);
}

// For a program without a window of `ui`.
void webferatu_wait(double seconds) {
    enum { MOST = 64 };
    struct pollfd all[MOST];
    nfds_t n = 0;
    for (Window *w = wf_windows(); w && n < MOST; w = w->next) all[n++] = (struct pollfd){ w->wire.fd, (short)(POLLIN | (w->wire.out_len ? POLLOUT : 0)), 0 };
    poll(all, n, (int)(seconds * 1000));
    wf_pump_pictures();
}
