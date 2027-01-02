// What all our scripts in a page begin with: functions that the page cannot change, and the names of its elements.
#pragma once
// One rule for all that leaves a page: `hides` is true for a field that hides what is written, or did, or is for a password, a code or a card.
// It remembers what was a password from the first script on. So where a system can, this also runs when a page begins.
// The observer does not see into a shadow root, so what hides its text there is noted each time the person does something in it, or we look at it.
#define SECRET_JS \
    "const secrets=globalThis[Symbol.for('webferatu.secrets')]??=(()=>{const all=new WeakSet,note=(o,r)=>{for(const e of o.prototype.querySelectorAll.call(r,'input[type=password i]'))all.add(e)};" \
     "new MutationObserver(l=>{for(const m of l)if(/^password$/i.test(m.oldValue))all.add(m.target)}).observe(document,{subtree:true,attributeFilter:['type'],attributeOldValue:true});" \
     "for(const what of ['pointerdown','keydown','focusin','input'])addEventListener(what,x=>{for(const n of x.composedPath())if(n instanceof ShadowRoot)note(DocumentFragment,n)},true);note(Document,document);return all})();" \
    "const hides=e=>{if(e instanceof HTMLInputElement&&e.type==='password')secrets.add(e);return secrets.has(e)||/password|one-time|cc-/i.test(Element.prototype.getAttribute.call(e,'autocomplete'))||(getComputedStyle(e).webkitTextSecurity??'none')!=='none'};"
// `P` takes each function from its prototype: in a form, a field called `children` would hide that of the form.
#define BASE_JS SECRET_JS \
    "const P=(o,k)=>{const d=o&&Object.getOwnPropertyDescriptor(o.prototype,k);return d?Function.prototype.call.bind(d.get||d.value):()=>undefined};" \
    "const type=P(Node,'nodeType'),parent=P(Node,'parentNode'),nodes=P(Node,'childNodes'),root=P(Node,'getRootNode'),raw=P(Node,'textContent'),attr=P(Element,'getAttribute'),has=P(Element,'hasAttribute'),local=P(Element,'localName'),shadow=P(Element,'shadowRoot'),box=P(Element,'getBoundingClientRect'),near=P(Element,'closest'),inner=P(HTMLElement,'innerText');" \
    "const all=(r,s)=>(type(r)===9?P(Document,'querySelectorAll'):type(r)===11?P(DocumentFragment,'querySelectorAll'):P(Element,'querySelectorAll'))(r,s);" \
    "const clean=(s,n)=>{s=String(s??'').slice(0,n*4).replace(/[\\s\\p{Cc}\\p{Cs}]+/gu,' ').trim();return s.length>n?s.slice(0,n).replace(/\\p{Cs}$/u,'')+'...':s};" \
    "const words=(e,n)=>clean(inner(e)??raw(e),n),q=s=>JSON.stringify(s);" \
    "const names=globalThis[Symbol.for('webferatu')]??=new WeakMap,back=globalThis[Symbol.for('webferatu.back')]??=new Map,said=globalThis[Symbol.for('webferatu.said')]??=new Map;let next=from;const name=e=>{let n=names.get(e);if(!n){names.set(e,n='e'+ ++next);back.set(n,new WeakRef(e))}return n};" \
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
// What an element says: its words, those around it in its row or card, and where it leads. Many buttons only say "Delete". Words that a field shows until somebody writes are not its name.
#define SAYS_JS \
    "const fits=P(Element,'matches'),up=n=>parent(n)??(type(n)===11?P(ShadowRoot,'host')(n):null),ROW='tr,li,article,[role=row],[role=listitem],[role=article],[role=option],[role=treeitem]',FIELDS=['textbox','searchbox','spinbutton','password'],texts=new Map;" \
    "const text_of=n=>{let s=texts.get(n);if(s===undefined)texts.set(n,s=clean(words(n,300)+' '+[...all(n,'img[alt]')].slice(0,5).map(i=>attr(i,'alt')).join(' '),300));return s};" \
    "const own_of=e=>{const r=role(e),l=label(e,r);return FIELDS.includes(r)&&l===clean(attr(e,'placeholder'),120)?'':l};" \
    /* Text that is no button and no link: so it is the card, not only the place of its buttons. Without such text a link is its name. */ \
    "const plain=(n,e)=>[...nodes(n)].some(c=>type(c)===3?raw(c).trim():type(c)===1&&c!==e&&!fits(c,'button,a,select,script,style,[role=button]')&&plain(c,e));" \
    "const around=e=>{if(fits(e,ROW))return '';const own=words(e,300),less=n=>clean(own?text_of(n).replace(own,()=>' '):text_of(n),300);for(let n=up(e);n;n=up(n))if(type(n)===1&&fits(n,ROW))return less(n);" \
     "if(FIELDS.includes(role(e))&&own_of(e))return '';let some='';for(let n=up(e);n;n=up(n)){if(type(n)===11)continue;if(type(n)!==1||fits(n,'html,body,main,nav,header,footer,table,ul,ol')||raw(n).length>1000)break;const s=less(n);if(s.length>200)break;if(s&&plain(n,e))return s;if(!fits(e,'a')&&all(n,'a[href]').length)some||=s}return some};" \
    "const says=e=>[own_of(e),around(e),local(e)==='a'?attr(e,'href')??'':''];" \
    /* 0: the same. 1: only numbers are others. */ \
    "const bare=s=>s.replace(/\\d[\\d.,:]*/g,'0'),differ=(a,b)=>a.every((x,i)=>x===b[i])?0:a[2]===b[2]&&bare(a[0])===bare(b[0])&&bare(a[1])===bare(b[1])?1:2,with_row=(s,row)=>s+(row?' in '+q(clean(row,120)):'');" \
    /* `said`, by name: the last look with this element, and its words with the look that first had them. An element that is gone still counts, as another one may say its words now. */ \
    /* What is older than `KEPT` looks goes, but never the last words of an element in the page. `lost`: who read only this look or an older one cannot be told what it read. */ \
    "const KEPT=50,lose=n=>said.lost=Math.max(said.lost??-1,n),words_at=(id,look)=>said.get(id)?.all.filter(s=>s[0]<=look).at(-1)?.[1];" \
    "const keep_words=(id,w,look)=>{let s=said.get(id);if(!s)said.set(id,s={seen:0,all:[]});s.seen=look;if(!s.all.length||differ(s.all.at(-1)[1],w))s.all.push([look,w]);while(s.all[1]?.[0]<look-KEPT){lose(s.all[1][0]-1);s.all.shift()}};" \
    "const forget=look=>{for(const [id,s] of said){if(s.seen>=look-KEPT)continue;const e=back.get(id)?.deref();if(e&&P(Node,'isConnected')(e))continue;lose(s.seen);said.delete(id)}};"
