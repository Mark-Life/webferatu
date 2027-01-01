// A browser page, for those who open it, look at it and point at it.
#pragma once
#include "widget.h"

@class WFPanel, WFPointer;
@interface WFBrowser : WKWebView
@property (nonatomic, weak) WFPanel *panel;
@property (nonatomic) NSEvent *given;
@end

@interface WFPanel : WFPlace <WKNavigationDelegate, WKUIDelegate>
// `wanted`: the last address that the app gave. `lost`: one that nothing was loaded from.
@property (nonatomic) NSString *store, *why, *told, *wanted, *lost, *coming;
@property (nonatomic) int trouble;
@property (nonatomic) bool soon;
// The load that counts: one that it ends also fails, but later.
@property (nonatomic) WKNavigation *now, *begun;
@property (nonatomic) bool halt;
// `own`: the last load that the app asked for. `jump`: the same, when the page was hidden then.
@property (nonatomic) WKNavigation *own, *jump;
// `child`: a page has opened it. `spent`: the last click has had its window. `ended`: the page is gone with its process. `led`: the app has asked for something since the last trouble.
@property (nonatomic) bool child, spent, ended, led;
@property (nonatomic) NSMutableArray<void (^)(void)> *later;
// The requests without an answer and when they began, and when the last one began or ended. `names`: how many elements have one.
@property (nonatomic) NSMutableDictionary<NSNumber *, NSNumber *> *loads;
@property (nonatomic) double asked_web;
@property (nonatomic) uint32_t names;
@property (nonatomic) WFPointer *pointer;
// What follows when a hanging process has ended.
@property (nonatomic) void (^then)(void);
@end

// eyes.m
// Names of elements for an answer of the page. They are never used twice, so none of an old page fits a new one.
void wf_listen(WKWebViewConfiguration *c);
void wf_follow_requests(WFPanel *s);
// What stands at a point of the page, in points of the page at zoom 1, also inside a frame. `full`: with its name, selector and words. nil: nothing, or no answer.
void wf_at(WFPanel *s, NSPoint at, bool full, void (^then)(NSDictionary *found, WKFrameInfo *frame));
// The component and the line that made it, when the page says so: [component, file, line, column] or nil.
void wf_source(WFPanel *s, NSArray *path, WKFrameInfo *frame, void (^then)(NSArray *));
void wf_shoot(WKWebView *p, NSRect r, void (^then)(NSData *png, NSSize size));

// point.m
@interface WFPointer : NSView
- (void)stop;
@end
void wf_point(WFPanel *s);
