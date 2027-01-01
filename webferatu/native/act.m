// An agent uses a page. Its clicks and keys go straight into the web view, past the window: so the mouse and the keys of the person stay where they are.
// A second pointer shows where. As soon as the person uses the page, all of it ends.
#include "panel.h"
#include "words.h"
#import <QuartzCore/QuartzCore.h>

enum { CLICK = 0, TWICE, HOVER, TYPE, KEYS, CHOOSE, SCROLL, WAIT };
enum { DONE = 0, GONE, COVERED, OUTSIDE, NOT_READY, CANNOT, TIME_UP };
enum { HAS_TEXT = 0, HAS_ELEMENT, AT_ADDRESS, IS_QUIET };
// Seconds. A page that loads gets `LOADS`; the person has to be quiet for `PERSON`; the pointer goes `LEAVES` after the last act.
static const double LOADS = 10, PERSON = 1, MOVES = 0.25, LEAVES = 3, AT_LEAST = 0.15, QUIET = 0.3, AT_MOST = 3, EVERY = 0.05, LOOKS = 0.25;

#define MINE "const e=back.get(id)?.deref();if(!e||!P(Node,'isConnected')(e))return {why:back.has(id)?1:0};const t=local(e),sort=t==='input'?P(HTMLInputElement,'type')(e):t;"
// What stands at a point, also in shadow roots, and if that belongs to `e`. Else some words for it.
#define HIT "const deep=(x,y)=>{let h=P(Document,'elementFromPoint')(document,x,y);while(h&&shadow(h)){const i=P(ShadowRoot,'elementFromPoint')(shadow(h),x,y)??P(DocumentFragment,'elementFromPoint')(shadow(h),x,y);if(!i||i===h||root(i)!==shadow(h))break;h=i}return h};" \
    "const over=(h,e)=>{for(let n=h;n;n=parent(n)??(type(n)===11?P(ShadowRoot,'host')(n):null))if(n===e)return true;const l=h&&type(h)===1&&near(h,'label');return !!l&&P(HTMLLabelElement,'control')(l)===e};" \
    "const say=h=>h?local(h)+' '+q(words(h,60)||label(h,'')):'nothing';" \
    "const v=visualViewport,z=v.scale,dx=top?v.offsetLeft:0,dy=top?v.offsetTop:0,W=innerWidth,H=innerHeight;"

// Who has the element: `why` 0 is somebody else, 1 is gone.
static NSString *const HAS_JS = @BASE_JS MINE "return {}";
// Where to click. It is moved into view first.
static NSString *const PLAN_JS = @BASE_JS MINE HIT
    // A list can use its rows again: then a name stands for the same element, but for something else to who reads it.
    "if(named){const now=label(e,role(e)),was=said.get(e);if(was!==undefined&&was!==now){said.set(e,now);return {why:1,say:'it says '+q(now)+' now'}}}"
    "if(P(Element,'matches')(e,':disabled')||attr(e,'aria-disabled')==='true')return {why:5,say:'it is disabled'};"
    "const menu=t==='select'&&!has(e,'multiple')&&!(+attr(e,'size')>1),own=['color','date','time','month','week','datetime-local'].includes(sort);"
    "if(press&&menu)return {why:5,say:'its menu would stop the app: use Choose'};if(press&&own)return {why:5,say:'it opens a window of macOS: use Type'};"
    "const boxes=()=>[...P(Element,'getClientRects')(e)].filter(b=>b.width>0&&b.height>0);let b=boxes()[0];if(!b)return {why:3,say:'it has no size'};"
    "const away=b=>b.x+b.width/2<0||b.y+b.height/2<0||b.x+b.width/2>W||b.y+b.height/2>H;if(away(b)||b.bottom>H&&b.height<H){P(Element,'scrollIntoView')(e,{block:'center',inline:'center',behavior:'instant'});b=boxes()[0]??b}"
    "let by='';for(const [i,j] of [[.5,.5],[.25,.5],[.75,.5],[.5,.25],[.5,.75]]){const x=b.x+b.width*i,y=b.y+b.height*j;if(x<0||y<0||x>=W||y>=H)continue;const h=deep(x,y);if(over(h,e))return {x:(x-dx)*z,y:(y-dy)*z,box:[(b.x-x)*z,(b.y-y)*z,b.width*z,b.height*z],own};by||=say(h)}"
    "return by?{why:2,say:by}:{why:3,say:'it cannot be brought into view'}";
