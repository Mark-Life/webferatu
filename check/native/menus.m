// Menus and windows that macOS opens for a page. A menu would stop this program, so it ends after a moment.
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
WKWebView *check_page(uint64_t h);
static uint32_t opened;
// It is not shown, but tells that it will, as the real one does.
static void popover(id k, SEL s, NSRect r, NSView *v, NSRectEdge e) { opened++; [NSNotificationCenter.defaultCenter postNotificationName:NSPopoverWillShowNotification object:k]; }
static void front(id k, SEL s, id x) { opened++; fprintf(stderr, "       a color panel\n"); }
uint32_t check_catch_menus(void) {
    static bool done; if (done) return 1;
    done = true;
    [NSNotificationCenter.defaultCenter addObserverForName:NSMenuDidBeginTrackingNotification object:nil queue:nil usingBlock:^(NSNotification *n) {
        opened++; NSMenu *m = n.object;
        NSTimer *t = [NSTimer timerWithTimeInterval:0.2 repeats:NO block:^(NSTimer *t) { [m cancelTrackingWithoutAnimation]; }];
        for (NSRunLoopMode mode in @[NSRunLoopCommonModes, NSEventTrackingRunLoopMode]) [NSRunLoop.currentRunLoop addTimer:t forMode:mode];
    }];
    Method show = class_getInstanceMethod(NSPopover.class, @selector(showRelativeToRect:ofView:preferredEdge:));
    if (!show) return 0;
    method_setImplementation(show, (IMP)popover);
    class_replaceMethod(NSColorPanel.class, @selector(orderFront:), (IMP)front, "v@:@");
    class_replaceMethod(NSColorPanel.class, @selector(makeKeyAndOrderFront:), (IMP)front, "v@:@");
    return 1;
}
uint32_t check_menus(uint64_t h) { return opened + (uint32_t)check_page(h).window.childWindows.count; }
// From now on scripts for the page get no answer, but for the empty one that asks if it is alive. All calls of WebKit for scripts end in this one.
typedef void (*Script)(id, SEL, NSString *, BOOL, NSURL *, NSDictionary *, BOOL, WKFrameInfo *, WKContentWorld *, id);
static Script run;
static void no_answer(id k, SEL s, NSString *js, BOOL body, NSURL *from, NSDictionary *with, BOOL click, WKFrameInfo *f, WKContentWorld *w, id then) { if (!js.length) run(k, s, js, body, from, with, click, f, w, then); }
void check_deaf(uint32_t on) {
    Method m = class_getInstanceMethod(WKWebView.class, NSSelectorFromString(@"_evaluateJavaScript:asAsyncFunction:withSourceURL:withArguments:forceUserGesture:inFrame:inWorld:completionHandler:"));
    if (!run) run = (Script)method_getImplementation(m);
    method_setImplementation(m, on ? (IMP)no_answer : (IMP)run);
}
// A slow machine: the yes to a new page comes so many seconds late, so the page begins as late.
void check_late(float seconds) {
    static float late; static void (*real)(id, SEL, WKWebView *, WKNavigationAction *, void (^)(WKNavigationActionPolicy));
    late = seconds;
    if (real) return;
    Method m = class_getInstanceMethod(NSClassFromString(@"WFPanel"), @selector(webView:decidePolicyForNavigationAction:decisionHandler:));
    real = (void *)method_getImplementation(m);
    method_setImplementation(m, imp_implementationWithBlock(^(id me, WKWebView *w, WKNavigationAction *a, void (^answer)(WKNavigationActionPolicy)) {
        float wait = a.targetFrame.mainFrame ? late : 0;
        real(me, @selector(webView:decidePolicyForNavigationAction:decisionHandler:), w, a, wait ? ^(WKNavigationActionPolicy p) { dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(wait * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ answer(p); }); } : answer);
    }));
}
// WebKit forgets all objects of its pages that nobody holds any more. 0: this one cannot be told to.
uint32_t check_collect(uint64_t h) {
    SEL collect = NSSelectorFromString(@"_garbageCollectJavaScriptObjectsForTesting"); id pool = check_page(h).configuration.processPool;
    if (![pool respondsToSelector:collect]) return 0;
    ((void (*)(id, SEL))[pool methodForSelector:collect])(pool, collect);
    return 1;
}
uint32_t check_page_keys(uint64_t h) { return [check_page(h).window.firstResponder isKindOfClass:WKWebView.class]; }
