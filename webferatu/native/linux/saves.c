// Downloads of a panel. Each loads under a name of its own in the folder that the app said, so nothing that we remove was there before.
#define _GNU_SOURCE
#include "panel.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

enum { TELLS_EVERY = 250, CLEANS_AFTER = 1000 };
struct File { File *next; Page *page; Object *download; uint32_t n; char *path, *part; double told; unsigned timer; bool over, asks; pid_t net; };
static const char TAKEN_NAME[] = "there is already a file with this name";

static double size_of(Object *download) { Object *r = webkit_download_get_response(download); return r ? (double)webkit_uri_response_get_content_length(r) : 0; }
static const char *header(Object *response, const char *name) { void *all = response ? webkit_uri_response_get_http_headers(response) : NULL; return all ? soup_message_headers_get_one(all, name) : NULL; }

static void tell(File *f, int state, const char *text) {
    if (!f->n || !f->page) return;
    double done = (double)webkit_download_get_received_data_length(f->download);
    wf_say(f->page, FILED, f->n, state, done, size_of(f->download), text);
}

// WebKit writes it under this name until it is whole.
static void clean(const char *part) {
    char now[4400];
    if (!part) return;
    unlink(part);
    if (snprintf(now, sizeof now, "%s.wkdownload", part) < (int)sizeof now) unlink(now);
}
static int cleans(void *part) { clean(part); free(part); return 0; }

// Only an empty file that we made ourselves is written over.
static const char *put(File *f) {
    int to = open(f->path, O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0600);
    if (to < 0) return errno == EEXIST ? TAKEN_NAME : strerror(errno);
    close(to);
    // As any other program of this person would make it.
    chmod(f->part, 0666 & ~(mode_t)wf_old_umask());
    if (!rename(f->part, f->path)) return NULL;
    const char *why = strerror(errno);
    unlink(f->path);
    return why;
}

// WebKit crashes when one is stopped whose process is gone.
static void cancel(File *f) { if (!wf_net_lost(f->net)) webkit_download_cancel(f->download); }

static void leaves(File *f) {
    Page *p = f->page;
    if (p && p->panel) for (File **at = &p->panel->files; *at; at = &(*at)->next) if (*at == f) { *at = f->next; break; }
    f->page = NULL;
}

static void ends(File *f, int state, const char *text) {
    if (f->over) return;
    f->over = true;
    if (f->timer) g_source_remove(f->timer);
    f->timer = 0;
    if (state == DONE) { const char *wrong = put(f); if (wrong) { state = FAILED; text = wrong; } }
    if (state != CUT_OFF) clean(f->part);
    tell(f, state, text);
    leaves(f);
}

static void stop(File *f) {
    if (f->over) return;
    ends(f, CUT_OFF, NULL);
    cancel(f);
    clean(f->part);
    // WebKit can make the file after that.
    if (f->part) g_timeout_add(CLEANS_AFTER, cleans, strdup(f->part));
}

static int tells(void *data) {
    File *f = data;
    if (wf_net_lost(f->net)) {
        f->timer = 0;
        if (f->asks) wf_unask_for(f->page, f); else ends(f, FAILED, "the process that loads has ended");
        return 0;
    }
    if (f->asks) return 1;
    double now = (double)webkit_download_get_received_data_length(f->download);
    if (now != f->told && !wf_wire.out_len) { f->told = now; tell(f, RUNS, NULL); }
    return 1;
}

static void has_place(Page *p, int how, const char *path, size_t len, void *data, uint32_t n) {
    (void)p; (void)len;
    File *f = data;
    f->asks = false;
    if (f->over) return;
    struct stat s;
    char folder[4096], part[4300];
    const char *slash = strrchr(path, '/'), *wrong = NULL;
    if (how == SAY_PATHS) {
        f->n = n;
        bool fits = slash && *path == '/' && snprintf(folder, sizeof folder, "%.*s", slash == path ? 1 : (int)(slash - path), path) < (int)sizeof folder;
        if (!fits || stat(folder, &s) || !S_ISDIR(s.st_mode)) wrong = "there is no such folder";
        else if (!lstat(path, &s)) wrong = TAKEN_NAME;
    }
    Error *e = NULL;
    char *uri = NULL;
    if (how == SAY_PATHS && !wrong) {
        snprintf(part, sizeof part, PART, (int)(slash - path), path, (int)getpid(), n);
        f->path = strdup(path); f->part = strdup(part);
        uri = g_filename_to_uri(part, NULL, &e);
    }
    if (e) g_error_free(e);
    if (!uri) { ends(f, wrong ? FAILED : CUT_OFF, wrong); cancel(f); return; }
    webkit_download_set_destination(f->download, uri);
    g_free(uri);
    if (!f->timer) f->timer = g_timeout_add(TELLS_EVERY, tells, f);
}

