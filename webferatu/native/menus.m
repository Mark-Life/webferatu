// What macOS opens for a page while an agent uses it.
#include "panel.h"
#import <QuartzCore/QuartzCore.h>

// A menu stops the whole app until it is closed. So one that an act opened goes at once, should the guards in the page not have known it.
static NSHashTable<WFPanel *> *all_panels;
static WFPanel *opener(void) {
    bool of_page = false;
    for (NSString *l in NSThread.callStackSymbols) of_page |= [l containsString:@" WebKit "];
    for (WFPanel *s in all_panels) {
        if (!of_page || s.dead || !s.agent_works) continue;
        bool person = false;
        for (WFPlace *p in wf_slots(s.window_id)) person |= p != s && CACurrentMediaTime() - p.touched < 2;
        if (!person) return s;
    }
    return nil;
}
void wf_watch_menus(WFPanel *s) {
    if (all_panels) { [all_panels addObject:s]; return; }
    all_panels = [NSHashTable weakObjectsHashTable]; [all_panels addObject:s];
    [NSNotificationCenter.defaultCenter addObserverForName:NSMenuDidBeginTrackingNotification object:nil queue:nil usingBlock:^(NSNotification *n) {
        WFPanel *s = opener(); NSMenu *m = n.object;
        if (!s) return;
        [s agent_opened];
        NSTimer *t = [NSTimer timerWithTimeInterval:0 repeats:NO block:^(NSTimer *t) { [m cancelTrackingWithoutAnimation]; }];
        for (NSRunLoopMode mode in @[NSRunLoopCommonModes, NSEventTrackingRunLoopMode]) [NSRunLoop.currentRunLoop addTimer:t forMode:mode];
    }];
    [NSNotificationCenter.defaultCenter addObserverForName:NSPopoverWillShowNotification object:nil queue:nil usingBlock:^(NSNotification *n) {
        WFPanel *s = opener(); NSPopover *p = n.object;
        if (!s) return;
        [s agent_opened];
        dispatch_async(dispatch_get_main_queue(), ^{ [p close]; });
    }];
}
