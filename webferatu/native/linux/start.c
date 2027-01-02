// The helper process: how it starts, and how it ends for sure.
#define _GNU_SOURCE
#include "app.h"
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

// The app may hold keys and passwords in its environment. A page that breaks out of WebKit finds only these there.
static bool is_for_helper(const char *v) {
    static const char *const BEGINS[] = { "LC_", "XDG_", "GDK_", "GTK_", "GIO_", "GSETTINGS_", "GST_", "WEBKIT_", "WEBFERATU_", "FONTCONFIG_", "FREETYPE_", "LIBGL_", "MESA_", "GALLIUM_", "LP_", "EGL_", "__EGL_", "__GLX_", "__NV_", "VK_", "LIBVA_", "PULSE_", "PIPEWIRE_" };
    static const char *const NAMES[] = { "DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY", "HOME", "USER", "LOGNAME", "PATH", "LANG", "LANGUAGE", "TZ", "TZDIR", "TMPDIR", "LD_LIBRARY_PATH", "LD_PRELOAD", "DRI_PRIME", "ICU_DATA", "SSL_CERT_FILE", "SSL_CERT_DIR", "SNAP", "SNAP_NAME", "SNAP_INSTANCE_NAME", "FLATPAK_ID", "http_proxy", "https_proxy", "ftp_proxy", "all_proxy", "no_proxy", "HTTP_PROXY", "HTTPS_PROXY", "FTP_PROXY", "ALL_PROXY", "NO_PROXY" };
    for (size_t i = 0; i < sizeof BEGINS / sizeof *BEGINS; i++) if (!strncmp(v, BEGINS[i], strlen(BEGINS[i]))) return true;
    for (size_t i = 0; i < sizeof NAMES / sizeof *NAMES; i++) { size_t n = strlen(NAMES[i]); if (!strncmp(v, NAMES[i], n) && v[n] == '=') return true; }
    return false;
}

// The helper is this same program, so it must not get as far as its `main`.
__attribute__((constructor)) static void maybe_help(void) { if (getenv(HELPER)) wf_help(); }

// Waits for its end, so that nothing of it stays. One that does not end by itself is ended, with its pages.
static void *bury(void *data) {
    enum { PATIENCE = 50, EACH = 100000 };
    pid_t pid = (pid_t)(intptr_t)data;
    for (int i = 0; i < PATIENCE; i++) { if (waitpid(pid, NULL, WNOHANG)) return NULL; usleep(EACH); }
    kill(-pid, SIGKILL);
    waitpid(pid, NULL, 0);
    return NULL;
}
void wf_helper_ends(pid_t pid) {
    pthread_t t;
    if (!pthread_create(&t, NULL, bury, (void *)(intptr_t)pid)) pthread_detach(t);
}

pid_t wf_start_helper(int line, bool for_pictures) {
    size_t count = 0;
    while (environ[count]) count++;
    char **env = calloc(count + 2, sizeof *env);
    if (!env) return -1;
    size_t at = 0;
    for (size_t i = 0; i < count; i++) if (is_for_helper(environ[i])) env[at++] = environ[i];
    env[at] = for_pictures ? HELPER "=" PICTURES : HELPER "=1";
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
