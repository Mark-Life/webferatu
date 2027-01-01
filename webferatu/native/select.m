// The text that a person selects in a widget.
#include "widget.h"
#import <QuartzCore/QuartzCore.h>

// WebKit takes the selection away when something else gets the keys, also a button of the app that wants to use it. Then it is put back.
NSString *const WF_SELECT_JS =
    @"(()=>{const tell=webkit.messageHandlers.select;let told='',range=null,left=-1e9;"
     "const say=now=>{if(''+now!==told){told=''+now;tell.postMessage(now)}},none=['',0,0,0,0],some=()=>!getSelection().isCollapsed&&String(getSelection()).trim();"
     "const whole=s=>s.toWellFormed?s.toWellFormed():s;self.refused=()=>{told=''};"
     "const gone=()=>{if(!range||some())return;if(!document.hasFocus()&&performance.now()-left<1000&&!range.collapsed){getSelection().removeAllRanges();getSelection().addRange(range)}else{range=null;say(none)}};"
     "const look=()=>{if(!some()){if(range)setTimeout(gone,50);return}range=getSelection().getRangeAt(0).cloneRange();const r=range.getBoundingClientRect();say([whole(String(getSelection()).slice(0,100000)),r.x,r.y,r.width,r.height])};"
     "addEventListener('blur',e=>{if(e.target===window)left=performance.now()},true);self.unselect=()=>{range=null;getSelection().removeAllRanges();say(none)};"
     "for(const what of ['selectionchange','scroll','resize'])addEventListener(what,look,true)})()";

@implementation WFSlot (Select)
// A script can select too, but it must not take the selection of the person away somewhere else. So a new one counts only while a person does something here, or just after. A busy page gets a click later: for it the time begins with its first answer.
- (void)selected:(NSArray *)a {
    bool some = [a[0] length] > 0;
    if (some && !self.selecting && !self.pressed && (!self.touched || (self.answered && CACurrentMediaTime() - self.answered > 1))) {
        [self.page evaluateJavaScript:@"refused()" inFrame:nil inContentWorld:wf_world() completionHandler:nil];
        return;
    }
    self.selecting = some;
    if (self.used) wf_note(self, SELECTED, [a[1] doubleValue], [a[2] doubleValue], [a[3] doubleValue], [a[4] doubleValue], a[0]);
}
@end

void webferatu_unselect(uint64_t window, uint32_t n) { @autoreleasepool {
    [wf_widget(window, n).page evaluateJavaScript:@"unselect()" inFrame:nil inContentWorld:wf_world() completionHandler:nil];
} }
