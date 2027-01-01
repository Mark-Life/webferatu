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
// From now on scripts for the page get no answer.
static void no_answer(id k, SEL s, NSString *js, NSDictionary *with, WKFrameInfo *f, WKContentWorld *w, id then) {}
void check_deaf(uint32_t on) {
    static IMP real; Method m = class_getInstanceMethod(WKWebView.class, @selector(callAsyncJavaScript:arguments:inFrame:inContentWorld:completionHandler:));
    if (!real) real = method_getImplementation(m);
    method_setImplementation(m, on ? (IMP)no_answer : real);
}
uint32_t check_page_keys(uint64_t h) { return [check_page(h).window.firstResponder isKindOfClass:WKWebView.class]; }
