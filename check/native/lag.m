// Records each refresh of our own window while it is scrolled and resized, and reads from it where the page of Blood and the widget stand.
// Both show the same ruler: rows of 40 points with their number in 8 bars. Recording a window of the own process needs no permission.
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <mach/mach_time.h>
#include <math.h>
#include <sys/event.h>
#include <sys/sysctl.h>

extern void *blood_mac_nswindow(uint64_t host);
extern void check_wheel(uint64_t h, float x, float y, int32_t right, int32_t down, uint32_t phase);

typedef struct { double at; float blood, web; } Shot;
typedef struct { double from, to, step; } Part;
enum { MANY = 20000, ROW = 40, BLOOD_X = 20, WEB_X = 52, BAR = 4 };
static Shot shots[MANY]; static _Atomic int shot_count;
static Part parts[64]; static int part_count;
static double turns[MANY]; static int turn_count;
static double began, ended; static bool scrolling; static uint64_t drawn;
static uint64_t host; static NSWindow *win; static double scale, tick; static bool with_widget;
static SCStream *stream; static id sink;
static _Atomic uint32_t result;

static double seconds(uint64_t t) { static mach_timebase_info_data_t b; if (!b.denom) mach_timebase_info(&b); return (double)t * b.numer / b.denom / 1e9; }
static double now(void) { return seconds(mach_absolute_time()); }
static void nap(double s) { [NSThread sleepForTimeInterval:s]; }
static void until(double t) {
    static int queue; if (!queue) queue = kqueue();
    if (t <= now()) return;
    struct kevent64_s timer, done; mach_timebase_info_data_t b; mach_timebase_info(&b);
    EV_SET64(&timer, 1, EVFILT_TIMER, EV_ADD | EV_ONESHOT, NOTE_ABSOLUTE | NOTE_MACHTIME | NOTE_CRITICAL, (int64_t)(t * 1e9 * b.denom / b.numer), 0, 0, 0);
    kevent64(queue, &timer, 1, &done, 1, 0, NULL);
}
static void on_main(void (^f)(void)) { dispatch_sync(dispatch_get_main_queue(), f); }
static int by_size(const void *a, const void *b) { double d = *(const double *)a - *(const double *)b; return d < 0 ? -1 : d > 0; }

// The number of a row, or -1 between two rows and on anything else.
static int row_at(const uint8_t *line, int x) {
    int code = 0;
    for (int b = 0; b < 8; b++) {
        int light = line[(int)((x + b * BAR + BAR / 2) * scale) * 4 + 1];
        if (light > 200) code |= 1 << b; else if (light > 55) return -1;
    }
    return code == 255 ? -1 : code;
}
// Where row 0 stands, from the top of the window: the middle of what the whole rows say.
static float ruler(const uint8_t *px, size_t stride, int height, int x) {
    double found[64]; int n = 0, start = -1, last = -1, whole = (int)(ROW * scale);
    for (int y = 0; y <= height; y++) {
        int code = y < height ? row_at(px + (size_t)y * stride, x) : -1;
        if (code == last) continue;
        if (last >= 0 && start > 0 && y - start == whole && n < 64) found[n++] = start / scale - (last >> 1) * ROW;
        start = y; last = code;
    }
    if (!n) return NAN;
    qsort(found, (size_t)n, sizeof *found, by_size);
    return (float)found[n / 2];
}

@interface CKSink : NSObject <SCStreamOutput> @end
@implementation CKSink
- (void)stream:(SCStream *)s didOutputSampleBuffer:(CMSampleBufferRef)b ofType:(SCStreamOutputType)t {
    CVImageBufferRef img = CMSampleBufferGetImageBuffer(b);
    NSDictionary *info = ((__bridge NSArray *)CMSampleBufferGetSampleAttachmentsArray(b, false)).firstObject;
    if (!img || [info[SCStreamFrameInfoStatus] intValue] != SCFrameStatusComplete || shot_count >= MANY) return;
    CVPixelBufferLockBaseAddress(img, kCVPixelBufferLock_ReadOnly);
    const uint8_t *px = CVPixelBufferGetBaseAddress(img); size_t stride = CVPixelBufferGetBytesPerRow(img); int h = (int)CVPixelBufferGetHeight(img);
    shots[shot_count] = (Shot){ seconds([info[SCStreamFrameInfoDisplayTime] unsignedLongLongValue]), ruler(px, stride, h, BLOOD_X), ruler(px, stride, h, WEB_X) };
    CVPixelBufferUnlockBaseAddress(img, kCVPixelBufferLock_ReadOnly);
    shot_count++;
}
@end

