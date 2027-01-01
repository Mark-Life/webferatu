// What this system cannot do yet: each says so, or its `open` has said it before.
#include "win.h"

// The end of a picture that was never possible: `.Stopped { why: .NotSupported }`.
enum { NOT_HERE = 6 };
void webferatu_picture(uint64_t window, uint32_t n, float within, const uint8_t *color, size_t len) {
    (void)within; (void)color; (void)len;
    Slot *s = wf_find(window, n);
    if (s) wf_note(s, PICTURE, 0, 0, NOT_HERE, 0, NULL);
}
void webferatu_stay(uint64_t window, uint32_t n) { (void)window; (void)n; }
void webferatu_unselect(uint64_t window, uint32_t n) { (void)window; (void)n; }
void webferatu_wait(double seconds) { (void)seconds; }
void webferatu_waits(uint64_t window, uint32_t on) { (void)window; (void)on; }

// No panels: `webferatu_browse` answers 0, "not supported".
uint32_t webferatu_browse(uint64_t window, uint32_t n, const uint8_t *store, size_t store_len, const uint8_t *browser, size_t browser_len, const uint8_t *address, size_t len) { return 0; }
void webferatu_go(uint64_t window, uint32_t n, uint32_t how, const uint8_t *address, size_t len) {}
void webferatu_forget(const uint8_t *store, size_t len) {}
void webferatu_see(uint64_t window, uint32_t n, uint32_t ticket) {}
void webferatu_pick(uint64_t window, uint32_t n, uint32_t on) {}
void webferatu_reply(uint64_t window, uint32_t n, uint32_t question, uint32_t how, const uint8_t *text, size_t len) {}
void webferatu_act(uint64_t window, uint32_t n, uint32_t ticket, uint32_t read, uint32_t asks, uint32_t kind, float x, float y, float a, float b, const uint8_t *text, size_t len) {}
void webferatu_allow(uint64_t window, uint32_t n, uint32_t ticket, uint32_t yes) {}
void webferatu_hands(uint64_t window, uint32_t n, uint32_t how) {}
void webferatu_stop_file(uint64_t window, uint32_t n, uint32_t question) {}
