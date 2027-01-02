// Shows the widgets and the picture of `ui` in the same refresh of the screen.
//
// `ui` calls `held` inside each of its frames. The transaction opened there keeps the new picture back until the widgets have moved.
// The window server takes a moved view later than a new picture, and in the first part of a refresh it can look between the two. So the transaction ends after that part.
#include "widget.h"
#import <QuartzCore/QuartzCore.h>
#include <mach/mach_time.h>
#include <sys/event.h>

typedef void (*Pass)(void *ctx, void *device, void *commands, void *target, uint32_t w, uint32_t h, float scale);
extern void blood_mac_set_post_pass(uint64_t window, Pass pass, void *ctx);
extern void *blood_mac_nswindow(uint64_t window);

// Parts of a refresh, but `SAFE_UNTIL` and `SHORTEST` are seconds. Measured at 60 pictures a second. Above 100 no time is left to wait.
static const double SAFE_AFTER = 0.66, SAFE_UNTIL = 0.0005, SHORTEST = 0.0099, CLOCK_RESTS_AFTER = 1;
// Seconds. After a rest the window server comes late to its first pictures. Then it takes a moved view this much sooner than a picture sent with it.
static const double REST = 0.1, AWAKE_AFTER = 0.3, VIEW_IS_FASTER = 0.0035;

@interface WFFrame : NSObject
@property (nonatomic) uint64_t window;
@property (nonatomic, weak) NSWindow *seen_in;
@property (nonatomic) bool on, held, moved, waiting;
@property (nonatomic) Pass pass;
@property (nonatomic) void *ctx;
@property (nonatomic) CADisplayLink *clock;
@property (nonatomic) double first, refreshed, every, moved_at, shown_in, began;
@property (nonatomic) NSMutableArray<dispatch_block_t> *moves;
@end

static NSMutableDictionary<NSNumber *, WFFrame *> *frames;
static NSArray<WFSlot *> *resized;

static NSRect from_top(NSView *root, NSRect screen) {
    NSRect r = [root.window convertRectFromScreen:screen];
    double s = root.window.backingScaleFactor, x = round(NSMinX(r) * s) / s, y = round((NSHeight(root.bounds) - NSMaxY(r)) * s) / s;
    return NSMakeRect(x, y, round(NSMaxX(r) * s) / s - x, round((NSHeight(root.bounds) - NSMinY(r)) * s) / s - y);
}

static bool near(NSRect a, NSRect b) {
    return fabs(a.origin.x - b.origin.x) < 1 && fabs(a.origin.y - b.origin.y) < 1 && fabs(a.size.width - b.size.width) < 1 && fabs(a.size.height - b.size.height) < 1;
}

static id element_at(NSView *root, NSArray *all, NSRect at) {
    for (id e in all) {
        NSArray *inside = [e accessibilityChildren];
        if ((!inside.count || [inside.firstObject isKindOfClass:WKWebView.class]) && [[e accessibilityRole] isEqual:NSAccessibilityGroupRole] && near(from_top(root, [e accessibilityFrame]), at)) return e;
        // Never a question to a page here: it may wait for this answer.
        if ([inside.firstObject isKindOfClass:NSView.class]) continue;
        id found = element_at(root, inside, at);
        if (found) return found;
    }
    return nil;
}

id wf_element_of(WFPlace *s) { return s.blood ? element_at(s.superview, [s.blood accessibilityChildren], s.stands) : nil; }
WFPlace *wf_place_at(NSView *blood, NSRect screen) {
    for (WFPlace *s in wf_all()) if (s.blood == blood && s.page && !s.hidden && near(from_top(s.superview, screen), s.stands)) return s;
    return nil;
}

// While the edge of the window is dragged, `ui` draws inside the wait for input, and no code of the app runs.
// The places then come from the accessibility tree, which `ui` renews before each of these frames.
static void follow(WFSlot *s) {
    id e = s.element; NSView *root = s.superview;
    if (!e || !root) return;
    NSRect page = from_top(root, [e accessibilityFrame]), shown = NSIntersectionRect(page, root.bounds);
    for (id up = [e accessibilityParent]; up && ![up isKindOfClass:NSView.class]; up = [up accessibilityParent])
        if ([@[NSAccessibilityScrollAreaRole, NSAccessibilityListRole] containsObject:[up accessibilityRole]]) shown = NSIntersectionRect(shown, from_top(root, [up accessibilityFrame]));
    // The place is exact now: AppKit must not move it too.
    s.autoresizingMask = NSViewNotSizable;
    [s stand:page shown:shown];
}

