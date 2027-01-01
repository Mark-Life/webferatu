// What an agent and a person see of a page: a tree in words, a picture, and what stands at a point.
// The scripts run in a world of their own: the page can neither find nor change them. What they read is still what the page says of itself.
#include "panel.h"
#import <QuartzCore/QuartzCore.h>

// A page is at rest when it asked the web for nothing for `QUIET` seconds. One that loads gets `LOADS`, another `AT_MOST`. A request older than that is one that stays open.
static const double QUIET = 0.5, AT_MOST = 3, LOADS = 10, EVERY = 0.1, ANSWERS = 4;
// Letters of the whole tree, frames, and how deep these may stand in each other. `BLOCK`: names kept free while the page answers.
enum { LETTERS = 30000, FRAMES = 30, DEEP = 5, BLOCK = 5000 };

// `P` takes each function from its prototype: in a form, a field called `children` would hide that of the form.
#define BASE_JS \
    "const P=(o,k)=>{const d=o&&Object.getOwnPropertyDescriptor(o.prototype,k);return d?Function.prototype.call.bind(d.get||d.value):()=>undefined};" \
    "const type=P(Node,'nodeType'),parent=P(Node,'parentNode'),nodes=P(Node,'childNodes'),root=P(Node,'getRootNode'),raw=P(Node,'textContent'),attr=P(Element,'getAttribute'),has=P(Element,'hasAttribute'),local=P(Element,'localName'),shadow=P(Element,'shadowRoot'),box=P(Element,'getBoundingClientRect'),near=P(Element,'closest'),inner=P(HTMLElement,'innerText');" \
    "const all=(r,s)=>(type(r)===9?P(Document,'querySelectorAll'):type(r)===11?P(DocumentFragment,'querySelectorAll'):P(Element,'querySelectorAll'))(r,s);" \
    "const clean=(s,n)=>{s=String(s??'').slice(0,n*4).replace(/[\\s\\p{Cc}\\p{Cs}]+/gu,' ').trim();return s.length>n?s.slice(0,n).replace(/\\p{Cs}$/u,'')+'...':s};" \
    "const words=(e,n)=>clean(inner(e)??raw(e),n),q=s=>JSON.stringify(s);" \
    "const names=globalThis[Symbol.for('webferatu')]??=new WeakMap;let next=from;const name=e=>{let n=names.get(e);if(!n)names.set(e,n='e'+ ++next);return n};" \
    /* The role of an element that a person can use, or nothing. */ \
    "const INPUTS={checkbox:'checkbox',radio:'radio',range:'slider',file:'file',submit:'button',button:'button',reset:'button',image:'button',color:'color',password:'password',hidden:''},ROLES=['button','link','tab','menuitem','menuitemcheckbox','menuitemradio','checkbox','radio','switch','option','combobox','textbox','searchbox','slider','spinbutton','treeitem'];" \
    "const pointer=e=>e&&type(e)===1&&getComputedStyle(e).cursor==='pointer';" \
    "const role=e=>{const t=local(e),r=attr(e,'role');if(t==='input')return INPUTS[P(HTMLInputElement,'type')(e)]??'textbox';if(ROLES.includes(r))return r;if(t==='a'&&has(e,'href'))return 'link';if(t==='button'||t==='summary')return 'button';if(t==='select')return 'combobox';if(t==='textarea')return 'textbox';" \
     "const edit=attr(e,'contenteditable');if(edit!==null&&edit!=='false')return 'textbox';return t!=='label'&&(has(e,'onclick')||+attr(e,'tabindex')>=0&&has(e,'tabindex')||pointer(e)&&!pointer(parent(e)))?'clickable':''};" \
    "const find=(e,id)=>all(root(e),'#'+CSS.escape(id))[0];" \
    "const label=(e,r)=>{const by=clean((attr(e,'aria-labelledby')??'').split(' ').filter(Boolean).map(i=>find(e,i)).filter(Boolean).map(x=>words(x,120)).join(' '),120),t=local(e);let s=by||clean(attr(e,'aria-label'),120);if(s)return s;" \
     "if(t==='input'||t==='select'||t==='textarea'){const id=attr(e,'id'),l=near(e,'label')??(id&&all(root(e),'label[for='+CSS.escape(id)+']')[0]);s=l?words(l,120):'';if(!s&&r==='button')s=clean(P(HTMLInputElement,'value')(e),120)}else if(r!=='textbox')s=words(e,120);" \
     "const img=s?null:all(e,'img[alt],[aria-label],title')[0];return s||clean(attr(e,'placeholder')||attr(e,'title')||attr(e,'alt')||(img&&(attr(img,'alt')||attr(img,'aria-label')||raw(img)))||attr(e,'name'),120)};" \
    /* The frame that stands in this element has the same number among the frames of its page. */ \
    "const frame=e=>{const w=P(HTMLIFrameElement,'contentWindow')(e);for(let k=0;k<window.length;k++)if(window[k]===w)return k;return -1};"

