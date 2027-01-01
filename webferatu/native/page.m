// The page: its scripts, its keys and its menu.
#include "widget.h"
#import <QuartzCore/QuartzCore.h>
#include <objc/runtime.h>

// In a world of its own: the page can neither fake nor stop it.
// Its height changes our frame, and the frame may change its height again. Such changes come in the same turn as `resize`,
// or soon after it and as much larger than the window as the one before. A message ends the turn: timers are slow in a page off the screen.
// A scroll bar that comes and goes changes only the width, which says nothing about this.
// Three in a row are followed at once, then two after a rest, one more if the page would be cut. Then only a change of its own counts.
static NSString *const SIZE_JS =
    @"(()=>{const root=document.documentElement,tell=webkit.messageHandlers.size;let seen='',told='',times=0,ours=false,resized=-1e9,high=0,over=0,later=0,width=innerWidth;const turn=new MessageChannel;turn.port1.onmessage=()=>ours=false;"
     "const size=()=>{const box=root.getBoundingClientRect().height,full=root.scrollHeight;return [Math.ceil(Math.max(box,full>innerHeight?full:0)),root.scrollWidth]};"
     "const say=()=>{const now=size();if(''+now!==told){told=''+now;tell.postMessage(now)}};"
     "const measure=()=>{const now=size();if(''+now===seen)return;seen=''+now;if(now[0]!==high){const more=now[0]-innerHeight;times=ours||more===over&&performance.now()-resized<1500?times+1:0;high=now[0];over=more}clearTimeout(later);"
     "if(times<4)say();else if(times<(now[0]>innerHeight?7:6))later=setTimeout(say,400)};"
     "addEventListener('resize',()=>{if(innerWidth===width){ours=true;resized=performance.now();turn.port2.postMessage(0)}width=innerWidth});"
     "const see=new ResizeObserver(measure);see.observe(root);"
     "const ready=()=>{if(document.body)see.observe(document.body);measure();tell.postMessage('ready')};"
     "document.readyState==='loading'?addEventListener('DOMContentLoaded',ready,{once:true}):ready()})()";

// What a page may use: `webferatu.send(value)`, `webferatu.save(value)`, `webferatu.saved` and `webferatu.onmessage = value => {}`. And its console.
static NSString *const PAGE_JS =
    @"(()=>{const port=webkit.messageHandlers.webferatu,post=port.postMessage.bind(port),text=JSON.stringify;"
     "const say=(level,s)=>post(level+':'+String(s).slice(0,8192).replace(/[\\0\\p{Surrogate}]/gu,'\\ufffd'));"
     "const show=v=>{if(typeof v==='string')return v;if(v instanceof Error)return v.name+': '+v.message;try{return text(v)??String(v)}catch{return String(v)}};"
     "for(const level of ['log','info','warn','error','debug']){const old=console[level];console[level]=(...all)=>{say(level,all.map(show).join(' '));old.apply(console,all)}}"
     "addEventListener('error',e=>{const at=e.target;say('error',at&&at!==window&&(at.src||at.href)?'not loaded: '+(at.src||at.href):e.message+' (line '+e.lineno+')')},true);"
     "addEventListener('unhandledrejection',e=>say('error',show(e.reason)));"
     "Object.defineProperty(window,'webferatu',{value:Object.seal({send(value){const s=text(value)??'null';s.length>1048576?say('error','webferatu: a text longer than 1 MB was dropped'):post('message:'+s)},save(value){let s;try{s=text(value)??'null'}catch(e){post('unsaved:'+show(e));return}s.length>1048576?post('unsaved:the value is longer than 1 MB'):post('saved:'+s)},saved:null,onmessage:null})})})()";

// A mouse and keys are seen in `WFPage`. This hears a press or a change by VoiceOver, a menu or a pinch. A `click` of a script is not trusted, but a text that it puts in with `execCommand` is: such a page stays for nothing.
static NSString *const USED_JS = @"for(const what of ['click','input','gesturestart'])addEventListener(what,e=>{if(e.isTrusted)webkit.messageHandlers.used.postMessage(1)},true)";

