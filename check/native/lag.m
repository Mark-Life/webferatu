// Records each refresh of our own window while it is scrolled and resized, and reads from it where the page of Blood and the widget stand.
// Both show the same ruler: rows of 40 points with their number in 8 bars. Recording a window of the own process needs no permission.
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <mach/mach_time.h>
#include <time.h>
#include <math.h>
#include <sys/event.h>
#include <sys/sysctl.h>
#include <objc/runtime.h>

extern void *blood_mac_nswindow(uint64_t host);
typedef struct { int pages; double megabytes, app, seconds; } Cost;
extern Cost check_cost(void);
extern void check_wheel(uint64_t h, float x, float y, int32_t right, int32_t down, uint32_t phase);

enum { MANY = 8000, ROW = 40, ROWS = 128, BLOOD_X = 20, EDGE_X = 52, EDGE = 8, WEB_X = EDGE_X + EDGE, BAR = 4, GRAY = 10 };
// `blood`, `web`: where the rows of the ruler stand, or NAN. `left` to `bottom`: how much too wide the red edge around a widget is. `side`: the same for a panel, on its left. `red`: where the edge of the widget ends on the right.
typedef struct { double at; float blood[ROWS], web[ROWS], left, right, top, bottom, side, red; } Shot;
typedef struct { double from, to, step; bool single; } Part;
static Shot *shots; static _Atomic int shot_count;
static Part parts[128]; static int part_count;
static double turns[MANY], work[MANY]; static int turn_count, turn_part[MANY];
static double began, ended, work_began, work_ended; static bool scrolling, panel; static uint64_t drawn;
// When each step of the wheel was sent, and how far all steps of its scroll go then.
static struct { double at, sum; int part; } sent[MANY]; static int sent_count;
static uint64_t host; static NSWindow *win; static double scale, tick; static NSString *part;
static SCStream *stream; static id sink;
static _Atomic uint32_t result;

static double seconds(uint64_t t) { static mach_timebase_info_data_t b; if (!b.denom) mach_timebase_info(&b); return (double)t * b.numer / b.denom / 1e9; }
static double now(void) { return seconds(mach_absolute_time()); }
// Without the time it sleeps.
static double worked(void) { return clock_gettime_nsec_np(CLOCK_THREAD_CPUTIME_ID) / 1e9; }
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
// The top of each row that is whole on the picture.
static void ruler(const uint8_t *px, size_t stride, int height, int x, float *rows) {
    int start = -1, last = -1, whole = (int)(ROW * scale);
    for (int k = 0; k < ROWS; k++) rows[k] = NAN;
    for (int y = 0; y <= height; y++) {
        int code = y < height ? row_at(px + (size_t)y * stride, x) : -1;
        if (code == last) continue;
        if (last >= 0 && start > 0 && y - start == whole) rows[last >> 1] = (float)(start / scale);
        start = y; last = code;
    }
}

static bool red(const uint8_t *p) { return p[2] > 180 && p[1] < 100 && p[0] < 100; }
static bool page(const uint8_t *p) { return abs(p[0] - 128) < 25 && abs(p[1] - 128) < 25 && abs(p[2] - 128) < 25; }
// The red edge is 8 points wide where the widget is exact. Missing on the side: the widget covers it.
static void edges(const uint8_t *px, size_t stride, int width, int height, Shot *s) {
    s->left = s->right = s->top = s->bottom = s->side = s->red = NAN;
    int at = -1; for (int k = 0; k < ROWS; k++) if (!isnan(s->blood[k])) at = (int)((s->blood[k] + ROW / 2) * scale);
    if (at >= 0 && at < height) {
        const uint8_t *line = px + (size_t)at * stride; int x = (int)(EDGE_X * scale), n = 0;
        while (x + n < width && red(line + (x + n) * 4)) n++;
        s->left = (float)(n / scale - EDGE);
        // The gray between the widget and what stands right of it. Letters in a panel have gray points too, but never so many in a row.
        int gray = 0; x = width - 1;
        while (x > 0 && (gray < GRAY * scale || page(line + x * 4))) { gray = page(line + x * 4) ? gray + 1 : 0; x--; }
        for (n = 0; x + 1 + gray + n < width && red(line + (x + 1 + gray + n) * 4);) n++;
        s->side = (float)(n / scale - EDGE);
        n = 0; while (x - n > 0 && red(line + (x - n) * 4)) n++;
        s->red = (float)(x / scale); s->right = (float)(n / scale - EDGE);
    }
    size_t column = (size_t)((WEB_X + 250) * scale) * 4;
    for (int y = 1; y < height; y++) {
        const uint8_t *p = px + (size_t)y * stride + column;
        if (!red(p) || red(p - stride)) continue;
        int n = 1; while (y + n < height && red(p + (size_t)n * stride)) n++;
        if (y + n >= height) break;
        float off = (float)(n / scale - EDGE);
        bool above = page(p - stride), below = page(p + (size_t)n * stride);
        // Neither the widget nor the page on the other side: the end of the window cuts it.
        const uint8_t *other = above ? p + (size_t)n * stride : p - stride;
        if (above != below && other[0] < 200) { y += n; continue; }
        if (above) s->top = isnan(s->top) ? off : fmaxf(s->top, fabsf(off));
        else if (below) s->bottom = isnan(s->bottom) ? off : fmaxf(s->bottom, fabsf(off));
        y += n;
    }
}