static NSString *const TREE_JS = @BASE_JS
    "const SKIP=['script','style','noscript','template','head','iframe','svg'],PARTS={nav:'navigation',main:'main',form:'form',dialog:'dialog',aside:'aside',header:'header',footer:'footer',table:'table'},USE='a[href],button,input,select,textarea,summary,[role],[tabindex],[onclick],[contenteditable]';"
    "const out=[],frames=[];let left=most,count=20000,cut=false,run='',dark=false;"
    "const put=(d,s)=>{left-=s.length+1+2*Math.min(d,20);if(left<0)cut=true;else out.push(' '.repeat(2*Math.min(d,20))+s)},flush=d=>{const s=clean(run,1000);run='';if(s)put(d,q(s)+(dark?' unseen':''))};"
    "const edits=e=>{const v=attr(e,'contenteditable');return v!==null&&v!=='false'},state=(e,r)=>{const t=local(e),a=[];if(edits(e))a.push('= '+q(words(e,1000)));if(t==='input'){const v=P(HTMLInputElement,'value')(e);if(r==='password'){if(v)a.push('filled')}else if(r==='checkbox'||r==='radio'){if(P(HTMLInputElement,'checked')(e))a.push('checked')}else if(r==='file')a.push(P(HTMLInputElement,'files')(e)?.length?'filled':'empty');else if(r!=='button')a.push('= '+q(clean(v,200)))}"
     "if(t==='textarea')a.push('= '+q(clean(P(HTMLTextAreaElement,'value')(e),200)));if(t==='select'){const o=P(HTMLSelectElement,'selectedOptions')(e);a.push('= '+q([...o].map(x=>words(x,80)).join(', ')))}"
     "for(const k of ['checked','selected','pressed','expanded']){const v=attr(e,'aria-'+k);if(v==='true')a.push(k);else if(v==='false'&&k==='expanded')a.push('closed')}if(has(e,'disabled')||attr(e,'aria-disabled')==='true')a.push('disabled');if(dark)a.push('unseen');return a.length?' '+a.join(' '):''};"
    /* Words that a person cannot see: no size, cut to nothing, or outside of the page. */ \
    "const lost=(e,s)=>{if(s.fontSize==='0px')return true;const b=box(e);return (b.width<=1||b.height<=1)&&s.overflowX!=='visible'&&s.overflowY!=='visible'||b.width>0&&b.height>0&&(b.right+scrollX<=0||b.bottom+scrollY<=0)};"
    "const into=(e,d,mute)=>{const s=shadow(e);let list=s?nodes(s):nodes(e);if(!s&&local(e)==='slot'){const a=P(HTMLSlotElement,'assignedNodes')(e,{flatten:true});if(a?.length)list=a}for(const n of list)walk(n,d,mute)};"
    "const walk=(n,d,mute)=>{if(cut)return;if(--count<0||d>300){cut=true;return}const k=type(n);if(k===3){if(!mute&&run.length<4000)run+=raw(n);return}if(k!==1)return;const was=dark,style=getComputedStyle(n);if(style.display!=='contents'&&!was&&lost(n,style)){flush(d);dark=true;part(n,d,style);flush(d);dark=was}else part(n,d,style)};"
    "const part=(n,d,style)=>{"
     "const t=local(n),field=t==='input'||t==='select'||t==='textarea',mute=style.visibility!=='visible';if(style.display!=='contents'&&P(Element,'checkVisibility')(n,{opacityProperty:!field})===false)return;if(mute){into(n,d,true);return}"
     "if(t==='iframe'){flush(d);put(d,'frame '+q(clean(attr(n,'title')||attr(n,'name'),120)));const k=frame(n);if(!cut&&k>=0)frames.push([out.length-1,k]);return}"
     "const r=role(n);if(r&&r!=='clickable'){flush(d);const holds=!field&&!edits(n)&&[...all(n,USE)].some(role),own=holds&&clean(attr(n,'aria-label')||[...nodes(n)].filter(x=>type(x)===3).map(raw).join(' '),120);put(d,r+' '+q(own||label(n,r))+' '+name(n)+state(n,r));if(holds){into(n,d+1);flush(d+1)}return}"
     "const level=/^h[1-6]$/.test(t)?t[1]:attr(n,'role')==='heading'?attr(n,'aria-level')??'2':'',part=PARTS[t]??({navigation:1,main:1,dialog:1,alertdialog:1,alert:1,status:1}[attr(n,'role')]&&attr(n,'role'));"
     "const open=r||part||(level&&all(n,USE).length);if(level&&!open){flush(d);put(d,'heading '+level+' '+q(words(n,300)));return}"
     "if(open){flush(d);const at=out.length,l=r||part?clean(attr(n,'aria-label'),120):'';put(d,(r||part||'heading '+level)+(l?' '+q(l):'')+(r?' '+name(n)+state(n,r):''));into(n,d+1);flush(d+1);if(part&&!r&&out.length===at+1)out.pop();return}"
     "if(t==='img'){const a=clean(attr(n,'alt'),200);if(a){flush(d);put(d,'image '+q(a))}return}if(t==='canvas'||t==='video'||t==='audio'){flush(d);put(d,t+' '+q(clean(attr(n,'aria-label'),120)));return}if(t==='br'){run+=' ';return}if(SKIP.includes(t))return;"
     "const block=!style.display.startsWith('inline')&&style.display!=='contents';if(block)flush(d);into(n,d);if(block)flush(d)};"
    "if(document.documentElement){walk(document.documentElement,0);flush(0)}return {out,frames,count:window.length,next,cut,left}";

