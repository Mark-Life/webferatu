// What an act runs in a page.
#pragma once
#include "words.h"

#ifdef _WIN32
#define WF_SYSTEM "Windows"
// With Option, which is Alt there, these open the window of a day.
#define WF_OPENS_TOO ",'ArrowUp','ArrowDown'"
// Chromium does not tell the page before a command writes. Else one that refuses it, or an editor that writes by itself, would not know.
#define WF_MAY_WRITE "!P(EventTarget,'dispatchEvent')(e,new InputEvent('beforeinput',{bubbles:true,composed:true,cancelable:true,inputType:text===''?'deleteContentBackward':'insertText',data:text===''?null:text}))||"
// What the page leaves of a key would go on to the browser, as Control with P. It selects all, and takes back.
#define WF_KEYS_STAY "last('keydown',ev=>{const k=ev.key.toLowerCase(),one=k.length===1;if(ev.defaultPrevented||!ev.altKey&&!(ev.ctrlKey&&one)||!ev.altKey&&('azy'.includes(k)||'biu'.includes(k)&&path(ev)[0].isContentEditable))return;if(one)g.left=true;ev.preventDefault()});"
#else
#define WF_MAY_WRITE
#define WF_KEYS_STAY
#define WF_SYSTEM "macOS"
#define WF_OPENS_TOO
#endif

#define MINE "const e=back.get(id)?.deref();if(!e||!P(Node,'isConnected')(e))return {why:back.has(id)?1:0};const t=local(e),sort=t==='input'?P(HTMLInputElement,'type')(e):t;"
// What stands at a point, also in shadow roots, and if that belongs to `e`. Else some words for it.
#define HIT "const deep=(x,y)=>{let h=P(Document,'elementFromPoint')(document,x,y);while(h&&shadow(h)){const i=P(ShadowRoot,'elementFromPoint')(shadow(h),x,y)??P(DocumentFragment,'elementFromPoint')(shadow(h),x,y);if(!i||i===h||root(i)!==shadow(h))break;h=i}return h};" \
    "const over=(h,e)=>{for(let n=h;n;n=parent(n)??(type(n)===11?P(ShadowRoot,'host')(n):null))if(n===e)return true;const l=h&&type(h)===1&&near(h,'label');return !!l&&P(HTMLLabelElement,'control')(l)===e};" \
    "const inner_use=(h,e)=>{let use=null;for(let n=h;n&&n!==e;n=parent(n)??(type(n)===11?P(ShadowRoot,'host')(n):null)){const r=type(n)===1&&role(n);if(r&&(r!=='clickable'||role(e)==='clickable'))use=n;if(!parent(n)&&type(n)!==11)return null}return use};" \
    "const say=h=>h?local(h)+' '+q(words(h,60)||label(h,'')):'nothing';" \
    "const v=visualViewport,z=v.scale,dx=top?v.offsetLeft:0,dy=top?v.offsetTop:0,W=innerWidth,H=innerHeight;"

// What opens a menu or a window of the system: `menu`, `own` or `list`, and the keys that do it there.
#define OPENS "const SORTS=['color','date','time','month','week','datetime-local'],opener=e=>{const t=e&&type(e)===1?local(e):'';if(t==='select')return !has(e,'multiple')&&!(+attr(e,'size')>1)?'menu':'';if(t!=='input')return '';const s=P(HTMLInputElement,'type')(e);return SORTS.includes(s)?'own':has(e,'list')&&s!=='range'?'list':''};" \
    "const WHY={menu:'its menu would stop the app: use Choose',own:'it opens a window of " WF_SYSTEM ": use Type',list:'it opens a list of " WF_SYSTEM ": use Type'},KEYS={menu:[' ','ArrowUp','ArrowDown'],own:[' ','Enter'" WF_OPENS_TOO "],list:['ArrowUp','ArrowDown','Backspace','Delete',' ']},opens=(e,key)=>(KEYS[opener(e)]??[]).includes(key);"
