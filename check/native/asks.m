// For the questions of a page: a folder of its own, a server that proves itself with a certificate nobody knows, and how long the library waits for an answer.
#import <Foundation/Foundation.h>
#include <stdint.h>
#include <sys/xattr.h>
#include <unistd.h>

extern double wf_patience;
void check_patience(float seconds) { wf_patience = seconds; }

static NSString *folder;
static NSString *text(const uint8_t *s, size_t len) { return [[NSString alloc] initWithBytes:s length:len encoding:NSUTF8StringEncoding]; }
uint32_t check_folder(uint8_t *out, size_t len) { @autoreleasepool {
    char at[1024]; snprintf(at, sizeof at, "%swebferatu-asks.XXXXXX", NSTemporaryDirectory().fileSystemRepresentation);
    if (!folder) { if (!mkdtemp(at)) return 0; folder = @(at); }
    for (NSString *f in @[@"one", @"two"]) [f writeToFile:[folder stringByAppendingFormat:@"/%@.txt", f] atomically:NO encoding:NSUTF8StringEncoding error:nil];
    symlink("led", [folder stringByAppendingString:@"/link"].fileSystemRepresentation);
    NSData *d = [folder dataUsingEncoding:NSUTF8StringEncoding];
    [d getBytes:out length:MIN(len, d.length)];
    return (uint32_t)MIN(len, d.length);
} }
// -1: nothing there. Else the bytes, and 1e9 more when macOS knows that it is from the web.
float check_file(const uint8_t *path, size_t len) { @autoreleasepool {
    NSDictionary *d = [NSFileManager.defaultManager attributesOfItemAtPath:text(path, len) error:nil];
    return !d ? -1 : (float)d.fileSize + (getxattr(text(path, len).fileSystemRepresentation, "com.apple.quarantine", NULL, 0, 0, 0) > 0 ? 1e6f : 0);
} }

static NSTask *server;
static NSString *const SERVER = @"import http.server as h,os,ssl,sys,threading\n"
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
// It ends with this program. 0: not running.
uint32_t check_safe_site(void) { @autoreleasepool {
    NSTask *make = [NSTask new]; make.launchPath = @"/usr/bin/openssl"; make.currentDirectoryPath = folder;
    make.arguments = @[@"req", @"-x509", @"-newkey", @"rsa:2048", @"-nodes", @"-days", @"2", @"-subj", @"/CN=nobody", @"-keyout", @"key", @"-out", @"cert"];
    make.standardError = NSFileHandle.fileHandleWithNullDevice;
    if (![make launchAndReturnError:nil]) return 0;
    [make waitUntilExit];
    server = [NSTask new]; server.launchPath = @"/usr/bin/python3"; server.currentDirectoryPath = folder; server.arguments = @[@"-c", SERVER];
    NSPipe *in = [NSPipe pipe], *out = [NSPipe pipe]; server.standardInput = in; server.standardOutput = out;
    if (![server launchAndReturnError:nil]) return 0;
    return (uint32_t)[[NSString alloc] initWithData:out.fileHandleForReading.availableData encoding:NSUTF8StringEncoding].intValue;
} }
// How many files are left besides those of the check itself.
uint32_t check_folder_ends(void) { @autoreleasepool {
    [server terminate]; server = nil;
    uint32_t more = 0;
    for (NSString *f in [NSFileManager.defaultManager contentsOfDirectoryAtPath:folder error:nil]) if (![@[@"one.txt", @"two.txt", @"link", @"key", @"cert"] containsObject:f]) more++;
    [NSFileManager.defaultManager removeItemAtPath:folder error:nil];
    folder = nil;
    return more;
} }