// Pinched with two fingers, the page shows a part of itself: `visualViewport` knows which.
static NSString *const AT_JS = @BASE_JS
    "const v=visualViewport,z=v.scale,left=top?v.offsetLeft:0,up=top?v.offsetTop:0,px=x/z+left,py=y/z+up,out=b=>[(b.x-left)*z,(b.y-up)*z,b.width*z,b.height*z];"
    "let e=P(Document,'elementFromPoint')(document,px,py);while(e&&shadow(e)){const i=P(ShadowRoot,'elementFromPoint')(shadow(e),px,py)??P(DocumentFragment,'elementFromPoint')(shadow(e),px,py);if(!i||i===e||root(i)!==shadow(e))break;e=i}if(!e)return null;"
    "if(local(e)==='iframe'){const k=frame(e);let turned=false;for(let n=e;n&&type(n)===1;n=parent(n)){const m=getComputedStyle(n).transform;if(m!=='none'&&!/^matrix\\([^,]+, 0, 0, /.test(m))turned=true}if(k>=0&&!turned){const b=box(e),s=getComputedStyle(e),n=k=>parseFloat(s[k])||0,w=b.width/P(HTMLElement,'offsetWidth')(e),h=b.height/P(HTMLElement,'offsetHeight')(e);return {inner:k,count:window.length,scale:[w*z,h*z],out:out({x:b.x+(n('borderLeftWidth')+n('paddingLeft'))*w,y:b.y+(n('borderTopWidth')+n('paddingTop'))*h,width:0,height:0})}}}"
    "while(e instanceof SVGElement&&local(e)!=='svg'&&parent(e)&&type(parent(e))===1)e=parent(e);"
    "const found={box:out(box(e))};if(!full)return found;"
    "const one=(r,s)=>all(r,s).length===1,up1=e=>{const p=parent(e);return p&&type(p)===1?p:null};"
    "const within=e=>{const r=root(e),parts=[];for(let n=e;n;n=up1(n)){const id=attr(n,'id'),test=attr(n,'data-testid'),t=CSS.escape(local(n)),short=id&&one(r,'#'+CSS.escape(id))?'#'+CSS.escape(id):test&&one(r,'[data-testid='+CSS.escape(test)+']')?'[data-testid='+CSS.escape(test)+']':'';if(short){parts.unshift(short);break}"
     "const p=parent(n),list=p?[...nodes(p)].filter(x=>type(x)===1&&local(x)===local(n)):[n];parts.unshift(list.length>1?t+':nth-of-type('+(list.indexOf(n)+1)+')':t);if(one(r,parts.join(' > ')))break}"
     "const host=type(r)===11?P(ShadowRoot,'host')(r):null;return (host?within(host)+' >>> ':'')+parts.join(' > ')};"
    "const path=[];for(let n=e;;){const p=parent(n);if(!p)break;if(type(p)===11){path.unshift(-1,[...nodes(p)].filter(x=>type(x)===1).indexOf(n));n=P(ShadowRoot,'host')(p);if(!n)break}else{path.unshift([...nodes(p)].filter(x=>type(x)===1).indexOf(n));if(type(p)!==1)break;n=p}}"
    "const secret=local(e)==='input'&&P(HTMLInputElement,'type')(e)==='password';let html='<'+local(e);for(const a of P(Element,'attributes')(e))if(!(secret&&a.name==='value'))html+=' '+a.name+'='+q(clean(a.value,100));"
    "const r=role(e);Object.assign(found,{name:name(e),next,selector:within(e).slice(0,1000),text:(words(e,500)||label(e,r)).slice(0,503),html:clean(html+'>',500),path,address:top?'':String(location.href).slice(0,2000)});return found";