// For the person: the element, or what it belongs to.
#define AS "const whole=e=>{let u=e;while(u&&type(u)===1&&!role(u))u=up(u);return u&&type(u)===1?u:e},it=e=>{const u=whole(e),w=says(u),l=label(u,role(u));return {as:with_row((role(u)||local(u))+' '+q(l),w[1]),must:w,secret:local(e)==='input'&&P(HTMLInputElement,'type')(e)==='password'}};" \
    "const judge=r=>{const d=must?differ(must,r.must):0;return d===2?{why:1,say:'it is '+r.as+' now'}:{...r,digits:d===1}};"

// Who has the element: `why` 0 is somebody else, 1 is gone.
static const char HAS_JS[] = BASE_JS MINE "return {}";
// What the end of a drag said during one before, as its answer told: `look` is the number of that answer.
#define DURING "const during=globalThis[Symbol.for('webferatu.during')]??=new WeakMap;"
// Where to click. It is moved into view first.
static const char PLAN_JS[] = BASE_JS SAYS_JS DURING MINE HIT OPENS AS
    // A list can use its rows again: then a name stands for the same element, but for something else to who read it. `read`: the last look that the agent had when it asked.
    // A number may have changed by itself, if the agent did nothing since (`loose`) and no other element said just this.
    "if(read>=0){const now=says(e),mine=said.get(id),was=words_at(id,read),from=Math.min(read,mine?.seen??read),unknown=from<=(said.lost??-1),d=was?differ(was,now):mine&&unknown?2:0;"
     "const moved=()=>[...said].some(([other,s])=>{const w=other!==id&&s.seen>=from&&words_at(other,read);return w&&!differ(w,now)});if(d===2||d===1&&(!loose||unknown||moved())){keep_words(id,now,look);"
     "return {why:1,told:true,say:'it '+(was&&was[0]===now[0]&&was[1]===now[1]?'leads to '+q(now[2]):'says '+with_row(q(label(e,role(e))),now[1]))+' now'}}}"
    "const what_it_is=judge(it(e));if(what_it_is.why||kind==='scroll')return what_it_is;"
    "if(P(Element,'matches')(e,':disabled')||attr(e,'aria-disabled')==='true')return {why:5,say:'it is disabled'};"
    "const l=near(e,'label'),what=opener(near(e,'select')??e)||(l&&!near(e,'a[href],button,input,select,textarea')?opener(P(HTMLLabelElement,'control')(l)):'');"
    "const press=['click','right','drag'].includes(kind);if(what&&(kind==='click'||kind==='drag')||what==='menu'&&kind==='type')return {why:5,say:WHY[what]};const more={...what_it_is,own:!!what},told=kind==='drop'&&during.get(e);if(told&&told.look<=seen)more.during=told;if(fixed)return more;"
    "const BOTH='both ends are not in sight at once',boxes=()=>[...P(Element,'getClientRects')(e)].filter(b=>b.width>0&&b.height>0);let b=boxes()[0];if(!b)return {why:3,say:'it has no size'};"
    "const away=b=>b.x+b.width/2<0||b.y+b.height/2<0||b.x+b.width/2>W||b.y+b.height/2>H;if(still&&away(b))return {why:3,say:BOTH};if(!still&&(away(b)||b.bottom>H&&b.height<H)){P(Element,'scrollIntoView')(e,{block:'center',inline:'center',behavior:'instant'});b=boxes()[0]??b}"
    "let by='';for(const [i,j] of [[.5,.5],[.25,.5],[.75,.5],[.5,.25],[.5,.75],[.05,.1],[.95,.1],[.05,.9],[.95,.9]]){const x=b.x+b.width*i,y=b.y+b.height*j;if(x<0||y<0||x>=W||y>=H)continue;const h=deep(x,y),use=press&&inner_use(h,e);if(use){by||=say(use);continue}if(over(h,e))return {x:(x-dx)*z,y:(y-dy)*z,box:[(b.x-x)*z,(b.y-y)*z,b.width*z,b.height*z],...more};by||=say(h)}"
    "return by?{why:2,say:by}:{why:3,say:'it cannot be brought into view'}";
