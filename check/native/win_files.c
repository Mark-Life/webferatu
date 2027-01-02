// Windows: a folder for what panels load and give, a server with a certificate nobody knows, a second start of this program, and the stores on disk.
#include "../../webferatu/native/win/panel.h"
#include <objbase.h>
#include <stdio.h>
#include <stdlib.h>

extern double wf_patience;
void check_patience(float seconds) { wf_patience = seconds; }

static wchar_t folder[MAX_PATH];
static wchar_t *in_folder(const wchar_t *name) { return wf_join(folder, L"/", name, NULL); }

static uint32_t give(const wchar_t *text, uint8_t *out, size_t len) {
    char *t = wf_narrow(text);
    size_t n = t ? strlen(t) : 0;
    if (n > len) n = len;
    if (n) memcpy(out, t, n);
    free(t);
    return (uint32_t)n;
}

static void put(const wchar_t *name, const char *text) {
    wchar_t *at = in_folder(name);
    FILE *f = at ? _wfopen(at, L"wb") : NULL;
    if (f) { fputs(text, f); fclose(f); }
    free(at);
}

uint32_t check_folder(uint8_t *out, size_t len) {
    enum { WITHOUT_RIGHTS = 2 };
    if (!*folder) {
        wchar_t id[40];
        GUID g;
        CoCreateGuid(&g);
        StringFromGUID2(&g, id, 40);
        DWORD n = GetTempPathW(MAX_PATH - 60, folder);
        swprintf(folder + n, MAX_PATH - n, L"webferatu-asks-%.8ls", id + 1);
        if (!CreateDirectoryW(folder, NULL)) { *folder = 0; return 0; }
    }
    put(L"one.txt", "one"); put(L"two.txt", "two");
    wchar_t *link = in_folder(L"link");
    if (!CreateSymbolicLinkW(link, L"led", WITHOUT_RIGHTS)) put(L"link", "");
    free(link);
    return give(folder, out, len);
}

// -1: nothing there. Else the bytes, and 1e6 more when Windows knows that it is from the web.
float check_file(const uint8_t *path, size_t len) {
    wchar_t *at = wf_wide((const char *)path, len), *mark = wf_join(at, L":Zone.Identifier", NULL);
    WIN32_FILE_ATTRIBUTE_DATA d;
    float out = !GetFileAttributesExW(at, GetFileExInfoStandard, &d) ? -1 : (float)d.nFileSizeLow + (GetFileAttributesW(mark) != INVALID_FILE_ATTRIBUTES ? 1e6f : 0);
    free(at); free(mark);
    return out;
}

// A program with its output in `out`, and what ends it when `in` closes.
static HANDLE start(wchar_t *line, const wchar_t *at, HANDLE *in, HANDLE *out) {
    SECURITY_ATTRIBUTES given = { sizeof given, NULL, TRUE };
    HANDLE in_read, out_write;
    PROCESS_INFORMATION p = { 0 };
    CreatePipe(&in_read, in, &given, 0); CreatePipe(out, &out_write, &given, 0);
    SetHandleInformation(*in, HANDLE_FLAG_INHERIT, 0); SetHandleInformation(*out, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW s = { .cb = sizeof s, .dwFlags = STARTF_USESTDHANDLES, .hStdInput = in_read, .hStdOutput = out_write, .hStdError = GetStdHandle(STD_ERROR_HANDLE) };
    BOOL good = CreateProcessW(NULL, line, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, at, &s, &p);
    CloseHandle(in_read); CloseHandle(out_write);
    if (good) CloseHandle(p.hThread); else { CloseHandle(*in); CloseHandle(*out); }
    return good ? p.hProcess : NULL;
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
static HANDLE server, server_in, server_out;
uint32_t check_safe_site(void) {
    wchar_t make[] = L"openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj /CN=nobody -keyout key -out cert", run[] = L"python server.py";
    HANDLE in, out, p = start(make, folder, &in, &out);
    char said[20] = "";
    DWORD n = 0;
    if (!p) return 0;
    WaitForSingleObject(p, 20000);
    CloseHandle(p); CloseHandle(in); CloseHandle(out);
    put(L"server.py", SERVER);
    server = start(run, folder, &server_in, &server_out);
    if (server) ReadFile(server_out, said, sizeof said - 1, &n, NULL);
    return (uint32_t)atoi(said);
}

uint32_t check_folder_ends(void) {
    static const wchar_t *const OWN[] = { L".", L"..", L"one.txt", L"two.txt", L"link", L"key", L"cert", L"server.py" };
    if (server) { CloseHandle(server_in); WaitForSingleObject(server, 5000); CloseHandle(server); CloseHandle(server_out); server = NULL; }
    WIN32_FIND_DATAW d;
    uint32_t more = 0;
    wchar_t *all = in_folder(L"*");
    HANDLE f = FindFirstFileW(all, &d);
    free(all);
    if (f == INVALID_HANDLE_VALUE) return 1000;
    do {
        bool own = false;
        for (size_t i = 0; i < sizeof OWN / sizeof *OWN; i++) own = own || !wcscmp(d.cFileName, OWN[i]);
        if (!own) { more++; fwprintf(stderr, L"       in the folder: %ls\n", d.cFileName); }
        wchar_t *at = in_folder(d.cFileName);
        if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW(at);
        free(at);
    } while (FindNextFileW(f, &d));
    FindClose(f);
    RemoveDirectoryW(folder);
    *folder = 0;
    return more;
}

// This program again: `--stored NAME PORT PATH`. What its panel has for a title is its answer.
static HANDLE second, second_in, second_out;
uint32_t check_again(const uint8_t *name, size_t len, uint32_t port, const uint8_t *path, size_t path_len) {
    wchar_t me[MAX_PATH], line[2 * MAX_PATH], *n = wf_wide((const char *)name, len), *p = wf_wide((const char *)path, path_len);
    GetModuleFileNameW(NULL, me, MAX_PATH);
    swprintf(line, 2 * MAX_PATH, L"\"%ls\" --stored \"%ls\" %u %ls", me, n, port, p);
    free(n); free(p);
    second = start(line, NULL, &second_in, &second_out);
    return second != NULL;
}
// 0 while it runs.
uint32_t check_again_said(uint8_t *out, size_t len) {
    DWORD n = 0, how = 0;
    if (WaitForSingleObject(second, 0)) return 0;
    GetExitCodeProcess(second, &how);
    if (how) fprintf(stderr, "       the second program ended with %lx\n", how);
    ReadFile(second_out, out, (DWORD)len, &n, NULL);
    CloseHandle(second); CloseHandle(second_in); CloseHandle(second_out);
    return n ? n : 1;
}
void check_say(const uint8_t *s, size_t len) { DWORD n; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), s, (DWORD)len, &n, NULL); ExitProcess(0); }

