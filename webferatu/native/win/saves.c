// Downloads. The app says where each goes, and nothing that is there is written over.
#include "panel.h"
#include <objbase.h>
#include <stdio.h>
#include <stdlib.h>

enum { RUNS = 0, DONE, FAILED, CUT_OFF };
enum { OPERATION = 3, RESULT = 6, PUT_RESULT = 7, DOWNLOAD_WAIT = 10 };
enum { ON_BYTES = 3, ON_STATE = 7, FROM = 9, TOTAL = 12, RECEIVED = 13, STATE = 16, REASON, STOP_IT, INTERRUPTED = 1, COMPLETED = 2 };
enum { TELLS_EVERY = 250, AT_ONCE = 8, LONGEST_NAME = 255 };
struct File { File *next; uint32_t id, n; void *own; wchar_t *path, *part; ULONGLONG told; INT64 size; };
static uint32_t files;
static const wchar_t TAKEN_NAME[] = L"there is already a file with this name";

static File *find(Slot *s, uint32_t id) { File *f = s->panel->files; while (f && f->id != id) f = f->next; return f; }

static void tell(Slot *s, File *f, int state, const wchar_t *text) {
    INT64 done = 0, of = 0;
    CALL(f->own, RECEIVED, (void *, INT64 *), &done);
    CALL(f->own, TOTAL, (void *, INT64 *), &of);
    char *t = text ? wf_narrow(text) : NULL;
    if (f->n) wf_note(s, FILED, f->n, state, (double)done, of > 0 ? (double)of : 0, t);
    free(t);
}

static wchar_t *reason(DWORD error) {
    wchar_t text[300] = L"";
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, error, 0, text, 300, NULL);
    text[wcscspn(text, L"\r\n")] = 0;
    return wf_copy(*text ? text : L"it could not be written");
}

// Nobody finds it any more when this begins.
static void end(Slot *s, File *f, int state, const wchar_t *text) {
    for (File **at = &s->panel->files; *at; at = &(*at)->next) if (*at == f) { *at = f->next; break; }
    wchar_t *wrong = NULL;
    if (state == DONE && !MoveFileExW(f->part, f->path, 0)) {
        DWORD why = GetLastError();
        wrong = why == ERROR_ALREADY_EXISTS || why == ERROR_FILE_EXISTS ? wf_copy(TAKEN_NAME) : reason(why);
        state = FAILED;
    }
    if (state != DONE) CALL(f->own, STOP_IT, (void *));
    if (state != DONE && f->part) DeleteFileW(f->part);
    tell(s, f, state, wrong ? wrong : state == DONE ? f->path : text);
    RELEASE(f->own);
    free(wrong); free(f->path); free(f->part); free(f);
}

void wf_stop_files(Slot *s) { while (s->panel->files) end(s, s->panel->files, CUT_OFF, NULL); }

void wf_files_break(Slot *s) { while (s->panel->files) end(s, s->panel->files, FAILED, L"the browser has ended"); }

static int reason_of(File *f) { int why = 0; CALL(f->own, REASON, (void *, int *), &why); return why; }

static void breaks(Slot *s, File *f) {
    wchar_t text[80];
    swprintf(text, 80, L"the download broke off (WebView2 reason %d)", reason_of(f));
    end(s, f, FAILED, text);
}

static void more(Slot *s, void *sender, void *nothing, uint32_t id) {
    (void)sender; (void)nothing;
    File *f = find(s, id);
    ULONGLONG now = GetTickCount64();
    // Chromium would begin again by itself, without end.
    if (f && reason_of(f)) { breaks(s, f); return; }
    if (!f || now - f->told < TELLS_EVERY || s->unread >= AT_ONCE) return;
    f->told = now;
    tell(s, f, RUNS, NULL);
}

static void turns(Slot *s, void *sender, void *nothing, uint32_t id) {
    (void)sender; (void)nothing;
    File *f = find(s, id);
    int state = 0;
    if (!f) return;
    CALL(f->own, STATE, (void *, int *), &state);
    if (state == COMPLETED) {
        // Chromium takes a file for whole when the server ends too early.
        INT64 done = 0;
        CALL(f->own, RECEIVED, (void *, INT64 *), &done);
        bool whole = done >= f->size;
        end(s, f, whole ? DONE : FAILED, whole ? NULL : L"the server sent less than it said");
    } else if (state == INTERRUPTED) breaks(s, f);
}

// Some signs cannot be seen, or turn the letters around, and so hide what a file is.
static bool hides(wchar_t c) {
    return c < ' ' || (c >= 0x7f && c < 0xa0) || c == 0xad || c == 0x61c || c == 0x180e || (c >= 0x200b && c <= 0x200f) || (c >= 0x2028 && c <= 0x202e) || (c >= 0x2060 && c <= 0x206f) || c == 0xfeff || (c >= 0xfff9 && c <= 0xfffb);
}