// In the world of the page, as React keeps its notes there. Only a build for development has the line. React 18 knows it itself; React 19 has the stack of the call that made the element, and its module the way back to the file.
static NSString *const SOURCE_JS =
    @"let e=document;for(const i of path){e=i<0?e.shadowRoot:e.children[i];if(!e)return null}"
     "let f;for(;e&&!f;e=e.parentElement){const k=Object.keys(e).find(k=>k.startsWith('__reactFiber$')||k.startsWith('__reactInternalInstance$'));f=k&&e[k]}if(!f||!('_debugOwner' in f))return null;"
     "const title=(t,n=0)=>n>5?'':typeof t==='function'?t.displayName||t.name:t&&typeof t==='object'?t.displayName||title(t.render||t.type,n+1):'';let c=f;while(c&&!title(c.type))c=c.return;const who=c?title(c.type):'';"
     "let s=f;while(s&&!s._debugSource&&!s._debugStack)s=s.return;if(!s)return [who,'',0,0];if(s._debugSource){const d=s._debugSource;return [who,d.fileName,d.lineNumber,d.columnNumber??0]}"
     "const calls=[];for(const l of String(s._debugStack.stack??s._debugStack).split('\\n')){const m=/(https?:\\/\\/[^\\s()]+):(\\d+):(\\d+)\\)?$/.exec(l);if(m&&!m[1].includes('/node_modules/')&&(!m[1].includes('/@')||m[1].includes('/@fs/')))calls.push(m)}const maps={};"
     // In a bundle React has the address of the app too: only the map tells them apart.
     "try{for(const at of calls.slice(0,10)){if(!maps[at[1]]){const code=await (await fetch(at[1])).text(),i=code.lastIndexOf('sourceMappingURL=');if(i<0)return [who,'',0,0];maps[at[1]]=await (await fetch(new URL(code.slice(i+17).split(/\\s/)[0],at[1]))).json()}const map=maps[at[1]];"
     "const A='ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/',lines=map.mappings.split(';');let src=0,line=0,col=0,hit;"
     "for(let g=0;g<+at[2]&&g<lines.length;g++){let gen=0;for(const seg of lines[g].split(',')){const v=[];let n=0,b=0;for(const ch of seg){const d=A.indexOf(ch);n|=(d&31)<<b;b+=5;if(d<32){v.push(n&1?-(n>>1):n>>1);n=b=0}}if(!v.length)continue;gen+=v[0];if(v.length<4)continue;src+=v[1];line+=v[2];col+=v[3];if(g===+at[2]-1&&(gen<at[3]||!hit))hit=[src,line+1,col+1]}}"
     "if(!hit)return [who,'',0,0];const own=new URL(at[1]).pathname,file=new URL(map.sources[hit[0]],at[1]).pathname,name=decodeURIComponent(file);if(name.includes('/node_modules/'))continue;return [who,name.startsWith('/@fs/')?name.slice(4):file===own?name.slice(1):name,hit[1],hit[2]]}return [who,'',0,0]}catch{return [who,'',0,0]}";

