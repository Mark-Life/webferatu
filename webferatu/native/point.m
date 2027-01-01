// The person points at something in a page. This view stands above the page: it takes the mouse and draws the frame, so the page hears nothing and holds nothing of it.
#include "panel.h"
#import <QuartzCore/QuartzCore.h>

static const double ANSWERS = 3;

@interface WFPointer ()
@property (nonatomic, weak) WFPanel *panel;
@property (nonatomic) CALayer *frame_of_it;
@property (nonatomic) id monitor;
@property (nonatomic) NSPoint at;
@property (nonatomic) int clicks;
// `asking`: the page was asked what stands there. `again`: the mouse has moved since. `picked`: a click was made.
@property (nonatomic) bool asking, again, picked, over, takes;
// What the frame shows, and where the mouse was then.
@property (nonatomic) NSRect drawn;
@property (nonatomic) NSPoint drawn_at;
@property (nonatomic) uint64_t presses;
@end

static void deaf(WKWebView *p, BOOL on) {
    SEL set = NSSelectorFromString(@"_setIgnoresNonWheelEvents:");
    if ([p respondsToSelector:set]) ((void (*)(id, SEL, BOOL))[p methodForSelector:set])(p, set, on);
}

@implementation WFPointer
- (BOOL)isFlipped { return YES; }
// A click would take them from the page.
- (BOOL)acceptsFirstResponder { return self.takes; }
- (void)keyDown:(NSEvent *)e { if (e.keyCode == 53) [self stop]; else [self.panel gives_back:e]; }
- (BOOL)performKeyEquivalent:(NSEvent *)e { return self.window.firstResponder == self && [self.panel gives_back:e]; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { return YES; }
- (BOOL)mouseDownCanMoveWindow { return NO; }
- (void)resetCursorRects { if (!self.over) [self addCursorRect:self.bounds cursor:NSCursor.crosshairCursor]; }
- (void)begin:(WFPanel *)s {
    self.panel = s;
    self.frame = s.box.bounds; self.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    self.wantsLayer = YES;
    self.frame_of_it = [CALayer layer];
    CGColorRef color = NSColor.controlAccentColor.CGColor, soft = CGColorCreateCopyWithAlpha(color, 0.15);
    self.frame_of_it.borderColor = color; self.frame_of_it.backgroundColor = soft; self.frame_of_it.borderWidth = 2; self.frame_of_it.cornerRadius = 3; self.frame_of_it.hidden = YES;
    CGColorRelease(soft);
    [self.layer addSublayer:self.frame_of_it];
    [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited | NSTrackingActiveInActiveApp | NSTrackingInVisibleRect owner:self userInfo:nil]];
    // One that only waits for a second click would take the mouse from this one.
    for (NSView *v in s.box.subviews.copy) if ([v isKindOfClass:WFPointer.class]) [v removeFromSuperview];
    [s.box addSubview:self positioned:NSWindowAbove relativeTo:s.page];
    deaf(s.page, YES);
    __weak WFPointer *me = self;
    // Blood takes its keys before anyone hears of them, so this view has them for the time. A page that has them keeps them, or it would hear of this.
    self.takes = true;
    NSResponder *has = self.window.firstResponder;
    if (has == s.blood || has == self.window) [self.window makeFirstResponder:self];
    self.takes = false;
    self.monitor = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent *(NSEvent *e) {
        if (e.keyCode != 53 || !me || e.window != me.window) return e;
        [me stop];
        return nil;
    }];
}
- (void)end:(double)later {
    self.over = true;
    if (self.monitor) [NSEvent removeMonitor:self.monitor];
    self.monitor = nil;
    [self.window invalidateCursorRectsForView:self];
    if (self.window.firstResponder == self) [self.window makeFirstResponder:self.panel.blood];
    if (self.panel.pointer == self) self.panel.pointer = nil;
    self.frame_of_it.hidden = YES;
    if (later > 0) [self leave_in:later]; else [self leave];
}
- (void)leave { [self removeFromSuperview]; if (!self.panel.pointer) deaf(self.panel.page, NO); }
// The second click of a double click is not for the page.
- (void)leave_in:(double)seconds {
    uint64_t press = ++self.presses;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(seconds * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (self.presses == press) [self leave]; });
}
- (void)stop { if (self.over) return; WFPanel *s = self.panel; [self end:self.picked ? NSEvent.doubleClickInterval : 0]; wf_note(s, PICKED, 0, 0, 0, 0, nil); }

