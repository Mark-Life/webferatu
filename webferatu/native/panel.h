// A browser page, for those who open it, look at it and point at it.
#pragma once
#include "widget.h"

@class WFPanel, WFPointer, WFAsked, WFFile, WFHands;
@interface WFBrowser : WKWebView
@property (nonatomic, weak) WFPanel *panel;
@property (nonatomic) NSEvent *given;
// Not 0: WebKit still has events of an agent, and what they begin may come yet. `right`: a right button was among them.
@property (nonatomic) uint64_t owed;
@property (nonatomic) bool right;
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
// The looks that the agent read, and the first one that can be of this page.
@property (nonatomic) uint32_t looks, first;
@property (nonatomic) WFPointer *pointer;
@property (nonatomic) WFHands *hands;
// The person has looked for words. `strayed`: since the last click of the agent, so its keys would go to these.
@property (nonatomic) bool sought, strayed;
// When a person last used the page.
@property (nonatomic) double person;
// What the page waits for, by number. `waiting`: who else waits for the same. `refused`: what got a no.
@property (nonatomic) NSMutableDictionary<NSNumber *, WFAsked *> *questions;
@property (nonatomic) NSMutableDictionary<NSString *, NSMutableArray *> *waiting;
@property (nonatomic) NSMutableSet<NSString *> *refused;
@property (nonatomic) uint32_t answering;
// `muted`: the app wants no more questions of this page. `quiet`: it goes away, so no more dialogs.
@property (nonatomic) bool muted, quiet;
// The page was asked to go and the person stays. WebKit then says for ever that it loads.
@property (nonatomic) bool stays;
@property (nonatomic, readonly) bool loads_now;
// When the page got its yes to go to another one, until that begins to load. WebKit tells nothing in between.
@property (nonatomic) double allowed;
@property (nonatomic, readonly) bool goes_soon;
@property (nonatomic) NSMutableArray<WFFile *> *files;
// What follows when a hanging process has ended.
@property (nonatomic) void (^then)(void);
@end

// Something that the app is told of a page may be new.
@interface WFPanel (Tells)
- (void)changed;
@end

// ask.m
@interface WFPanel (Asks)
- (void)goes_away:(bool)stops;
- (void)listens_again;
- (void)page_began;
- (void)load_failed;
- (void)ends_asking;
// A dialog is open: the page runs no script until it has its answer.
- (bool)stands_still;
- (void)challenge:(NSURLAuthenticationChallenge *)c then:(void (^)(NSURLSessionAuthChallengeDisposition, NSURLCredential *))answer;
@end
// A download. `n`: the question where to put it. `path`: where it goes, since there is something.
@interface WFFile : NSObject <WKDownloadDelegate>
@property (nonatomic, weak) WFPanel *panel;
@property (nonatomic) id download;
@property (nonatomic) uint32_t n;
// `path`: where it will be. `part`: where it is until then. `by`: who began it.
@property (nonatomic) NSString *path, *part, *by;
@property (nonatomic) bool over;
@property (nonatomic) int64_t told;
- (void)stop;
@end

// ask.m
void wf_forgets(NSString *store);

// eyes.m
// Names of elements for an answer of the page. They are never used twice, so none of an old page fits a new one.
void wf_listen(WKWebViewConfiguration *c);
void wf_follow_requests(WFPanel *s);
// What stands at a point of the page, in points of the page at zoom 1, also inside a frame. `full`: with its name, selector and words. nil: nothing, or no answer.
void wf_at(WFPanel *s, NSPoint at, bool full, void (^then)(NSDictionary *found, WKFrameInfo *frame));
// The component and the line that made it, when the page says so: [component, file, line, column] or nil.
void wf_source(WFPanel *s, NSArray *path, WKFrameInfo *frame, void (^then)(NSArray *));
// The words of `see`. Empty when the page does not answer.
// `told`: the agent reads it. Then `look` is its number, else 0.
void wf_words(WFPanel *s, bool told, void (^then)(NSString *, uint32_t look));
void wf_ask(WKWebView *p, WKFrameInfo *f, NSString *js, NSDictionary *with, WKContentWorld *world, void (^then)(id));
// The tree of frames, each with `childFrames` in the order in which the page counts them. nil: nobody knows it.
void wf_frames(WKWebView *p, void (^then)(id));
WKFrameInfo *wf_info(id node);
// The frame with this number among `count`. nil: the tree is another one.
id wf_child(id node, NSNumber *k, NSNumber *count);
void wf_shoot(WKWebView *p, NSRect r, void (^then)(NSData *png, NSSize size));

// act.m
@interface WFPanel (Acts)
- (void)used_by_person;
- (void)ends_acting;
// Also until WebKit has handled the last event of an act that is over.
- (bool)agent_works;
- (void)agent_handled;
// A menu or a window came by its act.
- (void)agent_opened;
@end
// menus.m
void wf_watch_menus(WFPanel *s);
// WebKit gives a page the keys of the window when it gets a click or asks for them. `on`: not this one. False: this macOS cannot.
bool wf_keeps_keys(WKWebView *p, BOOL on);

// ghost.m
// The second pointer, with a frame around what it is about to use. `WF_MOVES`: seconds for its way.
#define WF_MOVES 0.25
@interface WFGhost : NSView
- (void)go:(NSPoint)at around:(NSRect)r;
@end

// point.m
@interface WFPointer : NSView
- (void)stop;
@end
void wf_point(WFPanel *s);