// The name comes from the server. Signs that cannot be seen can turn the letters around and so hide what a file is. A folder takes names of 255 bytes.
static uint32_t letter_at(const char *s, size_t *size) {
    unsigned char c = (unsigned char)*s;
    *size = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 0;
    uint32_t v = *size == 1 ? c : c & (0x7fu >> *size);
    for (size_t i = 1; i < *size; i++) { if ((s[i] & 0xc0) != 0x80) { *size = 0; return 0; } v = v << 6 | (s[i] & 0x3f); }
    return v;
}
static bool unseen(uint32_t v) { return v < 0x20 || (v >= 0x7f && v < 0xa0) || v == 0xad || v == 0x61c || (v >= 0x200b && v <= 0x200f) || (v >= 0x2028 && v <= 0x202e) || (v >= 0x2060 && v <= 0x206f) || v == 0xfeff || (v >= 0xfff9 && v <= 0xfffb) || v >= 0xe0000; }
static char *file_name(const char *s) {
    enum { MOST = 255, END = 20 };
    const char *slash = strrchr(s, '/');
    if (slash) s = slash + 1;
    char *out = calloc(strlen(s) + 16, 1);
    size_t len = 0;
    while (*s) {
        size_t size;
        uint32_t v = letter_at(s, &size);
        if (size && !unseen(v) && !(!len && v == '.')) { memcpy(out + len, s, size); len += size; }
        s += size ? size : 1;
    }
    const char *dot = strrchr(out, '.');
    size_t end = dot && out + len - dot < END ? (size_t)(out + len - dot) : 0, start = len - end;
    while (start && start + end > MOST) do start--; while (start && (out[start] & 0xc0) == 0x80);
    memmove(out + start, out + len - end, end + 1);
    if (!start) strcpy(out, "download");
    return out;
}

static int wants_place(Object *download, const char *name, File *f) {
    Page *p = f->page;
    if (!p || f->over) { webkit_download_cancel(download); return 1; }
    Object *response = webkit_download_get_response(download);
    const char *address = response ? webkit_uri_response_get_uri(response) : NULL;
    // The address of a file that a page or a frame has made begins with its maker.
    const char *maker = address && !strncmp(address, "blob:", 5) ? address + 5 : address;
    char *from = wf_site(maker ? maker : ""), *own = file_name(name ? name : "");
    if (!*from) { free(from); from = strdup(p->panel->site ? p->panel->site : ""); }
    f->asks = true;
    wf_find_nets();
    f->net = p->panel->store->net;
    f->timer = g_timeout_add(TELLS_EVERY, tells, f);
    wf_ask(p, SAVE, 0, size_of(download), (const char *[]){ from, own, address ? address : "" }, 3, has_place, f);
    free(from); free(own);
    return 1;
}

static void finished(Object *download, File *f) {
    Object *response = webkit_download_get_response(download);
    double all = size_of(download), have = (double)webkit_download_get_received_data_length(download);
    // WebKit tells no difference when the server breaks off. One that was packed has another size.
    if (!f->over && all > 0 && have < all && !header(response, "Content-Encoding")) ends(f, FAILED, "the server broke off");
    else if (!f->over) ends(f, DONE, f->path);
    if (f->part) clean(f->part);
    g_object_unref(f->download);
    free(f->path); free(f->part); free(f);
}
static void failed(Object *download, Error *e, File *f) { (void)download; ends(f, FAILED, e && e->message ? e->message : "it did not load"); }

static void begins(Object *context, Object *download, void *data) {
    (void)context; (void)data;
    Page *p = wf_page_of(webkit_download_get_web_view(download));
    if (!p || !p->panel || !wf_takes_file(p)) { webkit_download_cancel(download); return; }
    File *f = calloc(1, sizeof *f);
    *f = (File){ .next = p->panel->files, .page = p, .download = g_object_ref(download) };
    p->panel->files = f;
    ON(download, "decide-destination", wants_place, f);
    ON(download, "failed", failed, f);
    // Comes also after `failed`.
    ON(download, "finished", finished, f);
}

bool wf_takes_file(Page *p) { return !p->panel->muted && !p->panel->gone; }
void wf_hear_files(Object *context) { ON(context, "download-started", begins, NULL); }
void wf_stop_file(Page *p, uint32_t n) { for (File *f = p->panel->files; f; f = f->next) if (f->n == n) { stop(f); return; } }
void wf_end_files(Page *p) { while (p->panel->files) stop(p->panel->files); }