// The same point, seen from the page around the frame.
static NSString *const AROUND_JS = @BASE_JS HIT
    "const e=[...all(document,'iframe')].find(f=>frame(f)===k);if(!e||window.length!==count)return {why:3,say:'its frame cannot be found'};if(turned(e))return {why:5,say:'its frame is turned'};"
    "const s=getComputedStyle(e),n=k=>parseFloat(s[k])||0,to=()=>{const b=box(e),w=b.width/P(HTMLElement,'offsetWidth')(e),h=b.height/P(HTMLElement,'offsetHeight')(e);return [b.x+(n('borderLeftWidth')+n('paddingLeft')+x)*w,b.y+(n('borderTopWidth')+n('paddingTop')+y)*h]};let [px,py]=to();"
    "if(px<0||py<0||px>=W||py>=H){scrollBy({left:px<0||px>=W?px-W/2:0,top:py<0||py>=H?py-H/2:0,behavior:'instant'});[px,py]=to()}"
    "if(px<0||py<0||px>=W||py>=H)return {why:3,say:'it cannot be brought into view'};const h=deep(px,py);if(h!==e)return {why:2,say:say(h)};return {x:(px-dx)*z,y:(py-dy)*z}";
static NSString *const TYPE_JS = @BASE_JS MINE
    "if(P(Element,'matches')(e,':disabled')||has(e,'readonly'))return {why:5,say:'it cannot be changed'};"
    "const put=(o,s)=>Object.getOwnPropertyDescriptor(o.prototype,'value').set.call(e,s),tell=k=>P(EventTarget,'dispatchEvent')(e,new Event(k,{bubbles:true,composed:true}));"
    "if(['color','date','time','month','week','datetime-local','range'].includes(sort)){const was=P(HTMLInputElement,'value')(e);put(HTMLInputElement,text);const now=P(HTMLInputElement,'value')(e);if(now!==text){put(HTMLInputElement,was);return {why:5,say:'it does not take this value'}}tell('input');tell('change');return {}}"
    "const field=t==='textarea'||t==='input'&&!['checkbox','radio','file','submit','button','reset','image','hidden'].includes(sort);if(!field&&!P(HTMLElement,'isContentEditable')(e))return {why:5,say:'it is no field for text'};"
    "P(HTMLElement,'focus')(e,{preventScroll:true});const o=t==='textarea'?HTMLTextAreaElement:HTMLInputElement;"
    "if(field){if(!add)P(o,'select')(e);else try{const n=P(o,'value')(e).length;P(o,'setSelectionRange')(e,n,n)}catch{}}else{const s=getSelection(),r=document.createRange();r.selectNodeContents(e);if(add)r.collapse(false);s.removeAllRanges();s.addRange(r)}"
    "const old=field?P(o,'value')(e):raw(e);if(text===''&&(add||old===''))return {};/* Else macOS makes other quotes, dashes and words of it. */ const was=attr(e,'spellcheck'),set=P(Element,'setAttribute');set(e,'spellcheck','false');const took=document.execCommand(text===''?'delete':'insertText',false,text);if(was===null)P(Element,'removeAttribute')(e,'spellcheck');else set(e,'spellcheck',was);return took?{}:{why:5,say:'the page did not take the text'}";
