// What is asked of a page to see it, the same for each system. In a world of our own, but for `SOURCE_JS`.
#pragma once
#include "words.h"

// The tree of a page in words. `most`: letters that are left. `look`: its number, or 0 when the agent does not read it.
static const char TREE_JS[] = BASE_JS SAYS_JS
    "const SKIP=['script','style','noscript','template','head','iframe','svg'],PARTS={nav:'navigation',main:'main',form:'form',dialog:'dialog',aside:'aside',header:'header',footer:'footer',table:'table'},USE='a[href],button,input,select,textarea,summary,[role],[tabindex],[onclick],[contenteditable]';"
    "const out=[],frames=[];let left=most,count=20000,cut=false,run='',dark=false;"
    "const put=(d,s)=>{left-=s.length+1+2*Math.min(d,20);if(left<0)cut=true;else out.push(' '.repeat(2*Math.min(d,20))+s)},flush=d=>{const s=clean(run,1000);run='';if(s)put(d,q(s)+(dark?' unseen':''))};"
    "const called=(n,r)=>{const id=name(n);if(look)keep_words(id,says(n),look);return id};if(look)forget(look);"
    "const edits=e=>{const v=attr(e,'contenteditable');return v!==null&&v!=='false'},state=(e,r)=>{const t=local(e),a=[];if(edits(e))a.push('= '+q(words(e,1000)));if(t==='input'){const v=P(HTMLInputElement,'value')(e);if(r==='password'){if(v)a.push('filled')}else if(r==='checkbox'||r==='radio'){if(P(HTMLInputElement,'checked')(e))a.push('checked')}else if(r==='file')a.push(P(HTMLInputElement,'files')(e)?.length?'filled':'empty');else if(r!=='button')a.push('= '+q(clean(v,200)))}"
     "if(t==='textarea')a.push('= '+q(clean(P(HTMLTextAreaElement,'value')(e),200)));if(t==='select'){const o=P(HTMLSelectElement,'selectedOptions')(e);const all=[...P(HTMLSelectElement,'options')(e)];a.push('= '+q([...o].map(x=>words(x,80)).join(', '))+' of '+all.slice(0,20).map(x=>q(words(x,80))).join(', ')+(all.length>20?', ...':''))}"
     "for(const k of ['checked','selected','pressed','expanded']){const v=attr(e,'aria-'+k);if(v==='true')a.push(k);else if(v==='false'&&k==='expanded')a.push('closed')}if(has(e,'disabled')||attr(e,'aria-disabled')==='true')a.push('disabled');if(dark)a.push('unseen');return a.length?' '+a.join(' '):''};"
    /* Words that a person cannot see: no size, cut to nothing, or outside of the page. */ \
    "const lost=(e,s)=>{if(s.fontSize==='0px')return true;const b=box(e);return (b.width<=1||b.height<=1)&&s.overflowX!=='visible'&&s.overflowY!=='visible'||b.width>0&&b.height>0&&(b.right+scrollX<=0||b.bottom+scrollY<=0)};"
    "const into=(e,d,mute)=>{const s=shadow(e);let list=s?nodes(s):nodes(e);if(!s&&local(e)==='slot'){const a=P(HTMLSlotElement,'assignedNodes')(e,{flatten:true});if(a?.length)list=a}for(const n of list)walk(n,d,mute)};"
    "const walk=(n,d,mute)=>{if(cut)return;if(--count<0||d>300){cut=true;return}const k=type(n);if(k===3){if(!mute&&run.length<4000)run+=raw(n);return}if(k!==1)return;const was=dark,style=getComputedStyle(n);if(style.display!=='contents'&&!was&&lost(n,style)){flush(d);dark=true;part(n,d,style);flush(d);dark=was}else part(n,d,style)};"
    "const part=(n,d,style)=>{"
     "const t=local(n),field=t==='input'||t==='select'||t==='textarea',mute=style.visibility!=='visible';if(style.display!=='contents'&&P(Element,'checkVisibility')(n,{opacityProperty:!field})===false)return;if(mute){into(n,d,true);return}"
     "if(t==='iframe'){flush(d);put(d,'frame '+q(clean(attr(n,'title')||attr(n,'name'),120)));const k=frame(n);if(!cut&&k>=0)frames.push([out.length-1,k]);return}"
     "const r=role(n);if(r&&r!=='clickable'){flush(d);const holds=!field&&!edits(n)&&[...all(n,USE)].some(role),own=holds&&clean(attr(n,'aria-label')||[...nodes(n)].filter(x=>type(x)===3).map(raw).join(' '),120);put(d,r+' '+q(own||label(n,r))+' '+called(n,r)+state(n,r));if(holds){into(n,d+1);flush(d+1)}return}"
     "const level=/^h[1-6]$/.test(t)?t[1]:attr(n,'role')==='heading'?attr(n,'aria-level')??'2':'',part=PARTS[t]??({navigation:1,main:1,dialog:1,alertdialog:1,alert:1,status:1}[attr(n,'role')]&&attr(n,'role'));"
     "const open=r||part||(level&&all(n,USE).length);if(level&&!open){flush(d);put(d,'heading '+level+' '+q(words(n,300)));return}"
     "if(open){flush(d);const at=out.length,l=r||part?clean(attr(n,'aria-label'),120):'';put(d,(r||part||'heading '+level)+(l?' '+q(l):'')+(r?' '+called(n,r)+state(n,r):''));into(n,d+1);flush(d+1);if(part&&!r&&out.length===at+1)out.pop();return}"
     "if(t==='img'){const a=clean(attr(n,'alt'),200);if(a){flush(d);put(d,'image '+q(a))}return}if(t==='canvas'||t==='video'||t==='audio'){flush(d);put(d,t+' '+q(clean(attr(n,'aria-label'),120)));return}if(t==='br'){run+=' ';return}if(SKIP.includes(t))return;"
     "const block=!style.display.startsWith('inline')&&style.display!=='contents';if(block)flush(d);into(n,d);if(block)flush(d)};"
    "if(document.documentElement){walk(document.documentElement,0);flush(0)}return {out,frames,count:window.length,next,cut,left}";