// The same point, seen from the page around the frame.
static const char AROUND_JS[] = BASE_JS HIT
    "const e=[...all(document,'iframe')].find(f=>frame(f)===k);if(!e||window.length!==count)return {why:3,say:'its frame cannot be found'};if(turned(e))return {why:5,say:'its frame is turned'};"
    "const s=getComputedStyle(e),n=k=>parseFloat(s[k])||0,to=()=>{const b=box(e),w=b.width/P(HTMLElement,'offsetWidth')(e),h=b.height/P(HTMLElement,'offsetHeight')(e);return [b.x+(n('borderLeftWidth')+n('paddingLeft')+x)*w,b.y+(n('borderTopWidth')+n('paddingTop')+y)*h]};let [px,py]=to();"
    "if(still&&(px<0||py<0||px>=W||py>=H))return {why:3,say:'both ends are not in sight at once'};if(px<0||py<0||px>=W||py>=H){scrollBy({left:px<0||px>=W?px-W/2:0,top:py<0||py>=H?py-H/2:0,behavior:'instant'});[px,py]=to()}"
    "if(px<0||py<0||px>=W||py>=H)return {why:3,say:'it cannot be brought into view'};const h=deep(px,py);if(h!==e)return {why:2,say:say(h)};const r=box(e);return {x:(px-dx)*z,y:(py-dy)*z,w:r.width/P(HTMLElement,'offsetWidth')(e)*z,h:r.height/P(HTMLElement,'offsetHeight')(e)*z}";
static const char TYPE_JS[] = BASE_JS MINE OPENS
    "if(P(Element,'matches')(e,':disabled')||has(e,'readonly'))return {why:5,say:'it cannot be changed'};"
    "const put=(o,s)=>Object.getOwnPropertyDescriptor(o.prototype,'value').set.call(e,s),tell=k=>P(EventTarget,'dispatchEvent')(e,new Event(k,{bubbles:true,composed:true}));"
    "const set_only=opener(e);if(set_only||sort==='range'){const was=P(HTMLInputElement,'value')(e),want=add&&set_only==='list'?was+text:text;if(set_only)P(HTMLElement,'focus')(e,{preventScroll:true});put(HTMLInputElement,want);const now=P(HTMLInputElement,'value')(e);if(now!==want){put(HTMLInputElement,was);return {why:5,say:'it does not take this value'}}tell('input');tell('change');return {}}"
    "const field=t==='textarea'||t==='input'&&!['checkbox','radio','file','submit','button','reset','image','hidden'].includes(sort);if(!field&&!P(HTMLElement,'isContentEditable')(e))return {why:5,say:'it is no field for text'};"
    "P(HTMLElement,'focus')(e,{preventScroll:true});const o=t==='textarea'?HTMLTextAreaElement:HTMLInputElement;"
    "if(field){if(!add)P(o,'select')(e);else try{const n=P(o,'value')(e).length;P(o,'setSelectionRange')(e,n,n)}catch{}}else{const s=getSelection(),r=document.createRange();r.selectNodeContents(e);if(add)r.collapse(false);s.removeAllRanges();s.addRange(r)}"
    "const old=field?P(o,'value')(e):raw(e);if(text===''&&(add||old===''))return {};/* Else macOS makes other quotes, dashes and words of it. */ const was=attr(e,'spellcheck'),set=P(Element,'setAttribute');set(e,'spellcheck','false');let heard=false;const hear=()=>heard=true;window.addEventListener('input',hear,true);const took=" WF_MAY_WRITE "document.execCommand(text===''?'delete':'insertText',false,text);if(was===null)P(Element,'removeAttribute')(e,'spellcheck');else set(e,'spellcheck',was);window.removeEventListener('input',hear,true);if(!took||field&&(!heard||sort==='number')&&old!==(add?old+text:text)&&P(o,'value')(e)===old||field&&P(o,'validity')(e).badInput)return {why:5,say:'the page did not take the text'};return {}";