static void held(void *ctx, void *device, void *commands, void *target, uint32_t w, uint32_t h, float scale) {
    WFFrame *f = (__bridge WFFrame *)ctx;
    if (f.pass) f.pass(f.ctx, device, commands, target, w, h, scale);
    if (!NSThread.isMainThread) return;
    if (f.waiting) { @autoreleasepool { for (WFSlot *s in resized) if (s.window_id == f.window) follow(s); } return; }
    if (f.held) return;
    f.held = true;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
}

static void sleep_for(double seconds) {
    static mach_timebase_info_data_t base; static int queue;
    if (!base.denom) { mach_timebase_info(&base); queue = kqueue(); }
    struct kevent64_s timer, done;
    int64_t until = (int64_t)(mach_absolute_time() + seconds * 1e9 * base.denom / base.numer);
    EV_SET64(&timer, 1, EVFILT_TIMER, EV_ADD | EV_ONESHOT, NOTE_ABSOLUTE | NOTE_MACHTIME | NOTE_CRITICAL, until, 0, 0, 0);
    kevent64(queue, &timer, 1, &done, 1, 0, NULL);
}

@implementation WFFrame
- (void)tick:(CADisplayLink *)l {
    double t = l.timestamp, n = round((t - self.first) / l.duration), mean = (t - self.first) / n;
    self.refreshed = t;
    // Over many refreshes the length of one is exact enough to know the time of the next after a long rest.
    bool steady = self.first && n > 0 && fabs(mean - l.duration) < l.duration / 100;
    if (!steady) self.first = t;
    self.every = steady && n >= 30 ? mean : l.duration;
    if (CACurrentMediaTime() - self.moved_at > CLOCK_RESTS_AFTER) l.paused = YES;
}
- (void)wake {
    double t = CACurrentMediaTime();
    if (t - self.moved_at > REST) self.began = t;
    self.moved_at = t;
    if (!self.clock.paused) return;
    self.first = 0;
    self.clock.paused = NO;
}
// Two moves in one refresh would lose a picture, so the second waits for the next. False when it was too late to wait.
- (bool)wait_until_safe {
    if (self.every < SHORTEST) return false;
    double t = CACurrentMediaTime(), in = fmod(t - self.refreshed, self.every), safe = self.every * SAFE_AFTER;
    bool next = self.every - in < SAFE_UNTIL || fabs(t - in - self.shown_in) < self.every / 2;
    double at = t - in + (next ? self.every : 0);
    self.shown_in = at;
    if (at + safe <= t) return false;
    sleep_for(at + safe - t);
    return true;
}
- (void)show {
    bool moved = self.moved;
    self.moved = false;
    if (moved) [self wake];
    if (!self.held) return;
    bool waited = moved && [self wait_until_safe];
    self.held = false;
    bool apart = waited && self.moves.count && self.moved_at - self.began < AWAKE_AFTER;
    if (!apart) [self move];
    [CATransaction commit];
    [CATransaction flush];
    if (!apart) return;
    double sent = CACurrentMediaTime();
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    [self move];
    double left = sent + VIEW_IS_FASTER - CACurrentMediaTime();
    if (left > 0) sleep_for(left);
    [CATransaction commit];
    [CATransaction flush];
}
- (void)move {
    for (dispatch_block_t f in self.moves) f();
    self.moves = nil;
    self.moved = false;
}
// Without a widget on the screen or near it nothing of this is left in the window.
- (void)turn:(bool)on pass:(Pass)pass ctx:(void *)ctx {
    blood_mac_set_post_pass(self.window, NULL, NULL);
    self.on = on; self.pass = pass; self.ctx = ctx;
    if (on) blood_mac_set_post_pass(self.window, held, (__bridge void *)self); else if (pass) blood_mac_set_post_pass(self.window, pass, ctx);
    if (on && !self.clock) {
        self.clock = [self.seen_in.contentView displayLinkWithTarget:self selector:@selector(tick:)];
        [self.clock addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    }
    if (on) [self wake]; else self.clock.paused = YES;
}
@end

static void resize_begins(NSNotification *n) {
    NSMutableArray<WFSlot *> *all = [NSMutableArray new];
    for (WFFrame *f in frames.allValues) for (WFSlot *s in wf_slots(f.window)) {
        if (s.window != n.object) continue;
        s.element = wf_element_of(s);
        // When `ui` draws nothing, the old picture stays at the top of the window, and the widget with it.
        s.autoresizingMask = NSViewMinYMargin;
        [s show_ground];
        [all addObject:s];
    }
    resized = all;
}

static void resize_ends(void) {
    for (WFSlot *s in resized) { s.autoresizingMask = NSViewNotSizable; [s hide_ground]; }
    resized = nil;
}

static void window_closes(NSNotification *n) {
    for (WFFrame *f in frames.allValues) if (f.seen_in == n.object) {
        if (f.held) [f show];
        [f.clock invalidate];
        // `ui` takes its pass away while it closes: until then it may still name this frame.
        dispatch_async(dispatch_get_main_queue(), ^{ if (frames[@(f.window)] == f) [frames removeObjectForKey:@(f.window)]; });
    }
}

static WFFrame *frame_of(uint64_t window) {
    if (!frames) {
        frames = [NSMutableDictionary new];
        NSNotificationCenter *c = NSNotificationCenter.defaultCenter;
        [c addObserverForName:NSWindowWillStartLiveResizeNotification object:nil queue:nil usingBlock:^(NSNotification *n) { resize_begins(n); }];
        [c addObserverForName:NSWindowDidEndLiveResizeNotification object:nil queue:nil usingBlock:^(NSNotification *n) { resize_ends(); }];
        [c addObserverForName:NSWindowWillCloseNotification object:nil queue:nil usingBlock:^(NSNotification *n) { window_closes(n); }];
        // A frame that nobody placed the widgets for must not wait for ever.
        CFRunLoopObserverRef o = CFRunLoopObserverCreateWithHandler(NULL, kCFRunLoopBeforeWaiting, true, -1000000, ^(CFRunLoopObserverRef x, CFRunLoopActivity a) { for (WFFrame *f in frames.allValues) if (f.held) [f show]; });
        CFRunLoopAddObserver(CFRunLoopGetMain(), o, kCFRunLoopCommonModes);
        CFRelease(o);
    }
    WFFrame *f = frames[@(window)];
    if (f) return f;
    f = [WFFrame new]; f.window = window; f.seen_in = (__bridge NSWindow *)blood_mac_nswindow(window);
    return frames[@(window)] = f;
}

bool wf_move_later(uint64_t window, dispatch_block_t move) {
    WFFrame *f = frames[@(window)];
    if (!f.held) return false;
    if (!f.moves) f.moves = [NSMutableArray new];
    [f.moves addObject:move];
    f.moved = true;
    return true;
}

void wf_moved(uint64_t window) { frames[@(window)].moved = true; }

void webferatu_settle(uint64_t window, uint32_t near, float again) { @autoreleasepool {
    if (again > 0) wf_wake_in(again);
    WFFrame *f = near ? frame_of(window) : frames[@(window)];
    if (!f) return;
    [f show];
    if (f.on != near) [f turn:near pass:f.pass ctx:f.ctx];
} }

void webferatu_waits(uint64_t window, uint32_t on) { frames[@(window)].waiting = on; }

void webferatu_set_post_pass(uint64_t window, Pass pass, void *ctx) { @autoreleasepool {
    WFFrame *f = frame_of(window);
    [f turn:f.on pass:pass ctx:ctx];
} }

// For an engine that stands under the picture of `ui`. Here AppKit gives the mouse to what is above, and sees through.
void webferatu_covers(uint64_t window, const Rect4 *areas, size_t count) {}
void webferatu_ground(uint64_t window, uint32_t n, int64_t color) {}