// The name comes from the server.
static wchar_t *file_name(const wchar_t *path) {
    const wchar_t *last = wcsrchr(path, '\\');
    wchar_t *name = wf_copy(last ? last + 1 : path), *to = name;
    if (!name) return NULL;
    for (const wchar_t *c = name; *c; c++) if (!hides(*c) && !wcschr(L"<>:\"/|?*", *c) && (to != name || *c != '.')) *to++ = *c;
    while (to > name && (to[-1] == ' ' || to[-1] == '.')) to--;
    *to = 0;
    wchar_t *dot = wcsrchr(name, '.');
    size_t len = wcslen(name), ending = dot && wcslen(dot) <= 20 ? wcslen(dot) : 0;
    if (len > LONGEST_NAME) memmove(name + LONGEST_NAME - ending, name + len - ending, (ending + 1) * sizeof *name);
    if (*name) return name;
    free(name);
    return wf_copy(L"download");
}

static wchar_t *folder_of(const wchar_t *path) {
    wchar_t *folder = wf_copy(path);
    for (wchar_t *c = folder; c && *c; c++) if (*c == '/') *c = '\\';
    wchar_t *last = folder ? wcsrchr(folder, '\\') : NULL;
    if (last) last[1] = 0;
    return folder;
}

static void listen(Slot *s, File *f, int place, WhenCalled then) {
    int64_t token;
    void *w = wf_when(s->life, then, f->id);
    if (w) CALL(f->own, place, (void *, void *, int64_t *), w, &token);
    RELEASE(w);
}

static void placed(Slot *s, Question *q, int how, wchar_t *const *with, int count) {
    File *f = find(s, q->data);
    void *args = q->held->args;
    if (!f) return;
    wchar_t *path = how == SAY_PATHS && count ? wf_copy(with[0]) : NULL, *folder = NULL, id[40] = L"";
    const wchar_t *wrong = NULL;
    if (path) {
        folder = folder_of(path);
        DWORD what = folder && wf_absolute(path) ? GetFileAttributesW(folder) : INVALID_FILE_ATTRIBUTES;
        f->n = q->n;
        if (what == INVALID_FILE_ATTRIBUTES || !(what & FILE_ATTRIBUTE_DIRECTORY)) wrong = L"there is no such folder";
        else if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) wrong = TAKEN_NAME;
    }
    GUID own;
    bool goes = path && !wrong && SUCCEEDED(CoCreateGuid(&own)) && StringFromGUID2(&own, id, 40);
    // It loads under a name of its own, so nothing that we remove was there before.
    f->path = path;
    f->part = goes ? wf_join(folder, L".webferatu-", id, NULL) : NULL;
    if (f->part) {
        CALL(args, PUT_RESULT, (void *, const wchar_t *), f->part);
        listen(s, f, ON_BYTES, more);
        listen(s, f, ON_STATE, turns);
    } else {
        CALL(args, DOWNLOAD_CANCEL, (void *, BOOL), TRUE);
        end(s, f, wrong ? FAILED : CUT_OFF, wrong);
    }
    free(folder);
}

void wf_download(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    s->panel->file_came = true;
    CALL(args, DOWNLOAD_HANDLED, (void *, BOOL), TRUE);
    File *f = calloc(1, sizeof *f);
    if (f) CALL(args, OPERATION, (void *, void **), &f->own);
    // One that broke off comes here again.
    bool again = f && f->own && reason_of(f);
    for (File *o = s->panel->files, *next; again && o; o = next) { next = o->next; if (o->part && reason_of(o)) breaks(s, o); }
    Question *q = f && f->own && !again ? wf_new_question(SAVE, 0, args, DOWNLOAD_WAIT) : NULL;
    if (!q) { CALL(args, DOWNLOAD_CANCEL, (void *, BOOL), TRUE); if (f) RELEASE(f->own); free(f); return; }
    f->id = ++files; f->next = s->panel->files;
    s->panel->files = f;
    q->data = f->id; q->then = placed;
    CALL(f->own, TOTAL, (void *, INT64 *), &f->size);
    wchar_t *from = wf_take(f->own, FROM), *path = wf_take(args, RESULT), *name = path ? file_name(path) : NULL, *site = from ? wf_site(from) : NULL, *who = site ? wf_who(s, site, false) : NULL;
    const wchar_t *words[] = { who ? who : L"", name ? name : L"download", from ? from : L"" };
    wf_question(s, q, f->size > 0 ? (double)f->size : 0, words, 3);
    free(from); free(path); free(name); free(site); free(who);
}

void webferatu_stop_file(uint64_t window, uint32_t n, uint32_t question) {
    Slot *s = wf_find(window, n);
    for (File *f = s && s->panel ? s->panel->files : NULL; f; f = f->next) if (f->n == question) { end(s, f, CUT_OFF, NULL); return; }
}