static NSString *const HOVER_JS = @BASE_JS "const e=back.get(id)?.deref();for(let i=0;i<20;i++){if(!e||P(Element,'matches')(e,':hover'))return {};await new Promise(r=>setTimeout(r,25))}return {why:5,say:'the page does not feel the mouse there'}";
static NSString *const CHOOSE_JS = @BASE_JS MINE
    "if(t!=='select')return {why:5,say:'it is no select: use Click'};if(P(Element,'matches')(e,':disabled'))return {why:5,say:'it is disabled'};"
    "const list=[...P(HTMLSelectElement,'options')(e)],value=P(HTMLOptionElement,'value'),o=list.find(o=>words(o,500)===text)??list.find(o=>value(o)===text);if(!o)return {why:5,say:'it has only: '+list.slice(0,40).map(o=>q(words(o,60))).join(', ')};if(P(Element,'matches')(o,':disabled'))return {why:5,say:'this option is disabled'};"
    "P(HTMLElement,'focus')(e,{preventScroll:true});if(P(HTMLOptionElement,'selected')(o))return {};Object.getOwnPropertyDescriptor(HTMLOptionElement.prototype,'selected').set.call(o,true);"
    "for(const k of ['input','change'])P(EventTarget,'dispatchEvent')(e,new Event(k,{bubbles:true,composed:true}));return {}";
static NSString *const SCROLL_JS = @BASE_JS
    "let e=id?back.get(id)?.deref():null;if(id&&!(e&&P(Node,'isConnected')(e)))return {why:back.has(id)?1:0};const page=document.scrollingElement??document.documentElement;"
    "for(;e&&e!==page;e=parent(e)??(type(e)===11?P(ShadowRoot,'host')(e):null)){if(type(e)!==1)continue;const s=getComputedStyle(e),can=(o,a,b)=>/auto|scroll/.test(o)&&a>b;if(down&&can(s.overflowY,e.scrollHeight,e.clientHeight)||right&&can(s.overflowX,e.scrollWidth,e.clientWidth))break}"
    "P(Element,'scrollBy')(e||page,{left:right,top:down,behavior:'instant'});return {}";
static NSString *const THERE_JS = @BASE_JS "try{return {there:[...all(document,text)].some(e=>P(Element,'checkVisibility')(e,{opacityProperty:true,visibilityProperty:true})!==false)}}catch{return {why:5,say:'this is no selector'}}";

static void in_s(double t, void (^f)(void)) { dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(t * NSEC_PER_SEC)), dispatch_get_main_queue(), f); }

// WebKit gives a page that gets a click the keys of the window. Not for a click of the agent.
static bool keeps_keys(WKWebView *p, BOOL on) {
    SEL set = NSSelectorFromString(@"_setShouldSuppressFirstResponderChanges:");
    if (![p respondsToSelector:set]) return false;
    ((void (*)(id, SEL, BOOL))[p methodForSelector:set])(p, set, on);
    return true;
}

// `super` is WebKit: an event that comes by this road is not one of the person.
@interface WFBrowser (Agent)
- (void)agent:(NSEvent *)e;
@end
@implementation WFBrowser (Agent)
- (void)agent:(NSEvent *)e {
    switch (e.type) {
        case NSEventTypeLeftMouseDown: [super mouseDown:e]; break;
        case NSEventTypeLeftMouseUp: [super mouseUp:e]; break;
        case NSEventTypeMouseMoved: {
            // A newer WebKit hears this only as the owner of its tracking area.
            bool told = false;
            for (NSTrackingArea *t in self.trackingAreas) if (t.owner != self && [t.owner respondsToSelector:@selector(mouseMoved:)]) { [t.owner mouseMoved:e]; told = true; }
            if (!told) [super mouseMoved:e];
            break;
        }
        case NSEventTypeKeyDown: [super keyDown:e]; break;
        case NSEventTypeKeyUp: [super keyUp:e]; break;
        default: break;
    }
}
@end