@interface CKSink : NSObject <SCStreamOutput> @end
@implementation CKSink
- (void)stream:(SCStream *)s didOutputSampleBuffer:(CMSampleBufferRef)b ofType:(SCStreamOutputType)t {
    CVImageBufferRef img = CMSampleBufferGetImageBuffer(b);
    NSDictionary *info = ((__bridge NSArray *)CMSampleBufferGetSampleAttachmentsArray(b, false)).firstObject;
    if (!img || [info[SCStreamFrameInfoStatus] intValue] != SCFrameStatusComplete || shot_count >= MANY) return;
    CVPixelBufferLockBaseAddress(img, kCVPixelBufferLock_ReadOnly);
    const uint8_t *px = CVPixelBufferGetBaseAddress(img); size_t stride = CVPixelBufferGetBytesPerRow(img); int h = (int)CVPixelBufferGetHeight(img);
    Shot *r = &shots[shot_count];
    r->at = seconds([info[SCStreamFrameInfoDisplayTime] unsignedLongLongValue]);
    ruler(px, stride, h, BLOOD_X, r->blood); ruler(px, stride, h, WEB_X, r->web);
    for (int k = 0; k < ROWS; k++) r->web[k] -= EDGE;
    edges(px, stride, (int)CVPixelBufferGetWidth(img), h, r);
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
    double start = now() + 0.02, at = start, sum = 0; int i = 0;
    parts[part_count] = (Part){ start, start + secs, fabs(step(0)), false };
    scrolling = true;
    for (; at < start + secs; at = start + tick * 1.014 * ++i) {
        until(at);
        int down = (int)lround(step(at - start));
        if (!down) continue;
        sum += down;
        if (sent_count < MANY) { sent[sent_count].at = now(); sent[sent_count].part = part_count; sent[sent_count++].sum = sum; }
        check_wheel(host, 36, 350, 0, down, i ? 2 : 1);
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

// One turn of a mouse wheel at a time, at any point of a refresh.
static void single(int count, int down) {
    double start = now();
    scrolling = true;
    for (int i = 0; i < count; i++) {
        int by = i < count / 2 ? down : -down;
        check_wheel(host, 36, 350, 0, by, 1); check_wheel(host, 36, 350, 0, 0, 4);
        nap(0.0531 + 0.0137 * (i % 5));
    }
    scrolling = false;
    parts[part_count++] = (Part){ start, now(), 0, true };
}

// How far the page moved since the picture before, from a row that both show. 0 when none is.
static double moved(const float *a, const float *b) { for (int k = 0; k < ROWS; k++) if (!isnan(a[k]) && !isnan(b[k])) return b[k] - a[k]; return 0; }
// `hole`: a widget in it has nothing to show yet, so its red edge says nothing.
static double off(const Shot *s, bool hole) {
    double most = 0; int both = 0, blood = 0;
    for (int k = 0; k < ROWS; k++) { blood += !isnan(s->blood[k]); if (!isnan(s->blood[k]) && !isnan(s->web[k])) { both++; most = fmax(most, fabsf(s->blood[k] - s->web[k])); } }
    if (hole) return most;
    if (!both && blood > 1) most = ROW;
    for (int i = 0; i < 3; i++) { float e = i == 0 ? s->left : i == 1 ? s->top : s->bottom; if (!isnan(e)) most = fmax(most, fabsf(e)); }
    return most;
}

typedef struct { int empty, beside, seen, first_beside, first, steps, missed, narrower, narrower_off, wider, wider_off, side_off; double worst, right, side; } Sum;
// `some`: pages in it can begin while it scrolls.
static void add(Sum *s, Part p, bool drag, bool some) {
    for (int i = 1; i < shot_count; i++) {
        const Shot *a = &shots[i - 1], *b = &shots[i];
        if (b->at < p.from || b->at > p.to + (drag ? 0 : 0.05)) continue;
        double by = moved(a->blood, b->blood), web = moved(a->web, b->web);
        if (p.step > 0 && b->at <= p.to && fabs(by) > 0.4) { int k = (int)lround(fabs(by) / p.step); s->steps += k; s->missed += k > 1 ? k - 1 : 0; }
        // A drag counts each picture: there the place can stay while the widget moves.
        if (!drag && fabs(by) <= 0.4 && fabs(web) <= 0.4) continue;
        if (drag && !isnan(a->red) && !isnan(b->red) && fabsf(a->red - b->red) > 0.4) {
            bool wrong = fabsf(b->right) > 0.6;
            if (b->red < a->red) { s->narrower++; s->narrower_off += wrong; } else { s->wider++; s->wider_off += wrong; }
            s->right = fmax(s->right, fabsf(b->right));
            s->side_off += fabsf(b->side) > 0.6; s->side = fmax(s->side, fabsf(b->side));
        }
        // The ruler of the widget stands `EDGE` lower, so its last row can be below the window.
        bool hole = false;
        for (int k = 0; some && k + 1 < ROWS; k++) hole |= !isnan(b->blood[k]) && !isnan(b->blood[k + 1]) && isnan(b->web[k]);
        s->empty += hole;
        int last = 0; for (int k = 0; k < ROWS; k++) if (!isnan(b->blood[k])) last = k;
        bool no_edge = hole || (some && isnan(b->web[last]));
       
        double o = off(b, no_edge); bool first = !p.single && !drag && b->at - p.from < 0.1;
        s->seen++; s->first += first; s->worst = fmax(s->worst, o);
        if (o > 0.6) { s->beside++; s->first_beside += first; }
    }
}

// From a step of the wheel to the first picture that shows it, in ms. `first`: only the first step of each scroll.
static int delays(double *out, bool first) {
    int n = 0;
    for (int p = 0, e = 0; p < part_count; p++) {
        double sum = 0; int from = e;
        for (int i = 1; i < shot_count; i++) {
            if (shots[i].at < parts[p].from || shots[i].at > parts[p].to + 0.1) continue;
            sum += moved(shots[i - 1].blood, shots[i].blood);
            for (; e < sent_count && sent[e].part == p && sent[e].at < shots[i].at && fabs(sum) > fabs(sent[e].sum) - 1; e++) if (!first || e == from) out[n++] = (shots[i].at - sent[e].at) * 1e3;
        }
        while (e < sent_count && sent[e].part == p) e++;
    }
    qsort(out, (size_t)n, sizeof *out, by_size);
    return n;
}

// `result` is read by a loop that sleeps until an event comes.
static void end(uint32_t how) { result = how; check_wheel(host, 36, 350, 0, 0, 4); }

static void rest(const char *when) {
    Cost a = check_cost(); double from = now();
    nap(8);
    Cost b = check_cost();
    printf("%s: %d web pages, %.0f MB in all, %.0f MB of it the app. At rest %.1f %% of one processor\n", when, b.pages, b.megabytes, b.app, (b.seconds - a.seconds) / (now() - from) * 100);
    printf("COST\t%s\t%d\t%.0f\t%.0f\t%.1f\n", when, b.pages, b.megabytes, b.app, (b.seconds - a.seconds) / (now() - from) * 100);
}

static void plan(void) { @autoreleasepool {
    nap(0.8);
    __block bool seen; on_main(^{ seen = win.occlusionState & NSWindowOcclusionStateVisible; });
    if ([part isEqual:@"many"]) { nap(3); rest("opened"); }
    if (!seen || !record()) { printf("not valid: %s\n", seen ? "the window cannot be recorded (macOS 14.4 or later can)" : "the window cannot be seen"); end(2); return; }
    nap(0.3);
    bool drag = [part hasSuffix:@"drag"], bare = [part isEqual:@"bare"], many = [part isEqual:@"many"], good = true; Sum s = {0};
    if (drag) {
        if ([part isEqual:@"list-drag"]) scroll(0.3, ^(double t) { return 12.0; });
        double from = now(); good = resize(3); part_count = 0; add(&s, (Part){ from, now(), 0, false }, true, false);
    } else if (many) {
        // Through the whole chat and back as one reads it, then in throws.
        scroll(5, ^(double t) { return 30.0; }); scroll(5, ^(double t) { return -30.0; });
        for (int i = 0; i < 6; i++) scroll(1.2, ^(double t) { return (i < 3 ? 150 : -150) * exp(-t / 0.35); });
    } else if ([part hasSuffix:@"starts"]) {
        // Short scrolls after rests of 0.3 to 1.3 seconds: most errors are in the first pictures of a scroll.
        for (int i = 0; i < 40; i++) { scroll(0.2, ^(double t) { return i & 1 ? -20.0 : 20.0; }); nap(0.5 * (i / 2 % 3)); }
    } else if ([part isEqual:@"stream"]) {
        scroll(4, ^(double t) { return fmod(t, 1.5) < 0.75 ? 8.0 : -8.0; });
        single(60, 8);
    } else {
        scroll(3, ^(double t) { return t < 1.5 ? 8.0 : -8.0; });
        scroll(1.5, ^(double t) { return t < 0.75 ? 30.0 : -30.0; });
        // Into parts of the page that were never on the screen, each second time after a rest. Then back in two throws.
        for (int i = 0; i < 8 && !bare; i++) { scroll(0.2, ^(double t) { return 45.0; }); nap(i & 1 ? 1.1 : 0.02 * i); }
        for (int i = 0; i < 2 && !bare; i++) scroll(1.2, ^(double t) { return -150 * exp(-t / 0.35); });
    }
    [stream stopCaptureWithCompletionHandler:nil];
    nap(0.2);
    if (many) { nap(3); rest("scrolled"); }
    for (int i = 0; i < part_count; i++) { Part p = parts[i]; if (i > 1 || [part isEqual:@"stream"]) p.step = 0; add(&s, p, false, many || [part hasPrefix:@"list"]); }
    __block bool still; on_main(^{ still = win.occlusionState & NSWindowOcclusionStateVisible; });
    int frames = turn_count; qsort(turns, (size_t)frames, sizeof *turns, by_size);
    if (!still || !good || (drag ? s.seen < 100 : s.seen < 150)) { printf("not valid: %d pictures seen%s\n", s.seen, good ? "" : ", no resize"); end(2); return; }
    if (!bare) printf("%s: beside its place in %d of %d pictures, at most %.0f points\n", part.UTF8String, s.beside, s.seen, s.worst);
    if ([part isEqual:@"list"]) printf("  the page of a widget was not there yet in %d of %d\n", s.empty, s.seen);
    if (s.first && !bare) printf("  in the first 100 ms of a scroll: %d of %d\n", s.first_beside, s.first);
    for (int trip = 0; many && trip < 3; trip++) {
        Sum t = {0}; const char *name = (const char *[]){ "down", "up", "throws" }[trip];
        for (int i = trip; i < (trip == 2 ? part_count : trip + 1); i++) { Part p = parts[i]; if (trip == 2) p.step = 0; add(&t, p, false, true); }
        static double own[MANY]; int n = 0;
        for (int i = 0; i < turn_count; i++) if (MIN(turn_part[i], 2) == trip) own[n++] = work[i];
        qsort(own, (size_t)n, sizeof *own, by_size);
        printf("  %s: a widget was empty in %d of %d pictures, beside its place in %d. %d of %d steps missed. Work of the main thread for a frame: half under %.2f ms, 99 of 100 under %.2f ms\nTRIP\t%s\t%d\t%d\t%d\t%d\t%d\t%.1f\t%.1f\n", name, t.empty, t.seen, t.beside, t.missed, t.steps, own[n / 2], own[n * 99 / 100], name, t.empty, t.seen, t.beside, t.missed, t.steps, own[n / 2], own[n * 99 / 100]);
    }
    if (drag) printf("  right edge, at most %.0f points off: %d of %d while the window gets narrower, %d of %d while it gets wider\n", s.right, s.narrower_off, s.narrower, s.wider_off, s.wider);
    if (drag && panel) printf("  left edge of the panel, at most %.0f points off: %d of %d\nSIDE\t%d\t%d\t%.1f\n", s.side, s.side_off, s.narrower + s.wider, s.side_off, s.narrower + s.wider, s.side);
    if (!drag) printf("%s: %d of %d steps of the page missed. Main thread for each frame: half under %.2f ms, 99 of 100 under %.2f ms\n", part.UTF8String, s.missed, s.steps, turns[frames / 2], turns[frames * 99 / 100]);
    printf("LAG\t%s\t%d\t%d\t%.1f\t%d\t%d\t%d\t%d\t%d\t%d\t%.1f\t%d\t%d\t%.3f\t%.3f\t%d\n", part.UTF8String, s.beside, s.seen, s.worst, s.first_beside, s.first, s.narrower_off, s.narrower, s.wider_off, s.wider, s.right, s.missed, s.steps, drag ? 0 : turns[frames / 2], drag ? 0 : turns[frames * 99 / 100], s.empty);
    if (sent_count && [part hasSuffix:@"starts"]) {
        static double all[MANY], first[MANY]; int n = delays(all, false), m = delays(first, true);
        if (n && m) printf("  from the wheel to the picture: half under %.1f ms, 95 of 100 under %.1f ms. First step of a scroll: %.1f and %.1f ms\nDELAY\t%.1f\t%.1f\t%.1f\t%.1f\n", all[n / 2], all[n * 95 / 100], first[m / 2], first[m * 95 / 100], all[n / 2], all[n * 95 / 100], first[m / 2], first[m * 95 / 100]);
    }
    end(1);
} }

// To see that the program finds an error: each widget gets the place it should have had one step before.
static void (*stand)(id, SEL, NSRect, NSRect);
static void stand_late(id slot, SEL name, NSRect all, NSRect shown) {
    static char key; NSArray<NSValue *> *then = objc_getAssociatedObject(slot, &key);
    objc_setAssociatedObject(slot, &key, @[[NSValue valueWithRect:all], [NSValue valueWithRect:shown]], OBJC_ASSOCIATION_RETAIN);
    stand(slot, name, then ? then[0].rectValue : all, then ? then[1].rectValue : shown);
}

// Measures one page. `check_lag_done` gives 0 until it is over, then 1, or 2 when it is not valid.
void check_lag(uint64_t window, const uint8_t *name, size_t len, uint32_t late, uint32_t beside) {
    panel = beside;
    host = window; win = (__bridge NSWindow *)blood_mac_nswindow(window); part = [[NSString alloc] initWithBytes:name length:len encoding:NSUTF8StringEncoding];
    scale = win.backingScaleFactor; tick = 1.0 / (double)win.screen.maximumFramesPerSecond;
    shots = calloc(MANY, sizeof *shots);
    setvbuf(stdout, NULL, _IOLBF, 0);
    char chip[128] = ""; size_t size = sizeof chip; sysctlbyname("machdep.cpu.brand_string", chip, &size, NULL, 0);
    printf("%s, macOS %s, %.0f pictures a second\n", chip, NSProcessInfo.processInfo.operatingSystemVersionString.UTF8String, 1 / tick);
    // No other app can hide the window, and none loses its place in front.
    win.level = NSFloatingWindowLevel; win.collectionBehavior |= NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary;
    // What other apps draw keeps the window server awake, and hides the errors after a rest. Behind a cover they stop.
    static NSWindow *cover;
    cover = [[NSWindow alloc] initWithContentRect:win.screen.frame styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    cover.backgroundColor = NSColor.darkGrayColor; cover.level = NSFloatingWindowLevel; cover.ignoresMouseEvents = YES; cover.collectionBehavior = win.collectionBehavior;
    [cover orderFrontRegardless];
    [win orderFrontRegardless];
    CFRunLoopObserverRef o = CFRunLoopObserverCreateWithHandler(NULL, kCFRunLoopEntry | kCFRunLoopBeforeTimers, true, -2000000, ^(CFRunLoopObserverRef x, CFRunLoopActivity a) { if (!ended) { ended = now(); work_ended = worked(); } });
    CFRunLoopAddObserver(CFRunLoopGetMain(), o, kCFRunLoopCommonModes);
    Method m = class_getInstanceMethod(NSClassFromString(@"WFSlot"), NSSelectorFromString(@"stand:shown:"));
    if (late && m) stand = (void (*)(id, SEL, NSRect, NSRect))method_setImplementation(m, (IMP)stand_late);
    [NSThread detachNewThreadWithBlock:^{ plan(); }];
}
uint32_t check_lag_done(void) { return result; }

// Called when a turn of the loop is over. A frame is drawn from here until the loop waits for input.
void check_lag_turn(uint64_t frames) {
    double t = now();
    if (scrolling && frames != drawn && began && turn_count < MANY) turn_part[turn_count] = part_count, work[turn_count] = ((ended ? work_ended : worked()) - work_began) * 1e3, turns[turn_count++] = ((ended ?: t) - began) * 1e3;
    drawn = frames; began = t; ended = 0; work_began = worked();
}