WKContentWorld *wf_world(void) { return [WKContentWorld worldWithName:@"webferatu"]; }

// For each pool WebKit reads the list of all fonts before its first process: 20 ms of the main thread and more. A page still has a process, a store and a proxy of its own.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
static WKProcessPool *pool(void) { static WKProcessPool *all; if (!all) all = [WKProcessPool new]; return all; }
#pragma clang diagnostic pop

// A service worker belongs to no page, so for its keys WebKit asks the store. Since macOS 15: before that it goes to the keychain.
@interface WFKeys : NSObject
@property (nonatomic) NSData *key;
@end
@implementation WFKeys
- (void)webCryptoMasterKey:(void (^)(NSData *))answer { answer(self.key); }
@end
void wf_keep_keys(WKWebsiteDataStore *s, NSData *key) {
    static char place; WFKeys *k = [WFKeys new]; k.key = key;
    if (![s respondsToSelector:NSSelectorFromString(@"set_delegate:")]) return;
    objc_setAssociatedObject(s, &place, k, OBJC_ASSOCIATION_RETAIN);
    [s setValue:k forKey:@"_delegate"];
}

WKWebViewConfiguration *wf_configuration(WFSlot *slot) {
    WKWebViewConfiguration *c = [WKWebViewConfiguration new];
    c.processPool = pool();
    c.websiteDataStore = WKWebsiteDataStore.nonPersistentDataStore;
    wf_keep_keys(c.websiteDataStore, slot.secret);
    c.preferences.tabFocusesLinks = YES;
    c.preferences.javaScriptCanOpenWindowsAutomatically = NO;
    c.allowsAirPlayForMediaPlayback = NO;
    c.mediaTypesRequiringUserActionForPlayback = WKAudiovisualMediaTypeAll;
    WKUserContentController *all = c.userContentController;
    [all addScriptMessageHandler:(id<WKScriptMessageHandler>)slot contentWorld:wf_world() name:@"size"];
    [all addScriptMessageHandler:(id<WKScriptMessageHandler>)slot contentWorld:wf_world() name:@"select"];
    [all addScriptMessageHandler:(id<WKScriptMessageHandler>)slot contentWorld:wf_world() name:@"used"];
    [all addScriptMessageHandler:(id<WKScriptMessageHandler>)slot contentWorld:WKContentWorld.pageWorld name:@"webferatu"];
    [all addUserScript:[[WKUserScript alloc] initWithSource:SIZE_JS injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES inContentWorld:wf_world()]];
    [all addUserScript:[[WKUserScript alloc] initWithSource:PAGE_JS injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES inContentWorld:WKContentWorld.pageWorld]];
    [all addUserScript:[[WKUserScript alloc] initWithSource:WF_SELECT_JS injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES inContentWorld:wf_world()]];
    [all addUserScript:[[WKUserScript alloc] initWithSource:USED_JS injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES inContentWorld:wf_world()]];
    if (slot.room) [all addUserScript:[[WKUserScript alloc] initWithSource:WF_NO_CURSOR injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:NO inContentWorld:wf_world()]];
    return c;
}

// Command with a letter, digit or sign belongs to the app. Undo, redo, cut, copy, paste, select all and the keys that move in a text stay here.
bool wf_app_shortcut(NSEvent *e, uint32_t *letter) {
    if (!(e.modifierFlags & NSEventModifierFlagCommand)) return false;
    // Some keyboards have other letters with Command: Latin ones, or those of QWERTY.
    NSString *s = [e charactersByApplyingModifiers:NSEventModifierFlagCommand];
    if (!s.length || [s characterAtIndex:0] <= ' ') s = [e charactersByApplyingModifiers:0];
    if (!s.length) s = e.charactersIgnoringModifiers;
    if (!s.length) return false;
    unichar c = [s characterAtIndex:0];
    if (c >= 'A' && c <= 'Z') c += 32;
    if (c <= ' ' || c > 126) return false;
    bool other = e.modifierFlags & (NSEventModifierFlagOption | NSEventModifierFlagControl);
    if (!other && strchr("zxcva", c)) return false;
    *letter = c;
    return true;
}

