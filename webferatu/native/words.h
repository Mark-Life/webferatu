// What all our scripts in a page begin with: functions that the page cannot change, and the names of its elements.
#pragma once
// `P` takes each function from its prototype: in a form, a field called `children` would hide that of the form.
#define BASE_JS \
    "const P=(o,k)=>{const d=o&&Object.getOwnPropertyDescriptor(o.prototype,k);return d?Function.prototype.call.bind(d.get||d.value):()=>undefined};" \
    "const type=P(Node,'nodeType'),parent=P(Node,'parentNode'),nodes=P(Node,'childNodes'),root=P(Node,'getRootNode'),raw=P(Node,'textContent'),attr=P(Element,'getAttribute'),has=P(Element,'hasAttribute'),local=P(Element,'localName'),shadow=P(Element,'shadowRoot'),box=P(Element,'getBoundingClientRect'),near=P(Element,'closest'),inner=P(HTMLElement,'innerText');" \
    "const all=(r,s)=>(type(r)===9?P(Document,'querySelectorAll'):type(r)===11?P(DocumentFragment,'querySelectorAll'):P(Element,'querySelectorAll'))(r,s);" \
    "const clean=(s,n)=>{s=String(s??'').slice(0,n*4).replace(/[\\s\\p{Cc}\\p{Cs}]+/gu,' ').trim();return s.length>n?s.slice(0,n).replace(/\\p{Cs}$/u,'')+'...':s};" \
    "const words=(e,n)=>clean(inner(e)??raw(e),n),q=s=>JSON.stringify(s);" \
    "const names=globalThis[Symbol.for('webferatu')]??=new WeakMap,back=globalThis[Symbol.for('webferatu.back')]??=new Map,said=globalThis[Symbol.for('webferatu.said')]??=new WeakMap;let next=from;const name=e=>{let n=names.get(e);if(!n){names.set(e,n='e'+ ++next);back.set(n,new WeakRef(e))}return n};" \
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
    "const frame=e=>{const w=P(HTMLIFrameElement,'contentWindow')(e);for(let k=0;k<window.length;k++)if(window[k]===w)return k;return -1};" \
    "const turned=e=>{for(let n=e;n&&type(n)===1;n=parent(n)){const m=getComputedStyle(n).transform;if(m!=='none'&&!/^matrix\\([^,]+, 0, 0, /.test(m))return true}return false};"
