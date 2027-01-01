// Looks into pictures, and at the widgets that nobody sees.
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <dlfcn.h>
#include <libproc.h>
#include <signal.h>
#include <stdint.h>

@interface WFSlot : NSView
@property (nonatomic) WKWebView *page;
@end
extern NSArray<WFSlot *> *wf_slots(uint64_t window);
extern void *blood_mac_nswindow(uint64_t host);
WKWebView *check_page(uint64_t h);

static WFSlot *unseen(uint64_t window) { return wf_slots(window ^ 1ull << 63).firstObject; }
uint32_t check_unseen(uint64_t window) { @autoreleasepool { return (uint32_t)wf_slots(window ^ 1ull << 63).count; } }
uint32_t check_unseen_process(uint64_t window) { @autoreleasepool { WFSlot *s = unseen(window); return s ? [[s.page valueForKey:@"_webProcessIdentifier"] unsignedIntValue] : 0; } }

uint32_t check_kill_unseen(uint64_t window) { uint32_t p = check_unseen_process(window); return p && !kill((pid_t)p, SIGKILL); }

// The memory of a process now, in MB.
uint32_t check_footprint(uint32_t pid) {
    struct rusage_info_v4 i;
    return pid && !proc_pid_rusage((int)pid, RUSAGE_INFO_V4, (rusage_info_t *)&i) ? (uint32_t)(i.ri_phys_footprint >> 20) : 0;
}

// The windows of pictures that are not closed.
uint32_t check_rooms(void) { @autoreleasepool { uint32_t n = 0; for (NSWindow *w in NSApp.windows) n += [w.className isEqual:@"WFRoom"]; return n; } }

// Is a window of this program on the screen?
uint32_t check_on_screen(void) { @autoreleasepool {
    NSArray *all = CFBridgingRelease(CGWindowListCopyWindowInfo(kCGWindowListOptionAll, kCGNullWindowID));
    for (NSDictionary *w in all) if ([w[(id)kCGWindowOwnerPID] intValue] == getpid() && [w[(id)kCGWindowIsOnscreen] boolValue]) return 1;
    return 0;
} }

typedef struct { size_t w, h; } Size2;
static NSData *pixels(CGImageRef i, Size2 *size) {
    *size = (Size2){ CGImageGetWidth(i), CGImageGetHeight(i) };
    NSMutableData *d = [NSMutableData dataWithLength:size->w * size->h * 4];
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef c = CGBitmapContextCreate(d.mutableBytes, size->w, size->h, 8, size->w * 4, space, (uint32_t)kCGImageAlphaNoneSkipLast);
    CGContextDrawImage(c, CGRectMake(0, 0, size->w, size->h), i);
    CGContextRelease(c); CGColorSpaceRelease(space);
    return d;
}
static CGImageRef image(const uint8_t *png, size_t len) {
    return [[[NSBitmapImageRep alloc] initWithData:[NSData dataWithBytes:png length:len]] CGImage];
}

// 0xRRGGBB, or 1 << 24 when there is no such pixel.
uint32_t check_pixel(const uint8_t *png, size_t len, uint32_t x, uint32_t y) { @autoreleasepool {
    CGImageRef i = image(png, len); Size2 s;
    if (!i) return 1 << 24;
    const uint8_t *p = pixels(i, &s).bytes;
    return x < s.w && y < s.h ? (uint32_t)(p[(y * s.w + x) * 4] << 16 | p[(y * s.w + x) * 4 + 1] << 8 | p[(y * s.w + x) * 4 + 2]) : 1 << 24;
} }

static float unlike(CGImageRef a, CGImageRef b, uint32_t more) {
    Size2 s, t;
    if (!a || !b) return 100;
    NSData *x = pixels(a, &s), *y = pixels(b, &t);
    if (s.w != t.w || s.h != t.h) { fprintf(stderr, "       %zu x %zu and %zu x %zu\n", s.w, s.h, t.w, t.h); return 100; }
    const uint8_t *p = x.bytes, *q = y.bytes; size_t n = 0; int most = 0;
    for (size_t i = 0; i < s.w * s.h; i++) {
        int d = 0;
        for (int k = 0; k < 3; k++) d = MAX(d, abs(p[i * 4 + k] - q[i * 4 + k]));
        n += d > (int)more; most = MAX(most, d);
    }
    fprintf(stderr, "       %zu of %zu pixels differ by more than %u of 255, the most by %d\n", n, s.w * s.h, more, most);
    return 100.0f * n / (s.w * s.h);
}
// The percentage of pixels that differ by `more` of 255 in a color.
float check_unlike(const uint8_t *a, size_t la, const uint8_t *b, size_t lb, uint32_t more) { @autoreleasepool { return unlike(image(a, la), image(b, lb), more); } }

// The same, with what the screen shows of the first widget.
float check_unlike_screen(uint64_t h, const uint8_t *png, size_t len, uint32_t more) { @autoreleasepool {
    CGImageRef (*take)(CGRect, uint32_t, uint32_t, uint32_t) = dlsym(RTLD_DEFAULT, "CGWindowListCreateImage");
    NSWindow *w = (__bridge NSWindow *)blood_mac_nswindow(h);
    CGImageRef all = take ? take(CGRectNull, 1u << 3, (uint32_t)w.windowNumber, 1u | 1u << 3) : NULL;
    if (!all) return 100;
    NSView *box = check_page(h).superview;
    NSRect r = [box convertRect:box.bounds toView:nil];
    double k = w.backingScaleFactor;
    CGImageRef part = CGImageCreateWithImageInRect(all, CGRectMake(NSMinX(r) * k, (NSHeight(w.frame) - NSMaxY(r)) * k, NSWidth(r) * k, NSHeight(r) * k));
    float n = unlike(part, image(png, len), more);
    CGImageRelease(part); CGImageRelease(all);
    return n;
} }
