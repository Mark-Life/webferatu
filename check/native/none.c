// Where widgets are not supported there is nothing to press and nothing to see. Windows has some of these in its own files, and Linux in linux.c.
#include <stddef.h>
#include <stdint.h>

#ifndef __linux__
void check_remove_store(const uint8_t *name, size_t len) {}
void check_let_go(void) {}
void check_measure(void) {}
uint32_t check_most(uint32_t all) { return 0; }
uint32_t check_linux(uint64_t h, uint32_t what, const uint8_t *text, size_t len) { return 0; }
uint32_t check_kill_network(uint64_t h, bool newest) { return 0; }
void check_replace(uint32_t how) {}
uint32_t check_replaced_store(const uint8_t *name, size_t len) { return 0; }
#endif
void check_quiet(void) {}
void check_ghost(uint64_t h) {}
#ifndef _WIN32
uint32_t check_ghosts(uint64_t h) { return 0; }
uint32_t check_comma(uint32_t on) { return 0; }
float check_ghost_wide(uint64_t h) { return 0; }
uint32_t check_catch_menus(void) { return 0; }
uint32_t check_menus(uint64_t h) { return 0; }
uint32_t check_page_keys(uint64_t h) { return 0; }
void check_deaf(uint32_t on) {}
void check_late(float seconds) {}
uint32_t check_collect(uint64_t h) { return 0; }
void check_press(uint64_t h, uint32_t n, uint32_t kind) {}
uint32_t check_drags(void) { return 0; }
uint32_t check_drag_ways(uint64_t h) { return 0; }
#endif
uint32_t check_deepest(void) { return 0; }
void check_wide_scroll_bars(void) {}
uint32_t check_second_answer(uint64_t h, uint32_t whole) { return 0; }
void check_plain(const uint8_t *html, size_t len, uint32_t file) {}
uint32_t check_said(uint8_t *out, size_t len) { return 0; }
#ifndef _WIN32
void check_proxy(uint32_t on) {}
uint32_t check_past_proxies(uint64_t h) { return 0; }
#endif
uint32_t check_pages(uint64_t h) { return 0; }
uint32_t check_processes(uint64_t h) { return 0; }
uint32_t check_pools(uint64_t h) { return 0; }
void check_does(uint64_t h, uint32_t n, const uint8_t *script, size_t len) {}
uint32_t check_doing(void) { return 0; }
uint32_t check_clear(uint64_t h, uint32_t n) { return 0; }
void check_hand(uint64_t h, float x, float y) {}
uint32_t check_guard_keychain(void) { return 0; }
uint32_t check_keys_given(void) { return 0; }
uint32_t check_ready(uint64_t h, uint32_t n) { return 0; }
uint32_t check_focus_on(uint64_t h, uint32_t i) { return 0; }
float check_where_is(uint64_t h, uint32_t i, uint32_t what) { return 0; }
uint32_t check_covers(uint64_t h) { return 0; }
void check_watch(uint64_t window) {}
uint32_t check_living(void) { return 0; }
uint32_t check_megabytes(void) { return 0; }
uint32_t check_dvorak(uint32_t command) { return 0; }
void check_pass(uint64_t h) {}
uint32_t check_passes(void) { return 0; }
void check_look(uint64_t h) {}
uint32_t check_frames(void) { return 0; }
uint32_t check_shown_before(void) { return 0; }
float check_stood(void) { return 0; }
void check_fold(uint64_t h, float narrower, float lower) {}
uint32_t check_folded(void) { return 0; }
float check_during(void) { return 0; }
void check_drag(uint64_t window, float right, float down) {}
void check_lag(uint64_t window, const uint8_t *part, size_t len, uint32_t late, uint32_t beside) {}
void check_lag_turn(uint64_t frames) {}
uint32_t check_lag_done(void) { return 2; }
float check_unlike_screen(uint64_t h, const uint8_t *png, size_t len, uint32_t more) { return 100; }
uint32_t check_unseen_process(uint64_t h) { return 0; }
uint32_t check_rooms(void) { return 0; }
uint32_t check_footprint(uint32_t pid) { return 0; }
uint32_t check_without_names(uint32_t on) { return 0; }
uint32_t check_answers_for_keychain(uint64_t h) { return 0; }
void check_lost_key(uint64_t h, uint32_t n) {}
void check_mark(uint64_t h, const uint8_t *s, size_t len) {}
void check_insert(uint64_t h, const uint8_t *s, size_t len) {}
uint32_t check_method(void) { return 0; }
uint32_t check_tree(uint32_t pid) { return 0; }
void check_ask_caret(uint64_t h) {}
float check_caret(uint32_t what) { return -1; }
uint32_t check_menu_bar(uint32_t on) { return 0; }
#ifndef _WIN32
uint32_t check_part(const uint8_t *folder, size_t len, const uint8_t *name, size_t name_len) { return 0; }
uint32_t check_part_ended(void) { return 2; }
uint32_t check_pointers(uint64_t h) { return 0; }
void check_magnify(uint64_t h, float by) {}
void check_move(uint64_t h, float x, float y) {}
float check_outline(uint64_t h, uint32_t what) { return -1; }
#endif
#if !defined _WIN32 && !defined __linux__
uint32_t check_panel_browser(uint64_t h, uint32_t what) { return 0; }
void check_site_go_on(void) {}
uint32_t check_focus(uint64_t h) { return 0; }
uint32_t check_process(uint64_t h) { return 0; }
uint32_t check_alive(uint32_t pid) { return 0; }
void check_own_clipboard(void) {}
uint32_t check_copied(uint8_t *out, size_t len) { return 0; }
uint32_t check_camera_said(void) { return 0; }
void check_patience(float seconds) {}
uint32_t check_folder(uint8_t *out, size_t len) { return 0; }
float check_file(const uint8_t *path, size_t len) { return -1; }
uint32_t check_safe_site(void) { return 0; }
uint32_t check_folder_ends(void) { return 0; }
uint32_t check_catch_questions(void) { return 0; }
uint32_t check_questions(void) { return 0; }
void check_button(uint64_t h, float x, float y, uint32_t kind) {}
uint32_t check_camera(uint64_t h) { return 0; }
uint32_t check_site_port(void) { return 0; }
uint32_t check_site_open(void) { return 0; }
uint32_t check_hidden(uint64_t h) { return 0; }
uint32_t check_catch_file_windows(void) { return 0; }
uint32_t check_file_windows(void) { return 0; }
uint32_t check_again(const uint8_t *name, size_t len, uint32_t port, const uint8_t *path, size_t path_len) { return 0; }
uint32_t check_again_said(uint8_t *out, size_t len) { return 1; }
void check_say(const uint8_t *s, size_t len) {}
uint32_t check_on_disk(const uint8_t *name, size_t len) { return 0; }
#endif
#if !defined _WIN32 && !defined __linux__
uint32_t check_on_screen(void) { return 0; }
uint32_t check_pixel(const uint8_t *png, size_t len, uint32_t x, uint32_t y) { return 0; }
float check_unlike(const uint8_t *a, size_t la, const uint8_t *b, size_t lb, uint32_t more) { return 100; }
uint32_t check_unseen(uint64_t h) { return 0; }
uint32_t check_kill_unseen(uint64_t h) { return 0; }
uint32_t check_busy(void) { return 0; }
uint32_t check_browser(void) { return 0; }
uint32_t check_strips(uint64_t h, uint32_t what) { return 0; }
uint32_t check_windows(void) { return 0; }
void check_ticks(uint64_t h) {}
uint32_t check_mac(void) { return 0; }
uint32_t check_listen(void) { return 0; }
uint32_t check_hits(uint8_t *out, size_t len) { return 0; }
void check_front(uint64_t h) {}
uint32_t check_focused(uint64_t h) { return 0; }
uint32_t check_visible(uint64_t h) { return 0; }
uint32_t check_kill(uint64_t h) { return 0; }
float check_where(uint64_t h, uint32_t what) { return 0; }
void check_key(uint64_t h, uint32_t letter, uint32_t code, uint32_t command) {}
void check_mouse(uint64_t h, float x, float y, uint32_t kind) {}
void check_wheel(uint64_t h, float x, float y, int32_t right, int32_t down, uint32_t phase) {}
uint32_t check_picture(uint64_t h, const uint8_t *path, size_t len) { return 0; }
uint32_t check_color(uint64_t h, float x, float y) { return 0; }
#endif
