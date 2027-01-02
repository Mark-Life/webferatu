// Linux: a folder for what panels load and give, a server with a certificate nobody knows, a second start of this program, and the stores on disk.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern double wf_patience;
void check_patience(float seconds) { wf_patience = seconds; }

static char folder[500];
static const char *in_folder(const char *name) { static char at[800]; snprintf(at, sizeof at, "%s/%s", folder, name); return at; }
static void put(const char *name, const char *text) { FILE *f = fopen(in_folder(name), "w"); if (f) { fputs(text, f); fclose(f); } }

uint32_t check_folder(uint8_t *out, size_t len) {
    const char *tmp = getenv("TMPDIR");
    if (!*folder) {
        snprintf(folder, sizeof folder, "%s/webferatu-asks-XXXXXX", tmp && *tmp == '/' ? tmp : "/tmp");
        if (!mkdtemp(folder)) { *folder = 0; return 0; }
    }
    put("one.txt", "one"); put("two.txt", "two");
    if (symlink("led", in_folder("link")) && errno != EEXIST) return 0;
    size_t n = strlen(folder) < len ? strlen(folder) : len;
    memcpy(out, folder, n);
    return (uint32_t)n;
}

// -1: nothing there. Else the bytes, and 1e6 more when somebody else can write it, or it can run.
float check_file(const uint8_t *path, size_t len) {
    char at[800]; struct stat s;
    snprintf(at, sizeof at, "%.*s", (int)len, path);
    return lstat(at, &s) ? -1 : (float)s.st_size + (S_ISREG(s.st_mode) && s.st_mode & 0113 ? 1e6f : 0);
}

// A program with its output in `out`, and what ends it when `in` closes.
static pid_t start(const char *const *line, const char *at, int *in, int *out) {
    int to[2], from[2];
    if (pipe2(to, O_CLOEXEC) || pipe2(from, O_CLOEXEC)) return 0;
    pid_t p = fork();
    if (!p) {
        dup2(to[0], 0); dup2(from[1], 1);
        if (at && chdir(at)) _exit(127);
        execvp(line[0], (char *const *)line);
        _exit(127);
    }
    close(to[0]); close(from[1]);
    *in = to[1]; *out = from[0];
    return p;
}

static const char SERVER[] = "import http.server as h,os,ssl,sys,threading\n"
    "class A(h.BaseHTTPRequestHandler):\n"
    " def do_GET(s):\n"
    "  b=b'<title>safe</title>';s.send_response(200);s.send_header('Content-Type','text/html');s.send_header('Content-Length',str(len(b)));s.end_headers();s.wfile.write(b)\n"
    " def log_message(s,*a): pass\n"
    "class S(h.ThreadingHTTPServer):\n"
    " def handle_error(s,*a): pass\n"
    "s=S(('127.0.0.1',0),A);c=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);c.load_cert_chain('cert','key')\n"
    "s.socket=c.wrap_socket(s.socket,server_side=True,do_handshake_on_connect=False)\n"
    "threading.Thread(target=lambda:(sys.stdin.read(),os._exit(0)),daemon=True).start()\n"
    "print(s.server_address[1],flush=True);s.serve_forever()\n";
static pid_t server;
static int server_in, server_out;
uint32_t check_safe_site(void) {
    static const char *const MAKE[] = { "sh", "-c", "exec openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj /CN=nobody -keyout key -out cert 2>openssl.txt", NULL }, *const RUN[] = { "python3", "server.py", NULL };
    int in, out;
    char said[20] = "";
    pid_t p = start(MAKE, folder, &in, &out);
    if (p <= 0) return 0;
    waitpid(p, NULL, 0);
    close(in); close(out);
    put("server.py", SERVER);
    server = start(RUN, folder, &server_in, &server_out);
    return server > 0 && read(server_out, said, sizeof said - 1) > 0 ? (uint32_t)atoi(said) : 0;
}

uint32_t check_folder_ends(void) {
    static const char *const OWN[] = { ".", "..", "one.txt", "two.txt", "link", "key", "cert", "server.py", "openssl.txt" };
    if (server > 0) { close(server_in); waitpid(server, NULL, 0); close(server_out); server = 0; }
    uint32_t more = 0;
    DIR *all = opendir(folder);
    if (!all) return 1000;
    for (struct dirent *e; (e = readdir(all));) {
        bool own = false;
        for (size_t i = 0; i < sizeof OWN / sizeof *OWN; i++) own = own || !strcmp(e->d_name, OWN[i]);
        if (!own) { more++; fprintf(stderr, "       in the folder: %s\n", e->d_name); }
        if (e->d_type != DT_DIR) unlink(in_folder(e->d_name));
    }
    closedir(all);
    rmdir(folder);
    *folder = 0;
    return more;
}