static void ask(WKWebView *p, WKFrameInfo *f, NSString *js, NSDictionary *with, WKContentWorld *world, void (^then)(id)) {
    [p callAsyncJavaScript:js arguments:with inFrame:f inContentWorld:world completionHandler:^(id r, NSError *e) { then(e ? nil : r); }];
}

// WebKit tells which frames a page has, in the order in which the page counts them. nil: an old WebKit, or the two do not agree.
static void tree_of_frames(WKWebView *p, void (^then)(id)) {
    SEL get = NSSelectorFromString(@"_frames:");
    if ([p respondsToSelector:get]) ((void (*)(id, SEL, void (^)(id)))[p methodForSelector:get])(p, get, then); else then(nil);
}
static id child_of(id node, NSNumber *k, NSNumber *count) {
    NSArray *all = [node respondsToSelector:@selector(childFrames)] ? [node valueForKey:@"childFrames"] : nil;
    return all.count == count.unsignedIntegerValue && k.unsignedIntegerValue < all.count ? all[k.unsignedIntegerValue] : nil;
}
static WKFrameInfo *info_of(id node) { return [node respondsToSelector:@selector(info)] ? [node valueForKey:@"info"] : nil; }

static uint32_t take_names(WFPanel *s) { uint32_t from = s.names; s.names += BLOCK; return from; }
static void used_names(WFPanel *s, uint32_t from, NSNumber *last) { if (last && s.names == from + BLOCK) s.names = last.unsignedIntValue; }

// One `see`.
@interface WFLook : NSObject
@property (nonatomic, weak) WFPanel *panel;
@property (nonatomic) uint32_t ticket;
@property (nonatomic) double began;
@property (nonatomic) NSMutableArray<NSString *> *lines;
@property (nonatomic) long left, frames;
@property (nonatomic) bool cut, done;
@end
@implementation WFLook
- (void)in:(double)t do:(void (^)(void))f { dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(t * NSEC_PER_SEC)), dispatch_get_main_queue(), f); }
- (void)end:(NSData *)png size:(NSSize)size {
    if (self.done) return;
    self.done = true;
    NSString *text = [self.lines componentsJoinedByString:@"\n"] ?: @"";
    if (self.panel && !self.panel.dead) wf_sight(self.panel, SAW, self.ticket, size.width, size.height, (self.cut ? 1 : 0) | (self.lines || self.panel.page.hidden ? 0 : 2), text, png);
}
- (bool)rests {
    WFPanel *s = self.panel; double now = CACurrentMediaTime(), waited = now - self.began;
    if (s.page.loading || s.trouble) return waited > LOADS || (s.trouble && !s.page.loading);
    bool open = false;
    for (NSNumber *t in s.loads.allValues) open |= now - t.doubleValue < AT_MOST;
    return waited > AT_MOST || (!open && now - s.asked_web > QUIET);
}
- (void)wait {
    if (!self.panel || self.panel.dead) return;
    if (!self.rests) { [self in:EVERY do:^{ [self wait]; }]; return; }
    WKWebView *p = self.panel.page;
    if (p.hidden) { [self end:nil size:NSZeroSize]; return; }
    [self in:ANSWERS do:^{ [self end:nil size:NSZeroSize]; }];
    tree_of_frames(p, ^(id root) { [self read:nil node:root deep:0 then:^(NSArray *lines) {
        self.lines = [lines mutableCopy];
        wf_shoot(p, p.bounds, ^(NSData *png, NSSize size) { [self end:png size:size]; });
    }]; });
}
- (void)read:(WKFrameInfo *)f node:(id)node deep:(int)deep then:(void (^)(NSArray *))then {
    WFPanel *s = self.panel;
    if (!s.page || s.dead) return;
    uint32_t from = take_names(s);
    ask(s.page, f, TREE_JS, @{ @"from": @(from), @"most": @(MAX(self.left, 0)) }, wf_world(), ^(NSDictionary *r) {
        if (!r) { then(f ? @[] : nil); return; }
        used_names(s, from, r[@"next"]);
        self.cut |= [r[@"cut"] boolValue];
        self.left = [r[@"left"] longValue];
        [self fill:[r[@"out"] mutableCopy] from:[r[@"frames"] mutableCopy] count:r[@"count"] node:node deep:deep then:then];
    });
}
// From the last to the first, so the lines that are not yet done keep their numbers.
- (void)fill:(NSMutableArray *)lines from:(NSMutableArray *)frames count:(NSNumber *)count node:(id)node deep:(int)deep then:(void (^)(NSArray *))then {
    NSArray *last = frames.lastObject;
    if (!last || self.done) { then(lines); return; }
    [frames removeLastObject];
    id child = child_of(node, last[1], count);
    void (^next)(void) = ^{ [self fill:lines from:frames count:count node:node deep:deep then:then]; };
    if (!child || deep >= DEEP || ++self.frames > FRAMES) { next(); return; }
    NSUInteger at = [last[0] unsignedIntegerValue]; NSString *line = lines[at];
    NSString *by = [line substringToIndex:[line rangeOfString:@"f"].location];
    NSString *address = info_of(child).request.URL.absoluteString ?: @"";
    lines[at] = [NSString stringWithFormat:@"%@ %@", line, address.length > 300 ? [address substringToIndex:300] : address];
    [self read:info_of(child) node:child deep:deep + 1 then:^(NSArray *inner) {
        NSMutableArray *all = [NSMutableArray new];
        for (NSString *l in inner) [all addObject:[NSString stringWithFormat:@"%@  %@", by, l]];
        [lines insertObjects:all atIndexes:[NSIndexSet indexSetWithIndexesInRange:NSMakeRange(at + 1, all.count)]];
        next();
    }];
}
@end