- (void)look { [self show:self.at]; }
- (void)show:(NSPoint)at {
    self.at = at;
    if (self.over || self.picked) return;
    if (self.asking) { self.again = true; return; }
    self.asking = true;
    double zoom = self.panel.page.pageZoom;
    wf_at(self.panel, NSMakePoint(at.x / zoom, at.y / zoom), false, ^(NSDictionary *found, WKFrameInfo *f) {
        self.asking = false;
        if (self.over || self.picked) return;
        self.drawn = [self draw:found]; self.drawn_at = at;
        if (self.again) { self.again = false; [self look]; }
    });
}
- (NSRect)draw:(NSDictionary *)found {
    double zoom = self.panel.page.pageZoom; NSRect r = [found[@"rect"] rectValue];
    r = NSMakeRect(r.origin.x * zoom, r.origin.y * zoom, r.size.width * zoom, r.size.height * zoom);
    [CATransaction begin]; [CATransaction setDisableActions:YES];
    self.frame_of_it.hidden = !found; self.frame_of_it.frame = NSInsetRect(r, -2, -2);
    [CATransaction commit];
    return r;
}
- (NSPoint)place:(NSEvent *)e { return [self convertPoint:e.locationInWindow fromView:nil]; }
- (void)mouseMoved:(NSEvent *)e { [self show:[self place:e]]; }
- (void)mouseDragged:(NSEvent *)e { [self show:[self place:e]]; }
- (void)mouseExited:(NSEvent *)e { if (!self.picked) self.frame_of_it.hidden = YES; }
- (void)scrollWheel:(NSEvent *)e { [self.panel.page scrollWheel:e]; [self show:[self place:e]]; }
- (void)mouseDown:(NSEvent *)e { if (self.over) [self leave_in:NSEvent.doubleClickInterval]; }
- (void)rightMouseDown:(NSEvent *)e {}
- (void)rightMouseUp:(NSEvent *)e {}
- (void)otherMouseDown:(NSEvent *)e {}
- (void)otherMouseUp:(NSEvent *)e {}
// The button is up again by now, so the page does not hear of that either.
- (void)mouseUp:(NSEvent *)e {
    NSPoint at = [self place:e];
    // The second click of the double click that ended the picker before this one.
    if (!self.clicks && e.clickCount > 1) return;
    if (self.picked || self.over || !NSPointInRect(at, self.bounds)) return;
    self.picked = true;
    int click = ++self.clicks;
    __block NSDictionary *found = nil; __block NSArray *source = nil;
    void (^done)(NSData *) = ^(NSData *png) {
        if (self.over) return;
        if (!found) { [self stop]; return; }
        WFPanel *s = self.panel; NSRect r = [found[@"rect"] rectValue];
        NSMutableArray *parts = [NSMutableArray new];
        for (id part in @[found[@"name"], found[@"selector"], found[@"text"], found[@"html"], found[@"address"], source[0] ?: @"", source[1] ?: @"", source[2] ?: @0, source[3] ?: @0])
            [parts addObject:[[[part description] componentsSeparatedByCharactersInSet:NSCharacterSet.controlCharacterSet] componentsJoinedByString:@" "]];
        [self end:NSEvent.doubleClickInterval];
        wf_sight(s, PICKED, r.origin.x, r.origin.y, r.size.width, r.size.height, [parts componentsJoinedByString:@"\x1f"], png);
    };
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(ANSWERS * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (self.picked && self.clicks == click) done(nil); });
    double zoom = self.panel.page.pageZoom;
    wf_at(self.panel, NSMakePoint(at.x / zoom, at.y / zoom), true, ^(NSDictionary *d, WKFrameInfo *f) {
        if (self.over) return;
        // Nothing stands there: the person goes on pointing.
        if (!d) { self.picked = false; return; }
        NSRect r = [self draw:d];
        // The page has moved under a mouse that stood still: the person has not seen yet what this is.
        bool other = NSEqualPoints(at, self.drawn_at) && !NSContainsRect(NSInsetRect(self.drawn, -2, -2), r) | !NSContainsRect(NSInsetRect(r, -2, -2), self.drawn);
        self.drawn = r; self.drawn_at = at;
        if (other) { self.picked = false; return; }
        found = d;
        wf_source(self.panel, d[@"path"], f, ^(NSArray *from) {
            source = from;
            if (!self.over) wf_shoot(self.panel.page, r, ^(NSData *png, NSSize size) { done(png); });
        });
    });
}
@end

void wf_point(WFPanel *s) {
    if (s.pointer) return;
    if (s.page.hidden || s.hidden) { wf_note(s, PICKED, 0, 0, 0, 0, nil); return; }
    s.pointer = [WFPointer new];
    [s.pointer begin:s];
}

void webferatu_pick(uint64_t window, uint32_t n, uint32_t on) { @autoreleasepool {
    WFPlace *s = wf_find(window, n);
    if (![s isKindOfClass:WFPanel.class]) return;
    if (on) wf_point((WFPanel *)s); else if (((WFPanel *)s).pointer) [((WFPanel *)s).pointer stop]; else wf_note(s, PICKED, 0, 0, 0, 0, nil);
} }