// This program again: `--stored NAME PORT PATH`. What its panel has for a title is its answer.
static pid_t second;
static int second_in, second_out;
// 1: the second program is a copy that is removed when it runs. 2: the copy gets another name then.
static uint32_t replaces;
static const char COPY[] = "webferatu-twice";
void check_replace(uint32_t how) { replaces = how; if (!how) { unlink(in_folder(COPY)); unlink(in_folder("old")); } }
static const char *program(void) {
    if (!replaces) return "/proc/self/exe";
    char line[1200], me[400] = "";
    if (readlink("/proc/self/exe", me, sizeof me - 1) <= 0) return "";
    snprintf(line, sizeof line, "cp '%s' '%s'", me, in_folder(COPY));
    return system(line) ? "" : in_folder(COPY);
}
static void replace(pid_t p) {
    char link[40], now[800] = "", own[800], old[800];
    snprintf(link, sizeof link, "/proc/%d/exe", (int)p);
    snprintf(own, sizeof own, "%s", in_folder(COPY)); snprintf(old, sizeof old, "%s", in_folder("old"));
    for (int i = 0; i < 1000 && strcmp(now, own); i++) { usleep(1000); memset(now, 0, sizeof now); if (readlink(link, now, sizeof now - 1) < 0) return; }
    // Until it has read its name.
    usleep(50000);
    if (replaces == 1) unlink(own); else rename(own, old);
}
uint32_t check_again(const uint8_t *name, size_t len, uint32_t port, const uint8_t *path, size_t path_len) {
    char n[300], p[300], number[12];
    snprintf(n, sizeof n, "%.*s", (int)len, name); snprintf(p, sizeof p, "%.*s", (int)path_len, path); snprintf(number, sizeof number, "%u", port);
    second = start((const char *const[]){ program(), "--stored", n, number, p, NULL }, NULL, &second_in, &second_out);
    if (replaces && second > 0) replace(second);
    return second > 0;
}
// 0 while it runs.
uint32_t check_again_said(uint8_t *out, size_t len) {
    int how = 0;
    if (second > 0 && !waitpid(second, &how, WNOHANG)) return 0;
    if (how) fprintf(stderr, "       the second program ended with %x\n", how);
    ssize_t n = read(second_out, out, len);
    close(second_in); close(second_out);
    return n > 0 ? (uint32_t)n : 1;
}
void check_say(const uint8_t *s, size_t len) { ssize_t n = write(1, s, len); _exit(n < 0); }

// The name of a store in these checks is good for a folder.
static const char *other;
static bool store(char *out, size_t room, const uint8_t *name, size_t len) {
    char me[400] = ""; const char *data = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    if (readlink("/proc/self/exe", me, sizeof me - 1) <= 0 || !home) return false;
    const char *own = other ? other : strrchr(me, '/') + 1;
    snprintf(out, room, "%s%s/webferatu/%s/panels/%.*s", data && *data ? data : home, data && *data ? "" : "/.local/share", own, (int)len, name);
    return len && !memchr(name, '/', len) && *name != '.';
}
uint32_t check_on_disk(const uint8_t *name, size_t len) {
    char at[1200]; struct stat s;
    if (!store(at, sizeof at, name, len) || stat(at, &s)) return 0;
    if (s.st_mode & 077) { fprintf(stderr, "       others can look into it\n"); return 2; }
    return 1;
}
static int drop_one(const char *path, const struct stat *s, int kind, struct FTW *at) { (void)s; (void)kind; (void)at; return remove(path); }
void check_remove_store(const uint8_t *name, size_t len) {
    char at[1200];
    if (len > 15 && !memcmp(name, "webferatu check", 15) && store(at, sizeof at, name, len)) nftw(at, drop_one, 16, FTW_DEPTH | FTW_PHYS);
}
uint32_t check_replaced_store(const uint8_t *name, size_t len) {
    other = COPY;
    uint32_t there = check_on_disk(name, len);
    char at[1200];
    for (int i = 0; i < 3; i++) {
        other = (const char *const[]){ COPY, "webferatu-twice (deleted)", "old" }[i];
        if (!store(at, sizeof at, name, len)) continue;
        nftw(at, drop_one, 16, FTW_DEPTH | FTW_PHYS);
        for (int up = 0; up < 2; up++) { *strrchr(at, '/') = 0; rmdir(at); }
    }
    other = NULL;
    return there;
}