// The second pointer, with a frame around what it is about to use.
@interface WFGhost : NSView
@property (nonatomic) CALayer *around;
@property (nonatomic) CAShapeLayer *arrow;
@end
@implementation WFGhost
- (BOOL)isFlipped { return YES; }
- (NSView *)hitTest:(NSPoint)p { return nil; }
- (instancetype)initWithFrame:(NSRect)r {
    if (!(self = [super initWithFrame:r])) return nil;
    self.wantsLayer = YES; self.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    self.around = [CALayer layer]; self.arrow = [CAShapeLayer layer];
    CGColorRef color = NSColor.controlAccentColor.CGColor;
    self.around.borderColor = color; self.around.borderWidth = 2; self.around.cornerRadius = 4;
    CGMutablePathRef p = CGPathCreateMutable();
    CGPoint shape[] = { { 0, 0 }, { 0, 19 }, { 4.6, 14.6 }, { 7.8, 21.5 }, { 11, 20 }, { 7.9, 13.4 }, { 14, 13 } };
    CGPathAddLines(p, NULL, shape, sizeof shape / sizeof *shape); CGPathCloseSubpath(p);
    self.arrow.path = p; CGPathRelease(p);
    self.arrow.fillColor = color; self.arrow.strokeColor = NSColor.whiteColor.CGColor; self.arrow.lineWidth = 1.5; self.arrow.lineJoin = kCALineJoinRound;
    self.arrow.shadowOpacity = 0.35; self.arrow.shadowRadius = 2; self.arrow.shadowOffset = CGSizeMake(0, 1);
    self.arrow.position = CGPointMake(NSMidX(r), NSMidY(r));
    [self.layer addSublayer:self.around]; [self.layer addSublayer:self.arrow];
    return self;
}
- (void)go:(NSPoint)at around:(NSRect)r {
    [CATransaction begin]; [CATransaction setAnimationDuration:MOVES]; [CATransaction setDisableActions:NO];
    self.arrow.position = at; self.around.frame = NSInsetRect(r, -3, -3);
    [CATransaction commit];
}
@end

@interface WFAct : NSObject
@property (nonatomic) uint32_t ticket;
@property (nonatomic) int kind;
@property (nonatomic) NSPoint at;
@property (nonatomic) double a, b, began;
@property (nonatomic) NSString *on, *text, *before, *address;
@property (nonatomic) WKFrameInfo *frame;
@property (nonatomic) NSArray *around;
@property (nonatomic) uint64_t page;
@property (nonatomic) bool over, fixed;
@end
@implementation WFAct @end

// One act after the other.
@interface WFHands : NSObject
@property (nonatomic, weak) WFPanel *panel;
@property (nonatomic) NSMutableArray<WFAct *> *all;
@property (nonatomic) WFGhost *ghost;
@property (nonatomic) uint64_t acts;
@end

static NSEvent *mouse(NSEventType t, WKWebView *p, NSPoint at, int clicks) {
    return [NSEvent mouseEventWithType:t location:[p convertPoint:at toView:nil] modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:p.window.windowNumber context:nil eventNumber:0 clickCount:clicks pressure:t == NSEventTypeLeftMouseDown];
}
static NSDictionary<NSString *, NSArray *> *keys(void) {
    #define ARROW(c) ([NSString stringWithFormat:@"%C", (unichar)(c)])
    return @{ @"Enter": @[@"\r", @36], @"Tab": @[@"\t", @48], @"Escape": @[@"\x1b", @53], @"Backspace": @[@"\x7f", @51], @"Space": @[@" ", @49], @"Delete": @[ARROW(NSDeleteFunctionKey), @117],
        @"ArrowUp": @[ARROW(NSUpArrowFunctionKey), @126], @"ArrowDown": @[ARROW(NSDownArrowFunctionKey), @125], @"ArrowLeft": @[ARROW(NSLeftArrowFunctionKey), @123], @"ArrowRight": @[ARROW(NSRightArrowFunctionKey), @124],
        @"Home": @[ARROW(NSHomeFunctionKey), @115], @"End": @[ARROW(NSEndFunctionKey), @119], @"PageUp": @[ARROW(NSPageUpFunctionKey), @116], @"PageDown": @[ARROW(NSPageDownFunctionKey), @121] };
}

