// Systems without an engine: `webferatu_open` answers 0, "not supported".
#include <stddef.h>
#include <stdint.h>

typedef struct { float x, y, w, h; } Rect;
typedef struct { uint32_t n, kind; uint64_t len; double a, b, c, d; } Head;

uint32_t webferatu_open(uint64_t window, uint32_t n, const uint8_t *page, size_t len, uint32_t network, uint32_t localhost, uint32_t dark, float room, float scale) { return 0; }
void webferatu_picture(uint64_t window, uint32_t n, float within, const uint8_t *color, size_t len) {}
void webferatu_wait(double seconds) {}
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
void webferatu_close(uint64_t window, uint32_t n) {}
void webferatu_drop(uint64_t window, uint32_t n, const uint8_t *color, size_t len) {}
void webferatu_stay(uint64_t window, uint32_t n) {}
void webferatu_unselect(uint64_t window, uint32_t n) {}
void webferatu_style(uint64_t window, uint32_t n, const uint8_t *css, size_t len, uint32_t dark) {}
void webferatu_tell(uint64_t window, uint32_t n, const uint8_t *json, size_t len) {}
void webferatu_run(uint64_t window, uint32_t n, const uint8_t *script, size_t len, uint32_t ticket) {}
void webferatu_place(uint64_t window, uint32_t n, const Rect *page, const Rect *shown, float radius, float zoom, float view) {}
void webferatu_hide(uint64_t window, uint32_t n) {}
void webferatu_covers(uint64_t window, const Rect *areas, size_t count) {}
void webferatu_ground(uint64_t window, uint32_t n, int64_t color) {}
void webferatu_unfocus(uint64_t window) {}
void webferatu_settle(uint64_t window, uint32_t near, float again) {}
void webferatu_waits(uint64_t window, uint32_t on) {}
uint32_t webferatu_next(uint64_t window, Head *head) { return 0; }
void webferatu_text(uint64_t window, uint8_t *out, size_t len) {}
