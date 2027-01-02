// The helper process: how it starts, and how it ends for sure.
#define _GNU_SOURCE
#include "app.h"
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

// The app may hold keys and passwords in its environment. A page that breaks out of WebKit finds only these there.
static bool is_for_helper(const char *v) {
    static const char *const BEGINS[] = { "LC_", "XDG_", "GDK_", "GTK_", "GIO_", "GSETTINGS_", "GST_", "WEBKIT_", "WEBFERATU_", "FONTCONFIG_", "FREETYPE_", "LIBGL_", "MESA_", "GALLIUM_", "LP_", "EGL_", "__EGL_", "__GLX_", "__NV_", "VK_", "LIBVA_", "PULSE_", "PIPEWIRE_" };
    static const char *const NAMES[] = { "DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY", "HOME", "USER", "LOGNAME", "PATH", "LANG", "LANGUAGE", "LOCPATH", "TZ", "TZDIR", "TMPDIR", "LD_LIBRARY_PATH", "LD_PRELOAD", "DRI_PRIME", "ICU_DATA", "SSL_CERT_FILE", "SSL_CERT_DIR", "SNAP", "SNAP_NAME", "SNAP_INSTANCE_NAME", "FLATPAK_ID", "http_proxy", "https_proxy", "ftp_proxy", "all_proxy", "no_proxy", "HTTP_PROXY", "HTTPS_PROXY", "FTP_PROXY", "ALL_PROXY", "NO_PROXY" };
    for (size_t i = 0; i < sizeof BEGINS / sizeof *BEGINS; i++) if (!strncmp(v, BEGINS[i], strlen(BEGINS[i]))) return true;
    for (size_t i = 0; i < sizeof NAMES / sizeof *NAMES; i++) { size_t n = strlen(NAMES[i]); if (!strncmp(v, NAMES[i], n) && v[n] == '=') return true; }
    return false;
}

// The helper is this same program, so it must not get as far as its `main`.
static char program[sizeof PROGRAM + 300];
static void read_name(void) {
    static const char GONE[] = " (deleted)";
    char exe[4096];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    exe[n > 0 ? n : 0] = 0;
    size_t end = sizeof GONE - 1;
    if ((size_t)n > end && !strcmp(exe + n - end, GONE) && access(exe, F_OK)) exe[(size_t)n - end] = 0;
    const char *slash = strrchr(exe, '/');
    snprintf(program, sizeof program, PROGRAM "=%s", slash ? slash + 1 : "");
}
__attribute__((constructor)) static void maybe_help(void) { if (getenv(HELPER)) wf_help(); read_name(); }

// Waits for its end, so that nothing of it stays. One that does not end by itself is ended, with its pages.
// The one with the panels leaves first, and WebKit then writes what sites have stored.
typedef struct { pid_t pid; bool slow; } Ends;
static void *bury(void *data) {
    enum { PATIENCE = 50, EACH = 100000 };
    Ends e = *(Ends *)data;
    free(data);
    bool gone = false;
    for (int i = 0; i < PATIENCE; i++) {
        gone = gone || waitpid(e.pid, NULL, WNOHANG);
        if (gone && (!e.slow || kill(-e.pid, 0))) return NULL;
        usleep(EACH);
    }
    kill(-e.pid, SIGKILL);
    if (!gone) waitpid(e.pid, NULL, 0);
    return NULL;
}
void wf_helper_ends(pid_t pid, bool slow) {
    pthread_t t;
    Ends *e = malloc(sizeof *e);
    if (!e) return;
    *e = (Ends){ pid, slow };
    if (!pthread_create(&t, NULL, bury, e)) pthread_detach(t);
}

pid_t wf_start_helper(int line, int kind) {
    size_t count = 0;
    while (environ[count]) count++;
    char **env = calloc(count + 3, sizeof *env);
    if (!env) return -1;
    size_t at = 0;
    env[at++] = program;
    for (size_t i = 0; i < count; i++) if (is_for_helper(environ[i])) env[at++] = environ[i];
    env[at] = (char *[]){ HELPER "=1", HELPER "=" PICTURES, HELPER "=" TABS }[kind];
    posix_spawn_file_actions_t files;
    posix_spawnattr_t how;
    sigset_t none, all;
    sigemptyset(&none); sigfillset(&all);
    posix_spawn_file_actions_init(&files);
    posix_spawn_file_actions_adddup2(&files, line, SOCKET);
    posix_spawn_file_actions_addclosefrom_np(&files, SOCKET + 1);
    posix_spawnattr_init(&how);
    posix_spawnattr_setsigmask(&how, &none);
    posix_spawnattr_setsigdefault(&how, &all);
    // A group of its own: Control-C in a terminal is for the app.
    posix_spawnattr_setpgroup(&how, 0);
    posix_spawnattr_setflags(&how, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETPGROUP);
    pid_t pid = -1;
    char *const args[] = { "webferatu-helper", NULL };
    if (posix_spawn(&pid, "/proc/self/exe", &files, &how, args, env)) pid = -1;
    posix_spawn_file_actions_destroy(&files);
    posix_spawnattr_destroy(&how);
    free(env);
    return pid;
}