static bool record(void) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0); __block bool ok = false;
    [SCShareableContent getCurrentProcessShareableContentWithCompletionHandler:^(SCShareableContent *c, NSError *e) {
        SCWindow *mine = nil;
        for (SCWindow *w in c.windows) if (w.windowID == (CGWindowID)win.windowNumber) mine = w;
        if (!mine) { dispatch_semaphore_signal(done); return; }
        SCStreamConfiguration *k = [SCStreamConfiguration new];
        k.width = (size_t)(mine.frame.size.width * scale); k.height = (size_t)(mine.frame.size.height * scale);
        k.minimumFrameInterval = kCMTimeZero; k.queueDepth = 8; k.showsCursor = NO; k.pixelFormat = kCVPixelFormatType_32BGRA; k.ignoreShadowsSingleWindow = YES;
        stream = [[SCStream alloc] initWithFilter:[[SCContentFilter alloc] initWithDesktopIndependentWindow:mine] configuration:k delegate:nil];
        sink = [CKSink new];
        [stream addStreamOutput:sink type:SCStreamOutputTypeScreen sampleHandlerQueue:dispatch_queue_create("check.lag", DISPATCH_QUEUE_SERIAL) error:nil];
        [stream startCaptureWithCompletionHandler:^(NSError *x) { ok = !x; dispatch_semaphore_signal(done); }];
    }];
    dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    return ok;
}

// The events come a little slower than the refreshes, so they meet each point of a refresh in turn.
static void scroll(double secs, double (^step)(double)) {
    double start = now() + 0.02, at = start; int i = 0;
    parts[part_count] = (Part){ start, start + secs, fabs(step(0)) };
    scrolling = true;
    for (; at < start + secs; at = start + tick * 1.014 * ++i) {
        until(at);
        int down = (int)lround(step(at - start));
        if (down) check_wheel(host, 36, 350, 0, down, i ? 2 : 1);
    }
    check_wheel(host, 36, 350, 0, 0, 4);
    nap(0.05);
    scrolling = false;
    part_count++;
    nap(0.25);
}

// Drags the corner of the window with the mouse events of a person. False when macOS did not take them for that.
static void drag(NSEventType t, NSPoint screen) {
    NSPoint at = NSMakePoint(screen.x - NSMinX(win.frame), screen.y - NSMinY(win.frame));
    [NSApp postEvent:[NSEvent mouseEventWithType:t location:at modifierFlags:0 timestamp:now() windowNumber:win.windowNumber context:nil eventNumber:1 clickCount:1 pressure:t == NSEventTypeLeftMouseUp ? 0 : 1] atStart:NO];
}
static bool resize(double secs) {
    __block NSRect f; on_main(^{ f = win.frame; });
    NSPoint corner = NSMakePoint(NSMaxX(f) - 2, NSMinY(f) + 2);
    drag(NSEventTypeLeftMouseDown, corner);
    nap(0.05);
    double start = now(), at = start; int i = 0;
    for (; at < start + secs; at = start + tick * 1.014 * ++i) {
        until(at);
        double k = 0.5 - 0.5 * cos((at - start) * 2 * M_PI / 1.5);
        drag(NSEventTypeLeftMouseDragged, NSMakePoint(corner.x - 300 * k, corner.y + 200 * k));
    }
    bool live = win.inLiveResize;
    drag(NSEventTypeLeftMouseUp, corner);
    nap(0.1);
    return live;
}

// The same with another end, for a check that looks at the window after it.
void check_drag(uint64_t window, float right, float down) {
    win = (__bridge NSWindow *)blood_mac_nswindow(window);
    [NSThread detachNewThreadWithBlock:^{
        __block NSRect f; on_main(^{ f = win.frame; });
        NSPoint corner = NSMakePoint(NSMaxX(f) - 2, NSMinY(f) + 2);
        drag(NSEventTypeLeftMouseDown, corner);
        nap(0.05);
        for (int i = 0; i <= 20; i++) { drag(NSEventTypeLeftMouseDragged, NSMakePoint(corner.x + right * i / 20, corner.y - down * i / 20)); nap(0.016); }
        drag(NSEventTypeLeftMouseUp, NSMakePoint(corner.x + right, corner.y - down));
    }];
}

typedef struct { int moved, beside, first, first_beside, steps, missed; double worst; } Sum;
static void add(Sum *s, double from, double to, double start, double step) {
    for (int i = 1; i < shot_count; i++) {
        Shot a = shots[i - 1], b = shots[i];
        if (b.at < from || b.at > to || isnan(b.blood) || isnan(a.blood)) continue;
        double by = fabs(b.blood - a.blood), off = fabs(b.blood - b.web);
        if (step > 0 && by > 0.4) { int k = (int)lround(by / step); s->steps += k; s->missed += k > 1 ? k - 1 : 0; }
        // A resize counts each refresh: there the place can stay while the widget moves.
        if (!with_widget || isnan(b.web) || (step >= 0 && by <= 0.4 && fabs(b.web - a.web) <= 0.4)) continue;
        bool first = b.at - start < 0.1;
        s->moved++; s->first += first; s->worst = fmax(s->worst, off);
        if (off > 0.6) { s->beside++; s->first_beside += first; }
    }
}

