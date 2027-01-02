// An agent drags: the button goes down at one place, moves as a hand does, and comes up at another.
#include "hands.h"

enum { MOVES = 12, RESTS = 3 };
static const double STEP = 0.02;

@implementation WFHands (Drag)
// Both ends are known first: each in its turn comes here.
- (void)drag:(WFAct *)a {
    if (!a.of && !a.to.fixed) { [self find:a.to]; return; }
    WFAct *d = a.of ?: a; WFBrowser *p = (WFBrowser *)self.panel.page;
    [self both:d then:^(NSDictionary *r, NSPoint from, NSRect box, NSPoint to, NSRect end) {
        [self show:from around:box];
        in_s(WF_MOVES + 0.05, ^{ [self guard:d for:d.on around:d.around then:^{
            [self both:d then:^(NSDictionary *r, NSPoint from, NSRect box, NSPoint to, NSRect end) {
                [self show:from around:box];
                if ([self asks_both:d for:r]) return;
                [p agent:wf_mouse(NSEventTypeMouseMoved, p, from, 0)];
                [self handled:d within:AT_LEAST then:^{ [self both:d then:^(NSDictionary *r, NSPoint from, NSRect box, NSPoint to, NSRect end) {
                    if (![self asks_both:d for:r]) [self take:d from:from to:to around:end];
                }]; }];
            }];
        }]; });
    }];
}
- (bool)asks_both:(WFAct *)a for:(NSDictionary *)r {
    if (![self asks:a for:r]) return false;
    a.to.must = r[@"to"];
    return true;
}
// To bring one end into view can move the other one out of it: so the first one is asked again, and stays where it is.
- (void)both:(WFAct *)a then:(void (^)(NSDictionary *, NSPoint, NSRect, NSPoint, NSRect))then {
    [self plan:a then:^(NSDictionary *r, NSPoint from, NSRect box) { [self plan:a.to then:^(NSDictionary *to, NSPoint end, NSRect end_box) {
        wf_ask(self.panel.page, a.frame, HAS_JS, @{ @"id": a.to.on, @"from": @0 }, wf_world(), ^(NSDictionary *here) {
            if (![self lives:a]) return;
            if (!here || here[@"why"]) { [self end:a how:CANNOT say:@"it cannot go from one frame to another"]; return; }
            a.still = true;
            [self plan:a then:^(NSDictionary *r, NSPoint from, NSRect box) {
                a.still = false;
                NSMutableDictionary *all = [r mutableCopy];
                all[@"as"] = [NSString stringWithFormat:@"%@ to %@", r[@"as"], to[@"as"]];
                all[@"to"] = to[@"must"];
                then(all, from, box, end, end_box);
            }];
        });
    }]; }];
}
- (void)take:(WFAct *)a from:(NSPoint)from to:(NSPoint)to around:(NSRect)end {
    WFBrowser *p = (WFBrowser *)self.panel.page;
    [self counts];
    a.down = true;
    [p agent:wf_mouse(NSEventTypeLeftMouseDown, p, from, 1)];
    [self handled:a within:AT_MOST then:^{ wf_ask(p, a.frame, CAME_JS, @{}, wf_world(), ^(NSDictionary *r) {
        if (![self lives:a]) return;
        if (a.shut || [r[@"shut"] boolValue]) { [self end:a how:CANNOT say:@"it opens a menu or a window of macOS: that was stopped"]; return; }
        if ([r[@"hit"] length]) { [self end:a how:COVERED say:r[@"hit"]]; return; }
        [self show:to around:end];
        [self move:a from:from to:to step:1];
    }); }];
}
- (void)move:(WFAct *)a from:(NSPoint)from to:(NSPoint)to step:(int)i {
    if (![self lives:a]) return;
    WFBrowser *p = (WFBrowser *)self.panel.page; double k = fmin((double)i / MOVES, 1);
    [p agent:wf_mouse(NSEventTypeLeftMouseDragged, p, NSMakePoint(from.x + (to.x - from.x) * k, from.y + (to.y - from.y) * k), 1)];
    [self handled:a within:AT_LEAST then:^{ in_s(STEP, ^{
        if (i < MOVES + RESTS) { [self move:a from:from to:to step:i + 1]; return; }
        if (![self lives:a]) return;
        [self press_begins:a];
        a.down = false;
        [p agent:wf_mouse(NSEventTypeLeftMouseUp, p, to, 1)];
        [self handled:a within:AT_MOST then:^{ [self settle:a]; }];
    }); }];
}
// It ended on its way: outside of the page nothing takes it, and nothing is clicked.
- (void)let_go:(WFAct *)a {
    WFBrowser *p = (WFBrowser *)self.panel.page;
    if (!a.down) return;
    a.down = false;
    [p agent:wf_mouse(NSEventTypeLeftMouseUp, p, NSMakePoint(-9, -9), 1)];
}
@end