uint32_t check_on_disk(const uint8_t *name, size_t len) {
    Panel p = { 0 };
    wchar_t home[MAX_PATH] = L"", me[MAX_PATH];
    GetEnvironmentVariableW(L"LOCALAPPDATA", home, MAX_PATH);
    GetModuleFileNameW(NULL, me, MAX_PATH);
    wf_name_profile(&p, (const char *)name, len);
    wchar_t *at = wf_join(home, L"\\webferatu\\", wcsrchr(me, '\\') + 1, L"\\panels\\EBWebView\\WV2Profile_", p.profile, NULL);
    uint32_t there = GetFileAttributesW(at) != INVALID_FILE_ATTRIBUTES;
    free(at);
    return there;
}

// Parts of this program in a second one, which writes into a file of the folder.
static HANDLE part, part_out;
static wchar_t part_file[MAX_PATH];
uint32_t check_part(const uint8_t *folder, size_t len, const uint8_t *name, size_t name_len) {
    wchar_t me[MAX_PATH], other[MAX_PATH + 20], line[3 * MAX_PATH], *f = wf_wide((const char *)folder, len), *n = wf_wide((const char *)name, name_len);
    SECURITY_ATTRIBUTES given = { sizeof given, NULL, TRUE };
    PROCESS_INFORMATION p = { 0 };
    GetModuleFileNameW(NULL, me, MAX_PATH);
    // The browser has a folder for each name of a program: so the two share none.
    wcscpy(other, me);
    wcscpy(wcsrchr(other, '\\') + 1, L"webferatu-beside.exe");
    if (!CopyFileW(me, other, FALSE)) { free(f); free(n); return 0; }
    swprintf(line, 3 * MAX_PATH, L"\"%ls\" \"%ls\" %ls", other, f, n);
    swprintf(part_file, MAX_PATH, L"%ls\\beside.txt", f);
    free(f); free(n);
    part_out = CreateFileW(part_file, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &given, CREATE_ALWAYS, 0, NULL);
    STARTUPINFOW s = { .cb = sizeof s, .dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW, .wShowWindow = SW_SHOWNOACTIVATE, .hStdOutput = part_out, .hStdError = part_out };
    if (part_out == INVALID_HANDLE_VALUE || !CreateProcessW(NULL, line, NULL, NULL, TRUE, 0, NULL, NULL, &s, &p)) return 0;
    CloseHandle(p.hThread);
    part = p.hProcess;
    return 1;
}
// 0 while it runs, 1 when all was right, 2 when not.
uint32_t check_part_ended(void) {
    DWORD how = 1;
    if (!part || !WaitForSingleObject(part, 0)) {
        if (part) GetExitCodeProcess(part, &how);
        FILE *f = _wfopen(part_file, L"rb");
        for (int c; f && (c = fgetc(f)) != EOF;) fputc(c, stderr);
        if (f) fclose(f);
        return how ? 2 : 1;
    }
    return 0;
}
