// The engine for macOS: a WKWebView in the empty place that `ui` keeps.
#pragma once
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct { float x, y, w, h; } Rect4;
typedef struct { uint32_t n, kind; uint64_t len; double a, b, c; } Head;
enum { SIZE = 1, KEY, LINK, MESSAGE, ANSWER, STOPPED, AWAKE, LINE, PICTURE };
enum { CRASHED = 0, HUNG, UNGUARDED };

@class WFSlot;

@interface WFPage : WKWebView
@property (nonatomic, weak) WFSlot *slot;
@end

// A window that is never on the screen, for pictures.
@interface WFRoom : NSWindow
@property (nonatomic) CGFloat scale;
@end

// Shows the part that the scroll areas leave. In it `box`, the whole widget with its round corners, and in that the page.
@interface WFSlot : NSView
@property (nonatomic) uint64_t window_id;
@property (nonatomic) uint32_t n;
@property (nonatomic, weak) NSView *blood;
@property (nonatomic) WFRoom *room;
@property (nonatomic) NSView *box;
@property (nonatomic) WFPage *page;
@property (nonatomic) bool online, local, started, loaded, ready, dead, sized, sideways;
@property (nonatomic) double wide, touched, asked, watched;
@property (nonatomic) bool asking, hung, still;
@property (nonatomic) NSMutableArray<void (^)(void)> *waiting;
@property (nonatomic) uint64_t turn, unread, heavy;
@property (nonatomic) bool dropped;
@property (nonatomic) NSMutableSet<NSString *> *missing;
@property (nonatomic) NSMutableDictionary<NSNumber *, NSString *> *loads;
@property (nonatomic) NSMutableDictionary<NSNumber *, id> *frames;
@property (nonatomic) NSSet *there;
@property (nonatomic) uint64_t traffic;
@property (nonatomic) NSSize view;
// Where it stands in the window, from the top left, and its element in the accessibility tree of `ui` while the window is resized.
@property (nonatomic) NSRect stands;
@property (nonatomic, weak) id element;
- (void)stand:(NSRect)all shown:(NSRect)show;
- (void)unfocus;
- (void)watch;
- (void)stop:(int)why;
- (void)when_ready:(void (^)(void))f;
@end

// widget.m
NSArray<WFSlot *> *wf_slots(uint64_t window);
WFSlot *wf_find(uint64_t window, uint32_t n);

// picture.m
WFRoom *wf_room(float width, float scale);
void wf_follow_loads(WFSlot *s);
void wf_forget_frames(WFSlot *s);
extern NSString *const WF_NO_CURSOR;
// Tells once what the page could not load.
void wf_missing(WFSlot *s, NSString *what);

// frame.m
void wf_moved(uint64_t window);

// page.m
WKWebViewConfiguration *wf_configuration(WFSlot *slot);
WKContentWorld *wf_world(void);
bool wf_app_shortcut(NSEvent *e, uint32_t *letter);

// guard.m
extern NSString *const WF_GUARD;
bool wf_is_local(NSURL *u);
// Calls back on the main thread, with false when a guard could not be made.
NSArray<NSString *> *wf_guard(WKWebViewConfiguration *c, bool online, bool local, void (^then)(bool));

// notes.m
void wf_note(WFSlot *s, uint32_t kind, double a, double b, double c, NSString *text);
void wf_picture(WFSlot *s, double width, double height, int why, NSData *png);
void wf_line(WFSlot *s, NSString *level, NSString *text);
void wf_forget(uint64_t window, uint32_t n);
