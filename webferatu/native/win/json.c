// Reads what the tools of the browser tell. Texts in it come from the page, so a name counts only where it belongs.
#include "win.h"
#include <stdlib.h>
#include <wchar.h>
#include <wctype.h>

static const wchar_t *past_text(const wchar_t *c) {
    for (c++; *c && *c != '"'; c++) if (*c == '\\' && c[1]) c++;
    return *c ? c + 1 : c;
}

static const wchar_t *past(const wchar_t *c) {
    int deep = 0;
    while (*c && (deep > 0 || !wcschr(L",}]", *c))) {
        if (*c == '"') { c = past_text(c); continue; }
        if (*c == '{' || *c == '[') deep++;
        if (*c == '}' || *c == ']') deep--;
        c++;
    }
    return c;
}

const wchar_t *wf_member(const wchar_t *o, const wchar_t *name) {
    size_t len = wcslen(name);
    if (!o || *o != '{') return NULL;
    for (;;) {
        for (o++; iswspace(*o);) o++;
        if (*o != '"') return NULL;
        const wchar_t *key = o + 1;
        o = past_text(o);
        bool same = (size_t)(o - key) == len + 1 && !wcsncmp(key, name, len);
        while (iswspace(*o) || *o == ':') o++;
        if (!*o) return NULL;
        if (same) return o;
        o = past(o);
        if (*o != ',') return NULL;
    }
}

const wchar_t *wf_first(const wchar_t *v) {
    if (!v || *v != '[') return NULL;
    for (v++; iswspace(*v);) v++;
    return *v && *v != ']' ? v : NULL;
}
const wchar_t *wf_next(const wchar_t *v) {
    if (!v || *(v = past(v)) != ',') return NULL;
    for (v++; iswspace(*v);) v++;
    return v;
}
wchar_t *wf_value(const wchar_t *v) {
    size_t len = v ? (size_t)(past(v) - v) : 0;
    wchar_t *out = len ? calloc(len + 1, sizeof *out) : NULL;
    if (out) wmemcpy(out, v, len);
    return out;
}

static wchar_t plain(wchar_t c) { return c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c; }
static int hex(wchar_t c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : 0; }

wchar_t *wf_string(const wchar_t *v) {
    if (!v || *v != '"') return NULL;
    wchar_t *out = malloc((size_t)(past_text(v) - v + 1) * sizeof *out), *to = out;
    if (!out) return NULL;
    for (v++; *v && *v != '"'; v++) {
        if (*v != '\\') { *to++ = *v; continue; }
        if (!*++v) break;
        if (*v != 'u') { *to++ = plain(*v); continue; }
        int code = 0;
        for (int i = 0; i < 4 && iswxdigit(v[1]); i++) code = code * 16 + hex(*++v);
        *to++ = (wchar_t)code;
    }
    *to = 0;
    return out;
}

static int six(wchar_t c) { return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1; }

uint8_t *wf_bytes(const wchar_t *v, size_t *len) {
    const wchar_t *end = v && *v == '"' ? wcschr(v + 1, '"') : NULL;
    uint8_t *out = end ? malloc((size_t)(end - v) / 4 * 3 + 4) : NULL;
    uint32_t bits = 0; int have = 0;
    *len = 0;
    if (!out) return NULL;
    for (v++; v < end; v++) {
        int x = six(*v);
        if (x < 0) continue;
        bits = bits << 6 | (uint32_t)x; have += 6;
        if (have >= 8) { have -= 8; out[(*len)++] = (uint8_t)(bits >> have); }
    }
    return out;
}
