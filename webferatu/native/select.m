// The text that a person selects in a widget: in its page, in a field, or in a frame.
#include "widget.h"
#import <QuartzCore/QuartzCore.h>

// In a field: its selected text. Nothing of one that hides what is written, or did, or holds a card.
// The observer does not see into a shadow root, so what hides its text there is noted each time the person does something in it.
#define FIELD_JS \
    "const secret=new WeakSet,own=k=>Reflect.get(Document.prototype,k,document);new MutationObserver(all=>{for(const m of all)if(/^password$/i.test(m.oldValue))secret.add(m.target)}).observe(document,{subtree:true,attributeFilter:['type'],attributeOldValue:true});" \
    "for(const what of ['pointerdown','keydown','focusin','input'])addEventListener(what,x=>{for(const n of x.composedPath())if(n instanceof ShadowRoot)for(const e of n.querySelectorAll('input[type=password i]'))secret.add(e)},true);" \
    "const field=()=>{let e=own('activeElement');while(e&&e.shadowRoot)e=e.shadowRoot.activeElement;" \
    "if(!(e instanceof HTMLTextAreaElement||e instanceof HTMLInputElement)||e.type==='password'||secret.has(e)||/password|one-time|cc-/i.test(e.getAttribute('autocomplete'))||getComputedStyle(e).webkitTextSecurity!=='none')return null;" \
    "const from=e.selectionStart??0,to=e.selectionEnd??0,text=e.value.slice(from,to);return text.trim()?{e,from,to,text}:null};"

// WebKit takes the selection away when something else gets the keys, also a button of the app that wants to use it. Then it is put back.
// A frame cannot know if that was the app or another part of the page, so it asks with an empty list.
NSString *const WF_SELECT_JS =
    @"(()=>{const tell=webkit.messageHandlers.select,me=Math.random(),whole=window===top;let told='',range=null,at=null,left=-1e9;" FIELD_JS
     "const nth=()=>{let w=window;while(w!==top&&w.parent!==top)w=w.parent;for(let k=0;k<top.length;k++)if(top[k]===w)return k;return -1};"
     "const say=now=>{if(''+now!==told){told=''+now;tell.postMessage([...now,me,whole?-1:nth()])}},none=['',0,0,0,0],some=()=>!getSelection().isCollapsed&&String(getSelection()).trim();"
     "const fine=s=>{s=s.slice(0,100000);return s.toWellFormed?s.toWellFormed():s};self.refused=()=>{told=''};"
     "const lost=()=>{range=at=null;say(none)},back=()=>{if(at)at.e.setSelectionRange(at.from,at.to);else if(range&&!some()){getSelection().removeAllRanges();getSelection().addRange(range)}};"
     "const gone=()=>{if(!(at||range)||field()||some())return;if(document.hasFocus()||performance.now()-left>=1000||range?.collapsed)lost();else if(whole)back();else tell.postMessage([])};"
     "const tells=(s,r)=>say([fine(s),r.x,r.y,r.width,r.height]);"
     "const look=()=>{const f=field();if(f){range=null;at=f;tells(f.text,f.e.getBoundingClientRect());return}"
     "if(!some()){if(at||range)setTimeout(gone,50);return}at=null;range=getSelection().getRangeAt(0).cloneRange();tells(String(getSelection()),range.getBoundingClientRect())};"
     "self.clear=()=>{const e=at?.e;range=at=null;told=''+none;if(e)e.setSelectionRange(e.selectionEnd,e.selectionEnd);getSelection().removeAllRanges()};self.unselect=()=>{clear();told='';say(none)};self.lost=lost;self.back=back;"
     "addEventListener('blur',e=>{if(e.target===window)left=performance.now()},true);addEventListener('pagehide',()=>{if(!whole&&told)lost()});"
     "for(const what of ['selectionchange','select','focusin','scroll','resize'])addEventListener(what,look,true)})()";

// Where the frame stands that is the n-th in the page.
static NSString *const FRAME_JS =
    @"const find=root=>{for(const e of root.querySelectorAll('*')){if(e.contentWindow===window[n]&&e.contentWindow)return e;const in_it=e.shadowRoot&&find(e.shadowRoot);if(in_it)return in_it}return null};"
     "const e=n<0?null:find(document);if(!e)return[0,0];const r=e.getBoundingClientRect(),s=getComputedStyle(e);return[r.x+e.clientLeft+parseFloat(s.paddingLeft),r.y+e.clientTop+parseFloat(s.paddingTop)]";

// The site of a frame that is not of the widget. `null` as on the web: one without a site, as in a sandbox.
static NSString *site(WKFrameInfo *f) {
    WKSecurityOrigin *o = f.securityOrigin;
    if (f.isMainFrame || [o.host isEqual:@"webferatu.localhost"]) return @"";
    if (!o.host.length) return @"null";
    return [NSString stringWithFormat:o.port ? @"%@://%@:%ld" : @"%@://%@", o.protocol, o.host, (long)o.port];
}

@implementation WFSlot (Select)
- (void)frame:(WKFrameInfo *)f does:(NSString *)js { wf_js(self.page, js, nil, f.isMainFrame ? nil : f, wf_world(), nil); }
// A script can select too, but it must not take the selection of the person away somewhere else. So a new one counts only while a person does something here, or just after. A busy page gets a click later: for it the time begins with its first answer.
- (void)selected:(NSArray *)a in:(WKFrameInfo *)f {
    if (!a.count) { [self frame:f does:self.window.firstResponder == self.page ? @"lost()" : @"back()"]; return; }
    bool some = [a[0] length] > 0, same = [a[5] isEqual:self.chosen];
    if (!some && !same) return;
    if (some && !same && !self.pressed && (!self.touched || (self.answered && CACurrentMediaTime() - self.answered > 1))) { [self frame:f does:@"refused()"]; return; }
    if (some && !same && self.chosen) [self frame:self.chosen_in does:@"clear()"];
    self.chosen = some ? a[5] : nil; self.chosen_in = some ? f : nil;
    uint64_t turn = ++self.choices; __weak WFSlot *me = self;
    void (^tell)(double, double) = ^(double x, double y) {
        if (me.used && me.choices == turn) wf_note(me, SELECTED, x + [a[1] doubleValue], y + [a[2] doubleValue], [a[3] doubleValue], [a[4] doubleValue], [NSString stringWithFormat:@"%@\x1f%@", some ? site(f) : @"", a[0]]);
    };
    if (!some || f.isMainFrame) { tell(0, 0); return; }
    wf_ask(self.page, nil, FRAME_JS, @{ @"n": a[6] }, wf_world(), ^(NSArray *at) { tell([at[0] doubleValue], [at[1] doubleValue]); });
}
@end

void webferatu_unselect(uint64_t window, uint32_t n) { @autoreleasepool {
    WFSlot *s = wf_widget(window, n);
    wf_js(s.page, @"unselect()", nil, s.chosen_in.isMainFrame ? nil : s.chosen_in, wf_world(), nil);
} }
