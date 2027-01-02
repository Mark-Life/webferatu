// The web server of macOS. What else is in that file has its own place here: see linux.c and none.c.
#define SO_NOSIGPIPE SO_KEEPALIVE
#define check_strips not_here_1
#define check_windows not_here_2
#define check_ticks not_here_3
#define check_busy not_here_4
#define check_linux not_here_5
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
// Linux keeps back the end of a long answer when the line is closed at once. So the other side closes first.
static int ends(int c) {
    enum { PATIENCE = 2000 };
    char b[4096];
    struct pollfd p = { c, POLLIN, 0 };
    shutdown(c, SHUT_WR);
    while (poll(&p, 1, PATIENCE) > 0 && read(c, b, sizeof b) > 0) {}
    return close(c);
}
#define close ends
#include "listen.c"
