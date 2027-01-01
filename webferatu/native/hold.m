// What a person does on the last picture, until the page under it can take it.
#include "widget.h"
#import <QuartzCore/QuartzCore.h>

// A page that needs longer gets nothing of it: half a word, or a click that nobody remembers, would be worse.
static const double WAITS = 5;
enum { AT_MOST = 200 };

@implementation WFHeld @end

@implementation WFSlot (Hold)
- (bool)waits_for_page { return self.passing || (!(self.page && self.ready) && (self.cover || self.held.count)); }

// True: the page gets it later, or never.
- (bool)hold:(NSEvent *)e {
    if (self.giving || !self.waits_for_page || e == self.given) return false;
    if (e.type == NSEventTypeLeftMouseDown) self.late = false;
    if (self.late) return true;
    if (!self.held) self.held = [NSMutableArray new];
    bool mouse = e.type == NSEventTypeLeftMouseDown || e.type == NSEventTypeLeftMouseDragged || e.type == NSEventTypeLeftMouseUp;
    WFHeld *h = [WFHeld new];
    h.event = e; h.since = CACurrentMediaTime();
    if (mouse) h.at = [self.box convertPoint:e.locationInWindow fromView:nil];
    if (e.type == NSEventTypeLeftMouseDragged && self.held.lastObject.event.type == e.type) [self.held removeLastObject];
    if (!self.held.count) {
        __weak WFHeld *first = h; uint64_t window = self.window_id; uint32_t n = self.n;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(WAITS * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
            WFSlot *s = wf_find(window, n);
            if (first && s.held.firstObject == first) [s forget_held];
        });
    }
    [self.held addObject:h];
    if (self.held.count > AT_MOST) [self forget_held];
    return true;
}
- (void)forget_held { self.late = self.held.count > 0; self.held = nil; }

- (void)pass_on {
    if (!self.held.count || self.passing) return;
    if (CACurrentMediaTime() - self.held[0].since > WAITS) { [self forget_held]; return; }
    self.passing = true; self.other = self.window.firstResponder;
    [self pass_next];
}
// WebKit sends a key that the page does not use to the window again. Without a window it does not reach what has the keys by now.
- (NSEvent *)again:(WFHeld *)h {
    NSEvent *e = h.event;
    bool key = e.type == NSEventTypeKeyDown || e.type == NSEventTypeKeyUp;
    if (key && self.window.firstResponder == self.page) return e;
    if (key) return [NSEvent keyEventWithType:e.type location:NSZeroPoint modifierFlags:e.modifierFlags timestamp:e.timestamp windowNumber:0 context:nil characters:e.characters charactersIgnoringModifiers:e.charactersIgnoringModifiers isARepeat:e.isARepeat keyCode:e.keyCode];
    return [NSEvent mouseEventWithType:e.type location:[self.box convertPoint:h.at toView:nil] modifierFlags:e.modifierFlags timestamp:e.timestamp windowNumber:e.windowNumber context:nil eventNumber:e.eventNumber clickCount:e.clickCount pressure:e.pressure];
}
// WebKit keeps a mouse event back until the page is done with the one before, but not a key. So after each we wait for an answer.
- (void)pass_next {
    WFPage *p = self.page; WFHeld *h = self.held.firstObject;
    if (!h || !p || self.dead) { self.passing = false; return; }
    [self.held removeObjectAtIndex:0];
    bool pressed = self.pressed;
    self.giving = true;
    self.given = [self again:h];
    [p take:self.given];
    self.giving = false;
    self.pressed = pressed;
    __weak WFSlot *me = self;
    [p evaluateJavaScript:@"1" inFrame:nil inContentWorld:wf_world() completionHandler:^(id r, NSError *e) { [me pass_next]; }];
}

// Until the next page begins there is only the picture, and this view stands for the page.
- (BOOL)acceptsFirstResponder { return !self.page && self.cover != nil; }
- (BOOL)canBecomeKeyView { return NO; }
- (void)press:(NSEvent *)e { if (self.waits_for_page) { [self used_by_person]; [self hold:e]; } }
- (void)mouseDown:(NSEvent *)e { self.pressed = true; [self press:e]; }
- (void)mouseDragged:(NSEvent *)e { [self press:e]; }
- (void)mouseUp:(NSEvent *)e { self.pressed = false; [self press:e]; }
- (void)keyUp:(NSEvent *)e { [self press:e]; }
- (BOOL)performKeyEquivalent:(NSEvent *)e { return self.window.firstResponder == self && [self hold_command:e]; }
- (void)keyDown:(NSEvent *)e { if (![self not_for_page:e]) [self press:e]; }

// Command and a letter that stays in the widget. The menu bar must not get it while the page cannot.
- (bool)hold_command:(NSEvent *)e {
    uint32_t letter;
    if (self.giving || !self.waits_for_page || !(e.modifierFlags & NSEventModifierFlagCommand) || wf_app_shortcut(e, &letter)) return false;
    [self used_by_person];
    return [self hold:e];
}
// Escape gives the keys back, and a shortcut of the app goes there. Neither ever waits.
- (bool)not_for_page:(NSEvent *)e {
    uint32_t letter;
    if (e.keyCode == 53) { [self unfocus]; return true; }
    if (!wf_app_shortcut(e, &letter)) return false;
    NSEventModifierFlags f = e.modifierFlags;
    unsigned mods = 1 | (f & NSEventModifierFlagShift ? 2 : 0) | (f & NSEventModifierFlagOption ? 4 : 0) | (f & NSEventModifierFlagControl ? 8 : 0) | (e.isARepeat ? 16 : 0);
    wf_note(self, KEY, letter, e.keyCode, mods, 0, nil);
    return true;
}
@end