@implementation WFPage
- (void)touch { self.slot.touched = CACurrentMediaTime(); self.slot.answered = 0; [self.slot used_by_person]; [self.slot watch]; }
// It is asked before the page and before the menu bar. NO sends the key on: to the menu bar, then to `keyDown:`.
// Nothing here may send an event to the window or the app again: WebKit does that itself for each key the page left, and it would never end.
- (BOOL)performKeyEquivalent:(NSEvent *)e {
    uint32_t letter;
    if (self.window.firstResponder != self || wf_app_shortcut(e, &letter)) return NO;
    [self touch];
    return [self.slot hold_command:e] || [super performKeyEquivalent:e];
}
- (void)keyDown:(NSEvent *)e {
    [self touch];
    if (![self.slot not_for_page:e] && ![self.slot hold:e]) [super keyDown:e];
}
- (void)keyUp:(NSEvent *)e { if (![self.slot hold:e]) [super keyUp:e]; }
- (void)mouseDown:(NSEvent *)e { self.slot.pressed = true; [self touch]; if (![self.slot hold:e]) [super mouseDown:e]; }
- (void)mouseDragged:(NSEvent *)e { if (![self.slot hold:e]) [super mouseDragged:e]; }
- (void)mouseUp:(NSEvent *)e { self.slot.pressed = false; [self touch]; if (![self.slot hold:e]) [super mouseUp:e]; }
// What waited.
- (void)take:(NSEvent *)e {
    if (e.type == NSEventTypeLeftMouseDown) [self mouseDown:e];
    else if (e.type == NSEventTypeLeftMouseUp) [self mouseUp:e];
    else if (e.type == NSEventTypeLeftMouseDragged) [self mouseDragged:e];
    else if (e.type == NSEventTypeKeyUp) [self keyUp:e];
    else if (!(e.modifierFlags & NSEventModifierFlagCommand) || ![self performKeyEquivalent:e]) [self keyDown:e];
}
// A click that waited would take the keys back from where the person is by now.
- (BOOL)becomeFirstResponder {
    if (!self.slot.passing) return [super becomeFirstResponder];
    NSWindow *w = self.window; NSResponder *other = self.slot.other;
    dispatch_async(dispatch_get_main_queue(), ^{ if (w.firstResponder == w) [w makeFirstResponder:other]; });
    return NO;
}
- (void)rightMouseDown:(NSEvent *)e { [self touch]; [super rightMouseDown:e]; }
- (void)otherMouseDown:(NSEvent *)e { [self touch]; [super otherMouseDown:e]; }
- (void)magnifyWithEvent:(NSEvent *)e { [self touch]; [super magnifyWithEvent:e]; }
- (void)rotateWithEvent:(NSEvent *)e { [self touch]; [super rotateWithEvent:e]; }
- (void)selectAll:(id)sender { [self touch]; [super selectAll:sender]; }
- (void)willOpenMenu:(NSMenu *)menu withEvent:(NSEvent *)e {
    [super willOpenMenu:menu withEvent:e];
    [self touch];
    for (NSMenuItem *i in menu.itemArray.copy)
        if ([@[@"WKMenuItemIdentifierReload", @"WKMenuItemIdentifierOpenLinkInNewWindow", @"WKMenuItemIdentifierOpenImageInNewWindow", @"WKMenuItemIdentifierOpenFrameInNewWindow", @"WKMenuItemIdentifierOpenMediaInNewWindow", @"WKMenuItemIdentifierDownloadImage", @"WKMenuItemIdentifierDownloadLinkedFile", @"WKMenuItemIdentifierDownloadMedia"] containsObject:i.identifier]) [menu removeItem:i];
}
// A file that is dropped on a page can be read by it.
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)d { return NSDragOperationNone; }
- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)d { return NSDragOperationNone; }
- (BOOL)performDragOperation:(id<NSDraggingInfo>)d { return NO; }
@end