@implementation WFHands
- (bool)lives:(WFAct *)a { return !a.over && self.panel && !self.panel.dead && self.all.firstObject == a; }
- (void)add:(WFAct *)a { self.acts++; [self.all addObject:a]; if (self.all.count == 1) [self begin]; }
- (void)begin {
    WFAct *a = self.all.firstObject;
    if (!a) { [self rest]; return; }
    a.began = CACurrentMediaTime();
    [self start:a];
}
// The pointer stays for a moment: until then a click of the person takes over.
- (void)rest {
    uint64_t acts = self.acts;
    in_s(LEAVES, ^{ if (self.acts == acts && !self.all.count) [self leave]; });
}
- (void)leave { [self.ghost removeFromSuperview]; self.ghost = nil; }
- (bool)works { return self.all.count || self.ghost; }
- (void)stop { for (WFAct *a in self.all) a.over = true; [self.all removeAllObjects]; [self leave]; }

- (void)start:(WFAct *)a {
    WFPanel *s = self.panel; double now = CACurrentMediaTime();
    if (![self lives:a]) return;
    void (^later)(void) = ^{ in_s(EVERY, ^{ [self start:a]; }); };
    if (now - s.person < PERSON) { later(); return; }
    bool waits = a.kind == WAIT;
    if (s.stands_still) { [self end:a how:NOT_READY say:@"the page waits for an answer to its question"]; return; }
    if (!waits && (s.trouble || s.hidden || s.page.hidden || s.hung)) { [self end:a how:NOT_READY say:s.hidden ? @"the panel is not shown" : @"there is no page"]; return; }
    if (!waits && (s.loads_now || !s.page.backForwardList.currentItem)) { if (now - a.began > LOADS) [self end:a how:NOT_READY say:@"the page still loads"]; else later(); return; }
    if (!waits && !keeps_keys(s.page, YES)) { [self end:a how:CANNOT say:@"this macOS would take the keys from the person"]; return; }
    wf_words(s, false, ^(NSString *words) {
        if (![self lives:a]) return;
        a.before = words; a.address = s.page.URL.absoluteString; a.page = s.page.backForwardList.currentItem.hash;
        if (waits) [self look:a];
        else if (a.kind == KEYS) [self press:a];
        else if (a.on.length) [self find:a];
        else if (a.kind == SCROLL && a.at.x < 0) [self script:a js:SCROLL_JS with:@{ @"id": @"", @"right": @(a.a), @"down": @(a.b) }];
        else [self take:a];
    });
}

