// The engine for macOS: a WKWebView in the empty place that `ui` keeps.
#pragma once
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct { float x, y, w, h; } Rect4;
typedef struct { uint32_t n, kind; uint64_t len; double a, b, c, d; } Head;
enum { SIZE = 1, KEY, LINK, MESSAGE, ANSWER, STOPPED, AWAKE, LINE, PICTURE, TOUCHED, DROPPED, SAVED, SELECTED, STAYS, UNSAVED, PAGE, OPENED, CLOSED, BEGAN, SAW, PICKED, ASKS, UNASKED, FILED, DID, TAKEN, WANTS, PRESSED };
enum { CRASHED = 0, HUNG, UNGUARDED };

@class WFSlot;

// A page in the window, and what a widget and a panel have in common. `box` has the round corners, and is cut by this view to what the scroll areas leave.
@interface WFPlace : NSView
@property (nonatomic) uint64_t window_id;
@property (nonatomic) uint32_t n;
@property (nonatomic, weak) NSView *blood;
@property (nonatomic) NSView *box;
@property (nonatomic) WKWebView *page;
// Where it stands in the window, from the top left, and its element in the accessibility tree of `ui` while the window is resized.
@property (nonatomic) NSRect stands;
// What the last frame asked for.
@property (nonatomic) NSRect asked_page, asked_part;
@property (nonatomic, weak) id element;
// What Blood has not read.
@property (nonatomic) uint64_t unread, heavy;
@property (nonatomic) bool dropped;
// Addresses that did not load, each told once.
@property (nonatomic) NSMutableSet<NSString *> *missing;
// Blood has closed it, so it tells nothing more.
@property (nonatomic) bool gone;
// `answered`: when it first answered after the last touch, 0 until then.
@property (nonatomic) bool started, dead, asking, hung, still;
@property (nonatomic) double touched, answered, asked, watched;
@property (nonatomic) uint64_t turn, grounds;
- (instancetype)initAt:(uint64_t)window n:(uint32_t)n blood:(NSView *)blood;
// The page and its box, with a place before and after it where Tab gives the keys back to Blood.
- (void)hold_page:(WKWebView *)page;
- (void)stand:(NSRect)all shown:(NSRect)show;
// The size that `100vw` and `100vh` mean in a widget.
- (void)see:(NSSize)size;
// While the edge of the window is dragged.
- (void)show_ground;
- (void)hide_ground;
- (void)hide;
- (void)end;
- (void)unfocus;
// Escape gives the keys back, and a shortcut of the app goes there. False for any other key.
- (bool)gives_back:(NSEvent *)e;
- (void)watch;
- (void)talked;
- (void)hangs;
- (void)when_ready:(void (^)(void))f;
@end

@interface WFPage : WKWebView
@property (nonatomic, weak) WFSlot *slot;
- (void)take:(NSEvent *)e;
@end

// A window that is never on the screen, for pictures.
@interface WFRoom : NSWindow
@property (nonatomic) CGFloat scale;
@end

// The last picture of a page, with what is behind it as `LAST_JS` gives it.
@interface WFCover : NSView
@property (nonatomic) NSData *png;
@property (nonatomic) NSArray *ground;
@property (nonatomic) bool near, busy;
- (void)show:(bool)near now:(bool)seen;
@end

// A click or a key that waits for the page. `at`: where in the widget.
@interface WFHeld : NSObject
@property (nonatomic) NSEvent *event;
@property (nonatomic) NSPoint at;
@property (nonatomic) double since;
@end

// A widget.
@interface WFSlot : WFPlace
@property (nonatomic) WFPage *page;
@property (nonatomic) WFRoom *room;
@property (nonatomic) WFCover *cover;
// What the page said of its size while it was covered.
@property (nonatomic) NSArray<NSNumber *> *size;
@property (nonatomic) bool used;
// It shall end when its last picture is taken. `departure`: how often that began or was called off.
@property (nonatomic) bool leaving;
@property (nonatomic) uint64_t departure;
// The cover goes as soon as there is something under it.
@property (nonatomic) bool eager;
// A mouse button is down in it. `selecting`: a person has selected text in it, and it is still there.
@property (nonatomic) bool pressed, selecting;
@property (nonatomic) NSMutableArray<WFHeld *> *held;
// What waited was too much or too old. So nothing more waits until the next click.
@property (nonatomic) bool late;
// It is given to the page now, one by one. `giving`: just this moment.
@property (nonatomic) bool passing, giving;
// What the page got last.
@property (nonatomic) NSEvent *given;
// What had the keys when that began.
@property (nonatomic, weak) NSResponder *other;
@property (nonatomic) bool online, local, loaded, ready, sized, sideways;
@property (nonatomic) double wide;
@property (nonatomic) NSMutableArray<void (^)(void)> *waiting;
@property (nonatomic) NSMutableDictionary<NSNumber *, NSString *> *loads;
@property (nonatomic) NSMutableDictionary<NSNumber *, id> *frames;
@property (nonatomic) NSSet *there;
@property (nonatomic) uint64_t traffic;
// For the keys that its page stores. It ends with the widget, as its store does.
@property (nonatomic) NSData *secret;
@property (nonatomic) NSSize view;
- (void)stop:(int)why;
@end