// Pinched with two fingers, the page shows a part of itself: `visualViewport` knows which.
static const char AT_JS[] = BASE_JS
    "const v=visualViewport,z=v.scale,left=top?v.offsetLeft:0,up=top?v.offsetTop:0,px=x/z+left,py=y/z+up,out=b=>[(b.x-left)*z,(b.y-up)*z,b.width*z,b.height*z];"
    "let e=P(Document,'elementFromPoint')(document,px,py);while(e&&shadow(e)){const i=P(ShadowRoot,'elementFromPoint')(shadow(e),px,py)??P(DocumentFragment,'elementFromPoint')(shadow(e),px,py);if(!i||i===e||root(i)!==shadow(e))break;e=i}if(!e)return null;"
    "if(local(e)==='iframe'){const k=frame(e);if(k>=0&&!turned(e)){const b=box(e),s=getComputedStyle(e),n=k=>parseFloat(s[k])||0,w=b.width/P(HTMLElement,'offsetWidth')(e),h=b.height/P(HTMLElement,'offsetHeight')(e);return {inner:k,count:window.length,scale:[w*z,h*z],out:out({x:b.x+(n('borderLeftWidth')+n('paddingLeft'))*w,y:b.y+(n('borderTopWidth')+n('paddingTop'))*h,width:0,height:0})}}}"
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
static const char SOURCE_JS[] =
    "let e=document;for(const i of path){e=i<0?e.shadowRoot:e.children[i];if(!e)return null}"
     "let f;for(;e&&!f;e=e.parentElement){const k=Object.keys(e).find(k=>k.startsWith('__reactFiber$')||k.startsWith('__reactInternalInstance$'));f=k&&e[k]}if(!f||!('_debugOwner' in f))return null;"
     "const title=(t,n=0)=>n>5?'':typeof t==='function'?t.displayName||t.name:t&&typeof t==='object'?t.displayName||title(t.render||t.type,n+1):'';let c=f;while(c&&!title(c.type))c=c.return;const who=c?title(c.type):'';"
     "let s=f;while(s&&!s._debugSource&&!s._debugStack)s=s.return;if(!s)return [who,'',0,0];if(s._debugSource){const d=s._debugSource;return [who,d.fileName,d.lineNumber,d.columnNumber??0]}"
     "const calls=[];for(const l of String(s._debugStack.stack??s._debugStack).split('\\n')){const m=/(https?:\\/\\/[^\\s()]+):(\\d+):(\\d+)\\)?$/.exec(l);if(m&&!m[1].includes('/node_modules/')&&(!m[1].includes('/@')||m[1].includes('/@fs/')))calls.push(m)}const maps={};"
     // In a bundle React has the address of the app too: only the map tells them apart.
     "try{for(const at of calls.slice(0,10)){if(!maps[at[1]]){const code=await (await fetch(at[1])).text(),i=code.lastIndexOf('sourceMappingURL=');if(i<0)return [who,'',0,0];maps[at[1]]=await (await fetch(new URL(code.slice(i+17).split(/\\s/)[0],at[1]))).json()}const map=maps[at[1]];"
     "const A='ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/',lines=map.mappings.split(';');let src=0,line=0,col=0,hit;"
     "for(let g=0;g<+at[2]&&g<lines.length;g++){let gen=0;for(const seg of lines[g].split(',')){const v=[];let n=0,b=0;for(const ch of seg){const d=A.indexOf(ch);n|=(d&31)<<b;b+=5;if(d<32){v.push(n&1?-(n>>1):n>>1);n=b=0}}if(!v.length)continue;gen+=v[0];if(v.length<4)continue;src+=v[1];line+=v[2];col+=v[3];if(g===+at[2]-1&&(gen<at[3]||!hit))hit=[src,line+1,col+1]}}"
     "if(!hit)return [who,'',0,0];const own=new URL(at[1]).pathname,file=new URL(map.sources[hit[0]],at[1]).pathname,name=decodeURIComponent(file);if(name.includes('/node_modules/'))continue;return [who,name.startsWith('/@fs/')?name.slice(4):file===own?name.slice(1):name,hit[1],hit[2]]}return [who,'',0,0]}catch{return [who,'',0,0]}";
