// The acts of an agent, for the files that do them.
#pragma once
#include "panel.h"
#include "act_js.h"

enum { CLICK = 0, TWICE, HOVER, TYPE, KEYS, CHOOSE, SCROLL, WAIT, RIGHT, DRAG, FIND };
enum { DONE = 0, GONE, COVERED, OUTSIDE, NOT_READY, CANNOT, TIME_UP, REFUSED };
enum { FREE = 0, ASKED, OFF };
enum { HAS_TEXT = 0, HAS_ELEMENT, AT_ADDRESS, IS_QUIET };
// Seconds. A page that loads gets `LOADS`; the person has to be quiet for `PERSON`; the pointer goes `LEAVES` after the last act. Within `LIMIT` each act has its answer, whatever the page does.
static const double LOADS = 10, PERSON = 1, LEAVES = 3, AT_LEAST = 0.15, QUIET = 0.3, AT_MOST = 3, EVERY = 0.05, LOOKS = 0.25, LIMIT = 20, MENU = 0.5;

@interface WFAct : NSObject
@property (nonatomic) uint32_t ticket;
@property (nonatomic) int kind;
@property (nonatomic) NSPoint at;
@property (nonatomic) double a, b, began;
// `must`: what the element said to the person, or to the agent at a place. `where`: the address that the person saw.
@property (nonatomic) NSString *on, *text, *before, *address, *where;
@property (nonatomic) WKFrameInfo *frame;
@property (nonatomic) NSArray *around, *must;
@property (nonatomic) NSArray<NSWindow *> *windows;
@property (nonatomic) uint64_t page;
// The last look that the agent had when it asked.
@property (nonatomic) uint32_t read, first;
// What the end of a drag may say when it is above it.
@property (nonatomic) NSArray *during;
// Of a drag. `to`: where it ends. `of`: the drag that this is the end of. `down`: the button is pressed, since `from`. `still`: nothing is brought into view now.
@property (nonatomic) WFAct *to;
@property (nonatomic, weak) WFAct *of;
@property (nonatomic) bool down, still;
@property (nonatomic) NSPoint from;
// Of a key with Command. `unused`: WebKit sent it back, as nothing in the page took it.
@property (nonatomic) NSString *key;
@property (nonatomic) NSEventModifierFlags with;
@property (nonatomic) bool unused;
// `fixed`: for a place. `asks`: the person must say yes. `shut`: it opened a menu or a window. `pressed`: the page has it, so it is done; for a drag only when the button comes up at its end. `anew`: the person was asked twice, as a number had changed.
@property (nonatomic) bool over, fixed, asks, asked, allowed, anew, colors, shut, pressed;
@end

// One act after the other.
@interface WFHands : NSObject
@property (nonatomic, weak) WFPanel *panel;
@property (nonatomic) NSMutableArray<WFAct *> *all;
@property (nonatomic) WFGhost *ghost;
@property (nonatomic) uint64_t acts;
// The looks there were at the last press.
@property (nonatomic) uint32_t changed;
// The frames with a guard in them.
@property (nonatomic) NSMutableArray *guarded;
// `on`: the agent has the page, so a click of the person takes it. `taken`: that has happened.
@property (nonatomic) bool on, taken;
// The guards go as soon as they can.
@property (nonatomic) bool leaves;
@end

// `super` is WebKit: an event that comes by this road is not one of the person.
@interface WFBrowser (Agent)
- (void)agent:(NSEvent *)e;
@end

static inline void in_s(double t, void (^f)(void)) { dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(t * NSEC_PER_SEC)), dispatch_get_main_queue(), f); }
NSEvent *wf_mouse(NSEventType t, WKWebView *p, NSPoint at, int clicks);

// act.m
@interface WFHands (Steps)
- (bool)lives:(WFAct *)a;
- (void)unguard;
- (bool)asks:(WFAct *)a for:(NSDictionary *)r;
- (void)numbers:(NSDictionary *)r of:(WFAct *)a;
- (void)press_begins:(WFAct *)a;
- (void)counts;
- (void)frames:(void (^)(NSMutableArray *))then;
- (void)find:(WFAct *)a;
- (void)plan:(WFAct *)a then:(void (^)(NSDictionary *, NSPoint, NSRect))then;
- (void)guard:(WFAct *)a for:(NSString *)name around:(NSArray *)around then:(void (^)(void))then;
- (void)show:(NSPoint)at around:(NSRect)r;
- (void)handled:(WFAct *)a within:(double)most then:(void (^)(void))then;
- (void)until:(bool (^)(void))right of:(WFAct *)a then:(void (^)(void))then;
- (void)settle:(WFAct *)a;
- (void)settle:(WFAct *)a since:(double)since;
- (void)end:(WFAct *)a how:(int)how say:(NSString *)say;
@end
// drag.m
@interface WFHands (Drag)
- (void)drag:(WFAct *)a;
- (void)let_go:(WFAct *)a;
@end
// keys.m
@interface WFHands (Keys)
- (void)press:(WFAct *)a;
// True: no answer yet, or it has one.
- (bool)key:(WFAct *)a heard:(bool)heard since:(double)since;
@end
// find.m
void wf_find_words(WFPlace *s, uint32_t ticket, NSString *words, bool back);