// Which frame has the element with this name, and the way to it.
- (void)find:(WFAct *)a {
    wf_frames(self.panel.page, ^(id tree) {
        NSMutableArray *all = [NSMutableArray arrayWithObject:@[NSNull.null, @[]]];
        void (^__block add)(id, NSArray *);
        void (^walk)(id, NSArray *) = ^(id node, NSArray *way) {
            NSArray *in = [node respondsToSelector:@selector(childFrames)] ? [node valueForKey:@"childFrames"] : nil;
            for (NSUInteger k = 0; k < in.count && all.count < 60; k++) {
                WKFrameInfo *f = wf_info(in[k]);
                if (!f) continue;
                NSArray *inner = [@[@[way.count ? way[0][3] : NSNull.null, @(k), @(in.count), f]] arrayByAddingObjectsFromArray:way];
                [all addObject:@[f, inner]];
                add(in[k], inner);
            }
        };
        add = walk;
        if (tree) walk(tree, @[]);
        add = nil;
        [self try:a frames:all gone:false];
    });
}
- (void)try:(WFAct *)a frames:(NSMutableArray *)all gone:(bool)gone {
    if (![self lives:a]) return;
    NSArray *f = all.firstObject;
    if (!f) { [self end:a how:GONE say:gone ? @"" : @"no page here ever had this name: look again"]; return; }
    [all removeObjectAtIndex:0];
    WKFrameInfo *info = f[0] == NSNull.null ? nil : f[0];
    wf_ask(self.panel.page, info, HAS_JS, @{ @"id": a.on, @"from": @0 }, wf_world(), ^(NSDictionary *r) {
        if (!r || r[@"why"]) { [self try:a frames:all gone:gone || [r[@"why"] intValue] == GONE]; return; }
        a.frame = info; a.around = f[1];
        [self use:a];
    });
}
// By place: what stands there.
- (void)take:(WFAct *)a {
    double zoom = self.panel.page.pageZoom;
    if (!NSPointInRect(a.at, self.panel.page.bounds)) { [self end:a how:OUTSIDE say:@"this is not in the panel"]; return; }
    wf_at(self.panel, NSMakePoint(a.at.x / zoom, a.at.y / zoom), true, ^(NSDictionary *found, WKFrameInfo *f) {
        if (![self lives:a]) return;
        if (!found) { [self end:a how:GONE say:@"nothing stands there"]; return; }
        a.on = found[@"name"]; a.frame = f; a.fixed = true;
        [self use:a];
    });
}
- (void)use:(WFAct *)a {
    if (a.kind == SCROLL) { [self script:a js:SCROLL_JS with:@{ @"id": a.on, @"right": @(a.a), @"down": @(a.b) }]; return; }
    [self plan:a then:^(NSPoint at, NSRect r, bool own) {
        [self show:at around:r];
        in_s(MOVES + 0.05, ^{
            if (![self lives:a]) return;
            // It may have moved meanwhile.
            [self plan:a then:^(NSPoint at, NSRect r, bool own) { [self show:at around:r]; [self act:a at:at own:own]; }];
        });
    }];
}
- (void)plan:(WFAct *)a then:(void (^)(NSPoint, NSRect, bool))then {
    bool press = a.kind == CLICK || a.kind == TWICE;
    wf_ask(self.panel.page, a.frame, PLAN_JS, @{ @"id": a.on, @"from": @0, @"press": @(press), @"named": @(!a.fixed), @"top": @(a.frame == nil) }, wf_world(), ^(NSDictionary *r) {
        if (![self lives:a]) return;
        // The app named the place, so what covers it there is what it meant.
        if (a.fixed && [r[@"why"] intValue] != CANNOT) { then(a.at, NSMakeRect(a.at.x - 8, a.at.y - 8, 16, 16), [r[@"own"] boolValue]); return; }
        if (!r || r[@"why"]) { [self end:a how:r ? [r[@"why"] intValue] ?: GONE : NOT_READY say:r[@"say"]]; return; }
        [self out:a from:0 at:NSMakePoint([r[@"x"] doubleValue], [r[@"y"] doubleValue]) then:^(NSPoint at) {
            double zoom = self.panel.page.pageZoom; NSArray *b = r[@"box"];
            at = NSMakePoint(at.x * zoom, at.y * zoom);
            then(at, NSMakeRect(at.x + [b[0] doubleValue] * zoom, at.y + [b[1] doubleValue] * zoom, [b[2] doubleValue] * zoom, [b[3] doubleValue] * zoom), [r[@"own"] boolValue]);
        }];
    });
}
- (void)out:(WFAct *)a from:(NSUInteger)i at:(NSPoint)at then:(void (^)(NSPoint))then {
    if (i >= a.around.count) { then(at); return; }
    NSArray *w = a.around[i]; WKFrameInfo *f = w[0] == NSNull.null ? nil : w[0];
    wf_ask(self.panel.page, f, AROUND_JS, @{ @"from": @0, @"k": w[1], @"count": w[2], @"x": @(at.x), @"y": @(at.y), @"top": @(f == nil) }, wf_world(), ^(NSDictionary *r) {
        if (![self lives:a]) return;
        if (!r || r[@"why"]) { [self end:a how:r ? [r[@"why"] intValue] : NOT_READY say:r[@"say"]]; return; }
        [self out:a from:i + 1 at:NSMakePoint([r[@"x"] doubleValue], [r[@"y"] doubleValue]) then:then];
    });
}
- (void)show:(NSPoint)at around:(NSRect)r {
    WFPanel *s = self.panel;
    if (!self.ghost) { self.ghost = [[WFGhost alloc] initWithFrame:s.box.bounds]; [s.box addSubview:self.ghost positioned:NSWindowAbove relativeTo:s.page]; }
    [self.ghost go:at around:r];
}
// For the page it is a click: it may open one window.
- (void)counts { self.panel.spent = false; self.panel.touched = CACurrentMediaTime(); self.panel.answered = 0; [self.panel watch]; }
- (void)act:(WFAct *)a at:(NSPoint)at own:(bool)own {
    WFBrowser *p = (WFBrowser *)self.panel.page;
    [p agent:mouse(NSEventTypeMouseMoved, p, at, 0)];
    bool click = a.kind == CLICK || a.kind == TWICE || (a.kind == TYPE && !own);
    if (click) [self counts];
    for (int n = 1; click && n <= (a.kind == TWICE ? 2 : 1); n++) { [p agent:mouse(NSEventTypeLeftMouseDown, p, at, n)]; [p agent:mouse(NSEventTypeLeftMouseUp, p, at, n)]; }
    [self handled:a then:^{ [self go_on:a]; }];
}
// The page answers a mouse when it can. One that asks the person something does not answer until then.
- (void)handled:(WFAct *)a then:(void (^)(void))then {
    SEL after = NSSelectorFromString(@"_doAfterProcessingAllPendingMouseEvents:"); WKWebView *p = self.panel.page; double since = CACurrentMediaTime();
    __block bool heard = ![p respondsToSelector:after];
    if (!heard) ((void (*)(id, SEL, void (^)(void)))[p methodForSelector:after])(p, after, ^{ heard = true; });
    [self until:^bool { return heard || self.panel.stands_still || CACurrentMediaTime() - since > AT_MOST; } of:a then:then];
}
- (void)until:(bool (^)(void))right of:(WFAct *)a then:(void (^)(void))then {
    if (![self lives:a]) return;
    if (right()) then(); else in_s(0.02, ^{ [self until:right of:a then:then]; });
}
- (void)go_on:(WFAct *)a {
    if (a.kind == TYPE) [self script:a js:TYPE_JS with:@{ @"id": a.on, @"text": a.text, @"add": @(a.a != 0) }];
    else if (a.kind == CHOOSE) [self script:a js:CHOOSE_JS with:@{ @"id": a.on, @"text": a.text }];
    else if (a.kind == HOVER) [self script:a js:HOVER_JS with:@{ @"id": a.on }];
    else [self settle:a];
}
- (void)press:(WFAct *)a {
    NSArray *k = keys()[a.text]; WFBrowser *p = (WFBrowser *)self.panel.page;
    if (!k) { [self end:a how:CANNOT say:[@"keys: " stringByAppendingString:[[keys().allKeys sortedArrayUsingSelector:@selector(compare:)] componentsJoinedByString:@", "]]]; return; }
    [self counts];
    // WebKit sends a key that the page does not use to the app again. Without a window it does not reach the field of the person.
    for (NSNumber *t in @[@(NSEventTypeKeyDown), @(NSEventTypeKeyUp)])
        [p agent:[NSEvent keyEventWithType:t.unsignedIntegerValue location:NSZeroPoint modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:0 context:nil characters:k[0] charactersIgnoringModifiers:k[0] isARepeat:NO keyCode:[k[1] unsignedShortValue]]];
    [self settle:a];
}
- (void)script:(WFAct *)a js:(NSString *)js with:(NSDictionary *)with {
    NSMutableDictionary *all = [with mutableCopy]; all[@"from"] = @0;
    __block bool heard = false;
    void (^done)(NSDictionary *) = ^(NSDictionary *r) {
        if (heard || ![self lives:a]) return;
        heard = true;
        if (r[@"why"]) [self end:a how:[r[@"why"] intValue] ?: GONE say:r[@"say"]]; else [self settle:a];
    };
    // It may ask the person something, and wait for that.
    in_s(AT_MOST, ^{ done(nil); });
    wf_ask(self.panel.page, a.frame, js, all, wf_world(), done);
}

