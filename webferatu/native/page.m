// The page: its scripts, its keys and its menu.
#include "widget.h"
#import <QuartzCore/QuartzCore.h>

// In a world of its own: the page can neither fake nor stop it.
static NSString *const SIZE_JS =
    @"(()=>{const root=document.documentElement,tell=webkit.messageHandlers.size;let last='';"
     "const measure=()=>{const box=root.getBoundingClientRect().height,full=root.scrollHeight;"
     "const high=Math.max(box,full>innerHeight?full:0),wide=root.scrollWidth,now=high+' '+wide;"
     "if(now!==last){last=now;tell.postMessage([high,wide,innerHeight])}};"
     "const see=new ResizeObserver(measure);see.observe(root);"
     "const ready=()=>{if(document.body)see.observe(document.body);measure();tell.postMessage('ready')};"
     "document.readyState==='loading'?addEventListener('DOMContentLoaded',ready,{once:true}):ready()})()";

// What a page may use: `webferatu.send(value)` and `webferatu.onmessage = value => {}`. And its console.
static NSString *const PAGE_JS =
    @"(()=>{const port=webkit.messageHandlers.webferatu,post=port.postMessage.bind(port),text=JSON.stringify;"
     "const say=(level,s)=>post(level+':'+String(s).slice(0,8192));"
     "const show=v=>{if(typeof v==='string')return v;if(v instanceof Error)return v.name+': '+v.message;try{return text(v)??String(v)}catch{return String(v)}};"
     "for(const level of ['log','info','warn','error','debug']){const old=console[level];console[level]=(...all)=>{say(level,all.map(show).join(' '));old.apply(console,all)}}"
     "addEventListener('error',e=>{const at=e.target;say('error',at&&at!==window&&(at.src||at.href)?'not loaded: '+(at.src||at.href):e.message+' (line '+e.lineno+')')},true);"
     "addEventListener('unhandledrejection',e=>say('error',show(e.reason)));"
     "Object.defineProperty(window,'webferatu',{value:Object.seal({send(value){post('message:'+(text(value)??'null'))},onmessage:null})})})()";

WKContentWorld *wf_world(void) { return [WKContentWorld worldWithName:@"webferatu"]; }

WKWebViewConfiguration *wf_configuration(WFSlot *slot) {
    WKWebViewConfiguration *c = [WKWebViewConfiguration new];
    c.websiteDataStore = WKWebsiteDataStore.nonPersistentDataStore;
    c.preferences.tabFocusesLinks = YES;
    c.preferences.javaScriptCanOpenWindowsAutomatically = NO;
    c.allowsAirPlayForMediaPlayback = NO;
    c.mediaTypesRequiringUserActionForPlayback = WKAudiovisualMediaTypeAll;
    WKUserContentController *all = c.userContentController;
    [all addScriptMessageHandler:(id<WKScriptMessageHandler>)slot contentWorld:wf_world() name:@"size"];
    [all addScriptMessageHandler:(id<WKScriptMessageHandler>)slot contentWorld:WKContentWorld.pageWorld name:@"webferatu"];
    [all addUserScript:[[WKUserScript alloc] initWithSource:SIZE_JS injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES inContentWorld:wf_world()]];
    [all addUserScript:[[WKUserScript alloc] initWithSource:PAGE_JS injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES inContentWorld:WKContentWorld.pageWorld]];
    return c;
}

// Command with a letter, digit or sign belongs to the app. Undo, redo, cut, copy, paste, select all and the keys that move in a text stay here.
bool wf_app_shortcut(NSEvent *e, uint32_t *letter) {
    if (!(e.modifierFlags & NSEventModifierFlagCommand)) return false;
    NSString *s = [e charactersByApplyingModifiers:0];
    // A keyboard of another script gives Latin letters with Command.
    if (!s.length || [s characterAtIndex:0] > 126) s = [e charactersByApplyingModifiers:NSEventModifierFlagCommand];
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
- (void)touch { self.slot.touched = CACurrentMediaTime(); [self.slot watch]; }
// It is asked before the page and before the menu bar. NO sends the key on: to the menu bar, then to `keyDown:`.
// Nothing here may send an event to the window or the app again: WebKit does that itself for each key the page left, and it would never end.
- (BOOL)performKeyEquivalent:(NSEvent *)e {
    uint32_t letter;
    if (self.window.firstResponder != self || wf_app_shortcut(e, &letter)) return NO;
    return [super performKeyEquivalent:e];
}
- (void)keyDown:(NSEvent *)e {
    uint32_t letter;
    [self touch];
    if (e.keyCode == 53) { [self.slot unfocus]; return; }
    if (wf_app_shortcut(e, &letter)) {
        NSEventModifierFlags f = e.modifierFlags;
        unsigned mods = 1 | (f & NSEventModifierFlagShift ? 2 : 0) | (f & NSEventModifierFlagOption ? 4 : 0) | (f & NSEventModifierFlagControl ? 8 : 0) | (e.isARepeat ? 16 : 0);
        wf_note(self.slot, KEY, letter, e.keyCode, mods, nil);
        return;
    }
    [super keyDown:e];
}
- (void)mouseDown:(NSEvent *)e { [self touch]; [super mouseDown:e]; }
- (void)mouseUp:(NSEvent *)e { [self touch]; [super mouseUp:e]; }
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