void wf_shoot(WKWebView *p, NSRect r, void (^then)(NSData *, NSSize)) {
    WKSnapshotConfiguration *c = [WKSnapshotConfiguration new];
    c.rect = NSIntersectionRect(r, p.bounds);
    if (NSIsEmptyRect(c.rect)) { then(nil, NSZeroSize); return; }
    [p takeSnapshotWithConfiguration:c completionHandler:^(NSImage *i, NSError *e) {
        CGImageRef image = [i CGImageForProposedRect:NULL context:nil hints:nil];
        if (image) wf_encode(image, @[@[], @255, @255, @255], ^(NSData *png) { then(png, c.rect.size); }); else then(nil, NSZeroSize);
    }];
}

// `move` and `by`: where the frame stands in the panel, and how large one of its points is there.
static void at(WFPanel *s, WKFrameInfo *f, id node, NSPoint p, NSPoint move, NSSize by, bool full, int deep, void (^then)(NSDictionary *, WKFrameInfo *)) {
    uint32_t from = full ? take_names(s) : 0;
    ask(s.page, f, AT_JS, @{ @"x": @(p.x), @"y": @(p.y), @"full": @(full), @"top": @(f == nil), @"from": @(from) }, wf_world(), ^(NSDictionary *r) {
        if (full) used_names(s, from, [r isKindOfClass:NSDictionary.class] ? r[@"next"] ?: @(from) : @(from));
        if (![r isKindOfClass:NSDictionary.class]) { then(nil, f); return; }
        if (!r[@"inner"]) {
            NSArray *b = r[@"box"]; NSMutableDictionary *found = [r mutableCopy];
            found[@"rect"] = [NSValue valueWithRect:NSMakeRect([b[0] doubleValue] * by.width + move.x, [b[1] doubleValue] * by.height + move.y, [b[2] doubleValue] * by.width, [b[3] doubleValue] * by.height)];
            then(found, f);
            return;
        }
        NSPoint o = NSMakePoint([r[@"out"][0] doubleValue], [r[@"out"][1] doubleValue]); NSSize z = NSMakeSize([r[@"scale"][0] doubleValue], [r[@"scale"][1] doubleValue]);
        void (^go_in)(id) = ^(id parent) {
            id child = child_of(parent, r[@"inner"], r[@"count"]);
            if (!child || deep >= DEEP || z.width <= 0 || z.height <= 0) { then(nil, f); return; }
            at(s, info_of(child), child, NSMakePoint((p.x - o.x) / z.width, (p.y - o.y) / z.height), NSMakePoint(move.x + o.x * by.width, move.y + o.y * by.height), NSMakeSize(by.width * z.width, by.height * z.height), full, deep + 1, then);
        };
        if (node) go_in(node); else tree_of_frames(s.page, go_in);
    });
}
void wf_at(WFPanel *s, NSPoint p, bool full, void (^then)(NSDictionary *, WKFrameInfo *)) { at(s, nil, nil, p, NSZeroPoint, NSMakeSize(1, 1), full, 0, then); }