- (bool)quiet:(double)since {
    WFPanel *s = self.panel; double now = CACurrentMediaTime(); bool open = s.loads_now;
    for (NSNumber *t in s.loads.allValues) open |= now - t.doubleValue < AT_MOST;
    return !open && now - since > AT_LEAST && now - s.asked_web > QUIET;
}
// What came of it. The page gets a moment to change.
- (void)settle:(WFAct *)a { [self settle:a since:CACurrentMediaTime()]; }
- (void)settle:(WFAct *)a since:(double)since {
    if (![self lives:a]) return;
    WFPanel *s = self.panel;
    if (s.stands_still || s.page.hidden) { [self end:a how:DONE say:@"" after:a.before]; return; }
    if (![self quiet:since] && CACurrentMediaTime() - since < AT_MOST) { in_s(EVERY, ^{ [self settle:a since:since]; }); return; }
    wf_words(s, true, ^(NSString *words) { if ([self lives:a]) [self end:a how:DONE say:@"" after:s.stands_still ? a.before : words]; });
}
- (void)look:(WFAct *)a {
    if (![self lives:a]) return;
    WFPanel *s = self.panel; int until = (int)a.at.x;
    void (^found)(bool) = ^(bool yes) {
        if (![self lives:a]) return;
        if (yes) [self settle:a since:0];
        else if (CACurrentMediaTime() - a.began > a.a) [self end:a how:TIME_UP say:@""];
        else in_s(LOOKS, ^{ [self look:a]; });
    };
    if (until == IS_QUIET) found([self quiet:a.began]);
    else if (until == AT_ADDRESS) found(!s.loads_now && !s.trouble && [s.page.URL.absoluteString containsString:a.text]);
    else if (s.stands_still) found(false);
    else if (until == HAS_TEXT) wf_words(s, false, ^(NSString *words) { found([words containsString:a.text]); });
    else wf_ask(s.page, nil, THERE_JS, @{ @"from": @0, @"text": a.text }, wf_world(), ^(NSDictionary *r) { if (r[@"why"] && [self lives:a]) [self end:a how:CANNOT say:r[@"say"]]; else found([r[@"there"] boolValue]); });
}
- (void)end:(WFAct *)a how:(int)how say:(NSString *)say { [self end:a how:how say:say after:nil]; }
- (void)end:(WFAct *)a how:(int)how say:(NSString *)say after:(NSString *)after {
    if (![self lives:a]) return;
    WFPanel *s = self.panel; WKWebView *p = s.page;
    a.over = true;
    [self.all removeObjectAtIndex:0];
    bool other = a.address && (![a.address isEqual:p.URL.absoluteString ?: @""] || a.page != p.backForwardList.currentItem.hash);
    wf_note(s, DID, a.ticket, how, (other ? 1 : 0) | (s.questions.count ? 2 : 0), 0, [@[say ?: @"", after ? a.before ?: @"" : @"", after ?: @""] componentsJoinedByString:@"\x1e"]);
    [self begin];
}
@end

