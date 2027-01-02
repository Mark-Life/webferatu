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
                    if ([self asks_both:d for:r]) return;
                    d.to.must = r[@"to"];
                    [self take:d from:from to:to around:end];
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
        wf_ask(self.panel.page, a.frame, @(HAS_JS), @{ @"id": a.to.on, @"from": @0 }, wf_world(), ^(NSDictionary *here) {
            if (![self lives:a]) return;
            if (!here || here[@"why"]) { [self end:a how:CANNOT say:@"it cannot go from one frame to another"]; return; }
            a.still = true;
            [self plan:a then:^(NSDictionary *r, NSPoint from, NSRect box) {
                a.still = false;
                NSMutableDictionary *all = [r mutableCopy];
                all[@"as"] = [NSString stringWithFormat:to[@"during"] ? @"%@ to %@, which then says %@" : @"%@ to %@", r[@"as"], to[@"as"], to[@"during"][@"say"]];
                all[@"to"] = to[@"must"];
                a.to.during = to[@"during"][@"now"];
                then(all, from, box, end, end_box);
            }];
        });
    }]; }];
}
// A page drops where it last heard of the mouse. So while the agent holds the button, the page hears no move of the person. A press of theirs still comes first to us, and ends the drag.
- (void)holds:(WFAct *)a on:(bool)on { a.down = on; ((WFBrowser *)self.panel.page).dragged = on; }
- (void)take:(WFAct *)a from:(NSPoint)from to:(NSPoint)to around:(NSRect)end {
    WFBrowser *p = (WFBrowser *)self.panel.page;
    [self counts];
    a.from = from;
    [self holds:a on:true];
    self.changed = self.panel.looks;
    [p agent:wf_mouse(NSEventTypeLeftMouseDown, p, from, 1)];
    [self handled:a within:AT_MOST then:^{ wf_ask(p, a.frame, @(CAME_JS), @{}, wf_world(), ^(NSDictionary *r) {
        if (![self lives:a]) return;
        if (a.shut || [r[@"shut"] boolValue]) { [self end:a how:CANNOT say:@"it opens a menu or a window of macOS: that was stopped"]; return; }
        if ([r[@"hit"] length]) { [self end:a how:COVERED say:r[@"hit"]]; return; }
        [self show:to around:end];
        [self move:a from:from to:to step:1];
    }); }];
}
- (void)move:(WFAct *)a from:(NSPoint)from to:(NSPoint)to step:(int)i {
    if (![self lives:a] || [self other_page:a]) return;
    WFBrowser *p = (WFBrowser *)self.panel.page; double k = fmin((double)i / MOVES, 1);
    [p agent:wf_mouse(NSEventTypeLeftMouseDragged, p, NSMakePoint(from.x + (to.x - from.x) * k, from.y + (to.y - from.y) * k), 1)];
    [self handled:a within:AT_LEAST then:^{ in_s(STEP, ^{ if (i < MOVES + RESTS) [self move:a from:from to:to step:i + 1]; else [self arrives:a at:to]; }); }];
}
// A busy page gets the last moves late, and a question to it can go past them. So nothing is dropped before it has them all.
- (void)arrives:(WFAct *)a at:(NSPoint)to {
    WFBrowser *p = (WFBrowser *)self.panel.page; double since = CACurrentMediaTime();
    [self until:^bool { return !p.owed || self.panel.first != a.first || CACurrentMediaTime() - since > AT_MOST; } of:a then:^{
        if ([self other_page:a]) return;
        if (p.owed) [self end:a how:NOT_READY say:@"the page does not answer"]; else [self release:a at:to];
    }];
}
// The page that had the press is gone.
- (bool)other_page:(WFAct *)a {
    if (self.panel.first == a.first) return false;
    [self end:a how:GONE say:@"another page came before the drop: look again"];
    return true;
}
// The page may have brought something else there since the button went down.
- (void)release:(WFAct *)a at:(NSPoint)to {
    WFBrowser *p = (WFBrowser *)self.panel.page; double zoom = p.pageZoom; uint32_t look = self.panel.looks + 1;
    wf_ask(p, a.frame, @(END_JS), @{ @"from": @0, @"id": a.on, @"to": a.to.on, @"must": a.to.must, @"told": a.to.during ?: NSNull.null, @"look": @(look), @"right": @((to.x - a.from.x) / zoom), @"down": @((to.y - a.from.y) / zoom), @"top": @(a.frame == nil) }, wf_world(), ^(NSDictionary *r) {
        if (![self lives:a]) return;
        if ([self other_page:a]) return;
        if (!r) { [self end:a how:NOT_READY say:@"the page does not answer"]; return; }
        if ([r[@"told"] boolValue]) self.panel.looks = MAX(self.panel.looks, look);
        if (r[@"why"]) { [self end:a.to how:[r[@"why"] intValue] say:r[@"say"]]; return; }
        [self holds:a on:false];
        [self press_begins:a];
        [p agent:wf_mouse(NSEventTypeLeftMouseUp, p, to, 1)];
        [self handled:a within:AT_MOST then:^{ [self settle:a]; }];
    });
}
// It ended on its way. So all goes back to where it was; the guard in the page lets no drop and no click come of it.
- (void)let_go:(WFAct *)a {
    WFBrowser *p = (WFBrowser *)self.panel.page;
    if (!a.down) return;
    [self holds:a on:false];
    for (NSNumber *t in @[@(NSEventTypeLeftMouseDragged), @(NSEventTypeLeftMouseUp)]) [p agent:wf_mouse(t.unsignedIntegerValue, p, a.from, 1)];
}
@end