static const char HOVER_JS[] = BASE_JS "const e=back.get(id)?.deref();for(let i=0;i<20;i++){if(!e||P(Element,'matches')(e,':hover'))return {};await new Promise(r=>setTimeout(r,25))}return {why:5,say:'the page does not feel the mouse there'}";
static const char CHOOSE_JS[] = BASE_JS MINE
    "if(t!=='select')return {why:5,say:'it is no select: use Click'};if(P(Element,'matches')(e,':disabled'))return {why:5,say:'it is disabled'};"
    "const list=[...P(HTMLSelectElement,'options')(e)],value=P(HTMLOptionElement,'value'),o=list.find(o=>words(o,500)===text)??list.find(o=>value(o)===text);if(!o)return {why:5,say:'it has only: '+list.slice(0,40).map(o=>q(words(o,60))).join(', ')};if(P(Element,'matches')(o,':disabled'))return {why:5,say:'this option is disabled'};"
    "P(HTMLElement,'focus')(e,{preventScroll:true});if(P(HTMLOptionElement,'selected')(o))return {};Object.getOwnPropertyDescriptor(HTMLOptionElement.prototype,'selected').set.call(o,true);"
    "for(const k of ['input','change'])P(EventTarget,'dispatchEvent')(e,new Event(k,{bubbles:true,composed:true}));return {}";
static const char SCROLL_JS[] = BASE_JS
    "let e=id?back.get(id)?.deref():null;if(id&&!(e&&P(Node,'isConnected')(e)))return {why:back.has(id)?1:0};const page=document.scrollingElement??document.documentElement;"
    "for(;e&&e!==page;e=parent(e)??(type(e)===11?P(ShadowRoot,'host')(e):null)){if(type(e)!==1)continue;const s=getComputedStyle(e),can=(o,a,b)=>/auto|scroll/.test(o)&&a>b;if(down&&can(s.overflowY,e.scrollHeight,e.clientHeight)||right&&can(s.overflowX,e.scrollWidth,e.clientWidth))break}"
    "const t=e||page,x=t.scrollLeft,y=t.scrollTop;P(Element,'scrollBy')(t,{left:right,top:down,behavior:'instant'});return t.scrollLeft===x&&t.scrollTop===y&&(right||down)?{why:5,say:'it is at its end'}:{}";
static const char THERE_JS[] = BASE_JS "try{return {there:[...all(document,text)].some(e=>P(Element,'checkVisibility')(e,{opacityProperty:true,visibilityProperty:true})!==false)}}catch{return {why:5,say:'this is no selector'}}";
// What has the focus. `again`: it must be the same as the last time.
static const char FOCUS_JS[] = BASE_JS SAYS_JS OPENS AS
    "const lost={why:1,say:'the person looked for words, and your keys would go there: click first'};if(strayed)return lost;"
    "let e=P(Document,'activeElement')(document);while(e&&shadow(e)){const i=P(ShadowRoot,'activeElement')(shadow(e));if(!i)break;e=i}if(e&&local(e)==='iframe')return {inner:frame(e),count:window.length};"
    "const F=Symbol.for('webferatu.focus'),has_it=e??document;if(again&&globalThis[F]?.deref()!==has_it)return {why:1,say:'something else has the focus now'};globalThis[F]=new WeakRef(has_it);"
    "if(!e||e===document.body||e===document.documentElement)return {as:'',must:['','','']};if(opens(e,key))return {why:5,say:WHY[opener(e)]};return judge(it(e))";