@implementation WFPanel (Acts)
- (void)used_by_person {
    self.person = CACurrentMediaTime();
    if (!self.hands) return;
    keeps_keys(self.page, NO);
    if (!self.hands.works) return;
    [self.hands stop];
    wf_note(self, TAKEN, 0, 0, 0, 0, nil);
}
- (void)ends_acting { [self.hands stop]; self.hands = nil; }
@end

void webferatu_act(uint64_t window, uint32_t n, uint32_t ticket, uint32_t kind, float x, float y, float a, float b, const uint8_t *text, size_t len) { @autoreleasepool {
    WFPlace *s = wf_find(window, n);
    if (![s isKindOfClass:WFPanel.class]) return;
    WFPanel *p = (WFPanel *)s; WFAct *act = [WFAct new];
    NSArray<NSString *> *t = [wf_text(text, len) componentsSeparatedByString:@"\x1f"];
    act.ticket = ticket; act.kind = (int)kind; act.at = NSMakePoint(x, y); act.a = a; act.b = b; act.on = t[0]; act.text = t.count > 1 ? t[1] : @"";
    if (!p.hands) { p.hands = [WFHands new]; p.hands.panel = p; p.hands.all = [NSMutableArray new]; }
    [p.hands add:act];
} }

void webferatu_no_acts(uint64_t window, uint32_t n) { @autoreleasepool {
    WFPlace *s = wf_find(window, n);
    if ([s isKindOfClass:WFPanel.class]) [((WFPanel *)s).hands stop];
} }
