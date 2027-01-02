// The processes that this program has started, in some way.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>

// `check_linux` has the same numbers. `TIME` in hundredths of a second. `DEAD`: ended, and nobody asked how.
enum { HELPER_MEGABYTES, PAGES, TIME, KNOWS, CLICKS, STOPS, DEAD, MEGABYTES, TIME_OF_OTHERS, HELPER_OWN };
uint32_t linux_sum(uint32_t what);
uint32_t linux_megabytes(pid_t pid);
uint32_t linux_kill_pages(pid_t helper);
pid_t linux_page(pid_t helper);
pid_t linux_child(pid_t helper, const char *name, bool newest);
bool linux_alive(pid_t pid);
uint32_t check_windows(void);
// The window that was first.
extern uint64_t linux_app;