void wf_source(WFPanel *s, NSArray *path, WKFrameInfo *f, void (^then)(NSArray *)) {
    ask(s.page, f, SOURCE_JS, @{ @"path": path ?: @[] }, WKContentWorld.pageWorld, ^(NSArray *r) {
        bool good = [r isKindOfClass:NSArray.class] && r.count == 4 && [r[0] isKindOfClass:NSString.class] && [r[1] isKindOfClass:NSString.class] && [r[2] isKindOfClass:NSNumber.class] && [r[3] isKindOfClass:NSNumber.class];
        then(good && ([r[0] length] || [r[1] length]) && [r[0] length] <= 200 && [r[1] length] <= 2000 ? r : nil);
    });
}

// The console of the page, in all its frames. A window that it opens has the same handler, so each message is for the panel that it came from.
@interface WFEars : NSObject <WKScriptMessageHandler> @end
@implementation WFEars
- (void)userContentController:(WKUserContentController *)c didReceiveScriptMessage:(WKScriptMessage *)m {
    WFPanel *s = [m.webView isKindOfClass:WFBrowser.class] ? ((WFBrowser *)m.webView).panel : nil;
    NSRange colon = [m.body isKindOfClass:NSString.class] ? [m.body rangeOfString:@":"] : NSMakeRange(NSNotFound, 0);
    if (!s || s.dead || colon.location == NSNotFound || ![@[@"log", @"info", @"warn", @"error", @"debug"] containsObject:[m.body substringToIndex:colon.location]]) return;
    if ([m.body hasPrefix:@"error:not loaded: "]) wf_missing(s, [m.body substringFromIndex:18]); else wf_note(s, LINE, 0, 0, 0, 0, m.body);
}
@end
void wf_listen(WKWebViewConfiguration *c) {
    static WFEars *ears; if (!ears) ears = [WFEars new];
    [c.userContentController addScriptMessageHandler:ears contentWorld:WKContentWorld.pageWorld name:@"webferatuConsole"];
    [c.userContentController addUserScript:[[WKUserScript alloc] initWithSource:@"(()=>{" WF_CONSOLE("webferatuConsole") "})()" injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:NO inContentWorld:WKContentWorld.pageWorld]];
}

@implementation WFPanel (Requests)
- (void)webView:(WKWebView *)w resourceLoad:(id)load didSendRequest:(NSURLRequest *)r { self.asked_web = CACurrentMediaTime(); self.loads[[load valueForKey:@"resourceLoadID"]] = @(self.asked_web); }
- (void)webView:(WKWebView *)w resourceLoad:(id)load didCompleteWithError:(NSError *)e response:(NSURLResponse *)r {
    self.asked_web = CACurrentMediaTime();
    [self.loads removeObjectForKey:[load valueForKey:@"resourceLoadID"]];
    bool refused = [r isKindOfClass:NSHTTPURLResponse.class] && ((NSHTTPURLResponse *)r).statusCode >= 400;
    if ((refused || (e && e.code != NSURLErrorCancelled)) && !self.dead) wf_missing(self, [[load valueForKey:@"originalURL"] absoluteString]);
}
@end
void wf_follow_requests(WFPanel *s) {
    SEL set = NSSelectorFromString(@"_setResourceLoadDelegate:"); Class load = NSClassFromString(@"_WKResourceLoadInfo");
    s.loads = [NSMutableDictionary new];
    if ([s.page respondsToSelector:set] && [load instancesRespondToSelector:NSSelectorFromString(@"resourceLoadID")] && [load instancesRespondToSelector:NSSelectorFromString(@"originalURL")])
        ((void (*)(id, SEL, id))[s.page methodForSelector:set])(s.page, set, s);
}

void webferatu_see(uint64_t window, uint32_t n, uint32_t ticket) { @autoreleasepool {
    WFPlace *s = wf_find(window, n);
    if (![s isKindOfClass:WFPanel.class]) return;
    WFLook *l = [WFLook new];
    l.panel = (WFPanel *)s; l.ticket = ticket; l.began = CACurrentMediaTime(); l.left = LETTERS;
    [l wait];
} }