// Does one of the two hold the other?
static const char HOLDS_JS[] = BASE_JS HIT "const a=back.get(id)?.deref(),b=back.get(other)?.deref();return !!a&&!!b&&(over(a,b)||over(b,a))";
// While an agent acts, a click or a key must not open a menu or a window of the system, also not by a script of the page. `hit`: what got the press instead of the element.
static const char GUARD_JS[] = BASE_JS HIT OPENS
    "const G=Symbol.for('webferatu.guard');globalThis[G]?.end();if(!on){globalThis[G]=undefined;return {}}const target=id?back.get(id)?.deref():null,g=globalThis[G]={shut:false,hit:''},shut=()=>g.shut=true;let first=true;"
    "const hear=ev=>{if(ev.type==='keydown')g.heard=true;if(ev.type==='mousedown')g.dropped=false;const e=P(Event,'composedPath')(ev)[0];if(!e||type(e)!==1)return;if(target&&first&&ev.type==='mousedown'){first=false;const use=inner_use(e,target);if(use||!over(e,target)&&!over(target,e))g.hit=say(use||e)}const t=near(e,'select')??e,o=opener(t);"
     "if(o&&(ev.type==='mousedown'&&!ev.button||ev.type==='click'&&o==='own'||ev.type.startsWith('key')&&opens(t,ev.key))){ev.preventDefault();shut()}};"
    "const ends=[],listen=(k,f,first)=>{window.addEventListener(k,f,first);ends.push(()=>window.removeEventListener(k,f,first))};for(const k of ['mousedown','click','keydown','keypress'])listen(k,hear,true);"
    // `last`: behind all that the page does with it, also where the page lets it go no further.
    "const path=P(Event,'composedPath'),last=(k,f)=>{let tied=[];const go=ev=>{if(ev.currentTarget===window||ev.cancelBubble)f(ev)},free=()=>{for(const n of tied)P(EventTarget,'removeEventListener')(n,k,go);tied=[]};"
     "listen(k,ev=>{free();tied=[...path(ev)];for(const n of tied)P(EventTarget,'addEventListener')(n,k,go)},true);ends.push(free)};"
    WF_KEYS_STAY
    "g.unused=true;last('contextmenu',ev=>{if(ev.defaultPrevented)g.unused=false;else ev.preventDefault()});"
    // macOS would drag what the browser can drag with the real mouse. So the page gets these events from here, for each move of ours.
    "const fire=(k,e,ev)=>!P(EventTarget,'dispatchEvent')(e,new DragEvent(k,{bubbles:true,composed:true,cancelable:k!=='dragend'&&k!=='dragleave',clientX:ev.clientX,clientY:ev.clientY,buttons:k==='drop'||k==='dragend'?0:1,screenX:ev.screenX,screenY:ev.screenY,dataTransfer:g.drag.data}));"
    "last('dragstart',ev=>{if(ev.defaultPrevented)return;const data=new DataTransfer(),from=ev.dataTransfer;for(const t of from.types)if(t!=='Files')data.setData(t,from.getData(t));ev.preventDefault();g.drag={data,e:path(ev)[0]}});"
    "const above=ev=>{const d=g.drag,h=deep(ev.clientX,ev.clientY),was=d.h;fire('drag',d.e,ev);d.h=h;if(h!==was){if(h)fire('dragenter',h,ev);if(was)fire('dragleave',was,ev)}d.takes=!!h&&fire('dragover',h,ev)};"
    "const leave=ev=>{const d=g.drag;if(d.h)fire('dragleave',d.h,ev);fire('dragend',d.e,ev);g.drag=null};"
    // The button comes up where it went down: the drag was called off.
    "const moved=ev=>{if(drags&&ev.type==='pointerdown')g.down??=[ev.clientX,ev.clientY];const back=drags&&ev.type==='mouseup'&&g.down&&Math.hypot(ev.clientX-g.down[0],ev.clientY-g.down[1])<1;if(back)g.dropped=true;if(!g.drag&&!(ev.type==='click'&&g.dropped))return;ev.stopImmediatePropagation();if(ev.type==='click'){ev.preventDefault();g.dropped=false}if(ev.type==='mousemove')above(ev);if(ev.type==='mouseup'){if(!back)above(ev);const d=g.drag;g.dropped=true;if(!back&&d.takes){fire('drop',d.h,ev);d.h=null}else g.nodrop=true;leave(ev)}};"
    "for(const k of ['pointerdown','pointermove','mousemove','pointerup','mouseup','click'])listen(k,moved,true);"
    "document.addEventListener('webferatu:shut',shut);g.end=()=>{if(g.drag)leave({});for(const f of ends)f();document.removeEventListener('webferatu:shut',shut)};return {}";
