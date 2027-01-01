// What the check compares with: a web view without guards, a proxy for all web views, and what is still in memory.
#import <AppKit/AppKit.h>
#import <Network/Network.h>
#import <WebKit/WebKit.h>
#include <mach/mach.h>
#include <objc/runtime.h>
#include <stdint.h>

extern void *blood_mac_nswindow(uint64_t host);
uint32_t check_proxy_port(void);
// Those of the pictures: nobody sees them.
extern NSArray<NSView *> *wf_slots(uint64_t window);

@interface CKPlain : NSObject <WKScriptMessageHandler> @end
static NSMutableString *said;
@implementation CKPlain
- (void)userContentController:(WKUserContentController *)c didReceiveScriptMessage:(WKScriptMessage *)m { [said appendFormat:@"%@ ", m.body]; }
@end

// `file`: the page is a file and may read all files.
void check_plain(const uint8_t *html, size_t len, uint32_t file) { @autoreleasepool {
    static WKWebView *plain;
    if (!said) said = [NSMutableString new];
    WKWebViewConfiguration *c = [WKWebViewConfiguration new];
    c.websiteDataStore = WKWebsiteDataStore.nonPersistentDataStore;
    [c.userContentController addScriptMessageHandler:[CKPlain new] name:@"plain"];
    plain = [[WKWebView alloc] initWithFrame:NSMakeRect(0, 0, 400, 300) configuration:c];
    NSData *page = [NSData dataWithBytes:html length:len];
    if (!file) { [plain loadHTMLString:[[NSString alloc] initWithData:page encoding:NSUTF8StringEncoding] baseURL:nil]; return; }
    NSURL *at = [[NSURL fileURLWithPath:NSTemporaryDirectory()] URLByAppendingPathComponent:@"webferatu-check.html"];
    [page writeToURL:at atomically:YES];
    [plain loadFileURL:at allowingReadAccessToURL:[NSURL fileURLWithPath:@"/"]];
} }
uint32_t check_said(uint8_t *out, size_t len) { @autoreleasepool {
    NSData *d = [said dataUsingEncoding:NSUTF8StringEncoding];
    size_t n = MIN(d.length, len);
    [d getBytes:out length:n];
    return (uint32_t)n;
} }

static uint32_t proxy;
static id (*private_store)(id, SEL);
static id store_with_proxy(id k, SEL s) {
    WKWebsiteDataStore *d = private_store(k, s);
    if (proxy) d.proxyConfigurations = @[nw_proxy_config_create_http_connect(nw_endpoint_create_host("127.0.0.1", [NSString stringWithFormat:@"%u", proxy].UTF8String), NULL)];
    return d;
}
void check_proxy(uint32_t on) { @autoreleasepool {
    if (!private_store) private_store = (id (*)(id, SEL))method_setImplementation(class_getClassMethod(WKWebsiteDataStore.class, @selector(nonPersistentDataStore)), (IMP)store_with_proxy);
    proxy = on ? check_proxy_port() : 0;
} }

static NSHashTable *watched;
static void watch(NSView *v) {
    if ([v isKindOfClass:WKWebView.class]) [watched addObject:v];
    for (NSView *x in v.subviews) watch(x);
}
void check_watch(uint64_t window) { @autoreleasepool {
    if (!watched) watched = [NSHashTable weakObjectsHashTable];
    watch(((__bridge NSWindow *)blood_mac_nswindow(window)).contentView);
    for (NSView *v in wf_slots(window ^ 1ull << 63)) watch(v);
} }
uint32_t check_living(void) { @autoreleasepool { return (uint32_t)watched.allObjects.count; } }

// The most this program has used until now.
uint32_t check_megabytes(void) {
    task_vm_info_data_t i; mach_msg_type_number_t c = TASK_VM_INFO_COUNT;
    return task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&i, &c) ? 0 : (uint32_t)(i.ledger_phys_footprint_peak >> 20);
}