static void tell(const char *what, Sum s) {
    if (!with_widget) return;
    printf("%-10s beside its place in %d of %d refreshes, at most %.0f points", what, s.beside, s.moved, s.worst);
    if (s.first) printf(". In the first 100 ms: %d of %d", s.first_beside, s.first);
    printf("\n");
}

// `result` is read by a loop that sleeps until an event comes.
static void end(uint32_t how) { result = how; check_wheel(host, 36, 350, 0, 0, 4); }

static void plan(void) { @autoreleasepool {
    nap(0.8);
    __block bool seen; on_main(^{ seen = win.occlusionState & NSWindowOcclusionStateVisible; });
    if (!seen || !record()) { printf("not valid: %s\n", seen ? "the window cannot be recorded (macOS 14.4 or later can)" : "the window cannot be seen"); end(2); return; }
    nap(0.3);
    int steady = part_count;
    scroll(3, ^(double t) { return t < 1.5 ? 8.0 : -8.0; });
    scroll(1.5, ^(double t) { return t < 0.75 ? 30.0 : -30.0; });
    int start = part_count; bool live = true; Sum all = {0}, even = {0}, size = {0};
    if (with_widget) {
        // Into parts of the page that were never on the screen, each second time after a rest. Then back in two throws.
        for (int i = 0; i < 8; i++) { scroll(0.2, ^(double t) { return 45.0; }); nap(i & 1 ? 1.1 : 0.02 * i); }
        for (int i = 0; i < 2; i++) scroll(1.2, ^(double t) { return -150 * exp(-t / 0.35); });
        double from = now(); live = resize(3); add(&size, from, now(), -1, -1);
    }
    [stream stopCaptureWithCompletionHandler:nil];
    nap(0.2);
    for (int i = steady; i < part_count; i++) add(&all, parts[i].from, parts[i].to + 0.05, parts[i].from, 0);
    for (int i = steady; i < start; i++) add(&even, parts[i].from, parts[i].to, parts[i].from, parts[i].step);
    int frames = turn_count; qsort(turns, (size_t)frames, sizeof *turns, by_size);
    __block bool still; on_main(^{ still = win.occlusionState & NSWindowOcclusionStateVisible; });
    if (!still || !live || even.steps < 200 || !frames) { printf("not valid: %d steps seen%s\n", even.steps, live ? "" : ", no resize"); end(2); return; }
    tell("scroll:", all); tell("resize:", size);
    const char *kind = with_widget ? "with a widget" : "without a widget";
    printf("page %s: %d of %d steps of the scroll missed. Main thread for each frame: half under %.2f ms, 99 of 100 under %.2f ms\n", kind, even.missed, even.steps, turns[frames / 2], turns[frames * 99 / 100]);
    printf("LAG\t%d\t%d\t%d\t%d\t%d\t%.1f\t%d\t%d\t%.1f\t%d\t%d\t%d\t%.3f\t%.3f\n", with_widget, all.beside, all.moved, all.first_beside, all.first, all.worst, size.beside, size.moved, size.worst, even.missed, even.steps, frames, turns[frames / 2], turns[frames * 99 / 100]);
    end(1);
} }

// Measures one page. `check_lag_done` gives 0 until it is over, then 1, or 2 when it is not valid.
void check_lag(uint64_t window, uint32_t widget) {
    host = window; win = (__bridge NSWindow *)blood_mac_nswindow(window); with_widget = widget;
    scale = win.backingScaleFactor; tick = 1.0 / (double)win.screen.maximumFramesPerSecond;
    shot_count = 0; part_count = 0; turn_count = 0; result = 0;
    static CFRunLoopObserverRef o;
    if (!o) {
        setvbuf(stdout, NULL, _IOLBF, 0);
        char chip[128] = ""; size_t len = sizeof chip; sysctlbyname("machdep.cpu.brand_string", chip, &len, NULL, 0);
        printf("%s, macOS %s, %.0f pictures a second\n", chip, NSProcessInfo.processInfo.operatingSystemVersionString.UTF8String, 1 / tick);
        // No other app can hide the window, and none loses its place in front.
        win.level = NSFloatingWindowLevel; win.collectionBehavior |= NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary;
        [win orderFrontRegardless];
        o = CFRunLoopObserverCreateWithHandler(NULL, kCFRunLoopEntry | kCFRunLoopBeforeTimers, true, -2000000, ^(CFRunLoopObserverRef x, CFRunLoopActivity a) { if (!ended) ended = now(); });
        CFRunLoopAddObserver(CFRunLoopGetMain(), o, kCFRunLoopCommonModes);
    }
    [NSThread detachNewThreadWithBlock:^{ plan(); }];
}
uint32_t check_lag_done(void) { return result; }

// Called when a turn of the loop is over. A frame is drawn from here until the loop waits for input.
void check_lag_turn(uint64_t frames) {
    double t = now();
    if (scrolling && frames != drawn && began && turn_count < MANY) turns[turn_count++] = ((ended ?: t) - began) * 1e3;
    drawn = frames; began = t; ended = 0;
}