// Does the end of a drag still stand there, and say the same, or just what the agent was `told` that it says during a drag? What is dragged may lie on it, also as a copy, and may have made room for itself in a list.
static const char END_JS[] = BASE_JS SAYS_JS DURING HIT
    // Many pages draw in the next frame, or a moment later. This timer comes after theirs, also on a busy page.
    "await new Promise(f=>setTimeout(f,100));"
    "const g=globalThis[Symbol.for('webferatu.guard')],a=back.get(id)?.deref(),e=back.get(to)?.deref();if(!g?.down)return {why:5,say:'the page hides where the button went down'};if(!e||!P(Node,'isConnected')(e))return {why:1,say:''};"
    "const own=a?words(a,300):'',less=s=>own?clean(s.replaceAll(own,()=>' '),300):s,now=says(e),bare_now=now.map(less);if(differ(must.map(less),bare_now)===2&&!(told&&!differ(told,bare_now))){const say=with_row(q(label(e,role(e))),now[1]);during.set(e,{now:bare_now,say,look});return {why:1,told:true,say:'it says '+say+' during the drag. If that is right, drag again'}}"
    "const copy=h=>{for(let n=h;n&&!over(e,n)&&!over(a,n);n=up(n))if(type(n)===1&&own&&words(n,300)===own)return true;return false},x=g.down[0]+right/z,y=g.down[1]+down/z;"
    "for(const h of [deep(x,y),...P(Document,'elementsFromPoint')(document,x,y)]){if(!h||over(h,e)||over(e,h))return {};if(a&&(over(h,a)||copy(h)))continue;return a&&over(a,h)?{}:{why:2,say:say(h)}}return {}";
static const char CAME_JS[] = "const g=globalThis[Symbol.for('webferatu.guard')];return g?{shut:g.shut,hit:g.hit,heard:!!g.heard,left:!!g.left,unused:!!g.unused,nodrop:!!g.nodrop}:{}";
// The same for what a page can call. This one runs in the world of the page.
static const char PICKERS_JS[] = "const W=Symbol.for('webferatu.was');for(const [C,k] of [[self.HTMLInputElement,'showPicker'],[self.HTMLSelectElement,'showPicker'],[self.Navigator,'share']]){const o=C?.prototype,f=o?.[k];if(typeof f!=='function')continue;"
    "if(!on){if(f[W])o[k]=f[W];continue}if(f[W])continue;const g={[k](...a){if(this?.type==='file')return f.apply(this,a);document.dispatchEvent(new Event('webferatu:shut'));const e=new DOMException('not for an agent','NotAllowedError');if(k==='share')return Promise.reject(e);throw e}}[k];Object.defineProperty(g,W,{value:f});o[k]=g}"
    // macOS asks the real mouse which buttons are down.
    "const M=MouseEvent.prototype,B=Object.getOwnPropertyDescriptor(M,'buttons'),old=B.get[W];if(old){old.end();Object.defineProperty(M,'buttons',{...B,get:old.get})}"
    "if(drags){const get=old?.get??B.get,keep=ev=>{if(ev.isTrusted)down=ev.type==='pointerdown'},kinds=['pointerdown','pointerup'];let down=false;for(const k of kinds)window.addEventListener(k,keep,true);"
     "const buttons=Object.getOwnPropertyDescriptor({get buttons(){const b=get.call(this),t=this.type;return b||!this.isTrusted?b:+(t.endsWith('down')||down&&!t.endsWith('up'))}},'buttons').get;Object.defineProperty(buttons,W,{value:{get,end(){for(const k of kinds)window.removeEventListener(k,keep,true)}}});Object.defineProperty(M,'buttons',{...B,get:buttons})}";