@interface WFSlot (Far)
- (void)uncover;
- (void)stay;
- (void)not_saved:(NSString *)why;
- (void)tell_size:(NSArray<NSNumber *> *)a;
- (void)used_by_person;
@end
@interface WFSlot (Hold)
- (bool)hold:(NSEvent *)e;
- (bool)hold_command:(NSEvent *)e;
- (void)pass_on;
- (void)forget_held;
@end
@interface WFSlot (Select)
- (void)selected:(NSArray *)a;
@end

// far.m
WFCover *wf_cover(NSData *png, NSArray *ground, NSSize size);

// select.m
extern NSString *const WF_SELECT_JS;

// place.m
NSArray<__kindof WFPlace *> *wf_slots(uint64_t window);
__kindof WFPlace *wf_find(uint64_t window, uint32_t n);
void wf_add(WFPlace *s);
void wf_remove(WFPlace *s);
NSString *wf_text(const uint8_t *s, size_t len);
NSString *wf_problem(NSError *e);
bool wf_can_end(WKWebView *page);
bool wf_kill(WKWebView *page);
bool wf_share_process(WKWebView *a, WKWebView *b);
// Only when no other page lives in the same process.
void wf_end_process(WKWebView *page);

// widget.m: nil for a panel.
WFSlot *wf_widget(uint64_t window, uint32_t n);
void wf_end_page(WFSlot *s);

// picture.m
WFRoom *wf_room(float width, float scale);
void wf_follow_loads(WFSlot *s);
void wf_last_picture(WFSlot *s, NSString *color, void (^then)(WFCover *));
// Takes the cover away when the page is at rest, or moves without an end.
void wf_uncover_later(WFSlot *s);
void wf_forget_frames(WFSlot *s);
extern NSString *const WF_NO_CURSOR;
// Tells once what the page could not load.
void wf_missing(WFPlace *s, NSString *what);
// The PNG of a picture, on a color if there is one.
void wf_encode(CGImageRef i, NSArray *color, void (^then)(NSData *));

// frame.m
void wf_moved(uint64_t window);
// False when no frame waits: then the move is for the caller to do.
bool wf_move_later(uint64_t window, dispatch_block_t move);

// page.m
// The console and the errors of a page, in its own world. `port` is the name of the handler that hears them.
#define WF_CONSOLE(port) "const port=webkit.messageHandlers." port ",post=port.postMessage.bind(port),text=JSON.stringify;" \
     "const say=(level,s)=>post(level+':'+String(s).slice(0,8192).replace(/[\\0\\p{Surrogate}]/gu,'\\ufffd'));" \
     "const show=v=>{if(typeof v==='string')return v;if(v instanceof Error)return v.name+': '+v.message;try{return text(v)??String(v)}catch{return String(v)}};" \
     "for(const level of ['log','info','warn','error','debug']){const old=console[level];console[level]=(...all)=>{say(level,all.map(show).join(' '));old.apply(console,all)}}" \
     "addEventListener('error',e=>{const at=e.target;say('error',at&&at!==window&&(at.src||at.href)?'not loaded: '+(at.src||at.href):e.message+' (line '+e.lineno+')')},true);" \
     "addEventListener('unhandledrejection',e=>say('error',show(e.reason)));"
WKWebViewConfiguration *wf_configuration(WFSlot *slot);
// What locks the crypto keys that pages of this store keep. Without it WebKit puts one into the keychain of the person.
void wf_keep_keys(WKWebsiteDataStore *s, NSData *key);
WKContentWorld *wf_world(void);
bool wf_app_shortcut(NSEvent *e, uint32_t *letter);

// guard.m
extern NSString *const WF_GUARD;
bool wf_is_local(NSURL *u);
// What a script can only hide, WebKit itself can leave out. Gives back the names that it does not know.
NSArray<NSString *> *wf_leave_out(WKPreferences *p, NSArray<NSString *> *names);
// Calls back on the main thread, with false when a guard could not be made.
NSArray<NSString *> *wf_guard(WKWebViewConfiguration *c, bool online, bool local, void (^then)(bool));

// notes.m
void wf_note(WFPlace *s, uint32_t kind, double a, double b, double c, double d, NSString *text);
bool wf_too_long(NSString *s);
void wf_picture(WFSlot *s, double width, double height, int why, NSData *png);
// A text, a zero, and a picture or nothing.
void wf_sight(WFPlace *s, uint32_t kind, double a, double b, double c, double d, NSString *text, NSData *png);
void wf_line(WFPlace *s, NSString *level, NSString *text);
void wf_wake_in(double seconds);
void wf_forget(uint64_t window, uint32_t n);
