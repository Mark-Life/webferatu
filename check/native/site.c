// A small site on 127.0.0.1 for panels. Until `check_site_open` nobody answers at its port.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include "sockets.h"
#else
#include <arpa/inet.h>
#include <pthread.h>
#include <sys/socket.h>
#include <unistd.h>
#ifdef __linux__
#include <signal.h>
#define SO_NOSIGPIPE SO_KEEPALIVE
#endif
static void wf_patient(int s) { struct timeval t = { 2, 0 }; int yes = 1; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t); setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof yes); }
#endif

static int site;
static struct sockaddr_in place;
static _Atomic int times, go_on;
void check_site_go_on(void) { go_on = 1; }
// Linux hears this way what the page of a camera says: see linux_panel.c.
_Atomic uint32_t wf_site_said;

// A crypto key that no script can read, kept in a store: WebKit wants a secret of the app for that.
#define STORES_KEY "async()=>{const d=await new Promise((y,n)=>{const r=indexedDB.open('k',1);r.onupgradeneeded=()=>r.result.createObjectStore('k');r.onsuccess=()=>y(r.result);r.onerror=n}),q=f=>new Promise((y,n)=>{const r=f(d.transaction('k','readwrite').objectStore('k'));r.onsuccess=()=>y(r.result);r.onerror=n}),way={name:'AES-GCM',iv:new Uint8Array(12)};let have=await q(s=>s.get('all'));if(!have){const key=await crypto.subtle.generateKey({name:'AES-GCM',length:128},false,['encrypt','decrypt']);have={key,text:await crypto.subtle.encrypt(way,key,new TextEncoder().encode('words'))};await q(s=>s.put(have,'all'));return 'made'}else return 'read '+new TextDecoder().decode(await crypto.subtle.decrypt(way,have.key,have.text))}"

static const struct { const char *path, *more, *body; } PAGES[] = {
    { "/a", "", "<title>page a</title>a" },
    { "/b", "", "<title>page b</title>b" },
    { "/gray", "", "<title>gray</title><body style='background:#123456'>" },
    { "/tall", "", "<title>tall</title><meta name=color-scheme content='light dark'><body style='margin:0'><input id=i style='position:fixed;left:20px;top:20px;width:200px'><div style='height:5000px'></div>" },
    { "/shop", "", "<!doctype html><title>Tea shop</title><meta name=color-scheme content='light dark'><style>body{font:15px system-ui;margin:0;background:light-dark(#faf7f2,#1b1a18);color:light-dark(#2c2620,#eee6da)}header{padding:22px 28px;display:flex;justify-content:space-between;border-bottom:1px solid #8884}h1{font-size:26px;margin:28px 28px 4px}p{margin:0 28px 22px;opacity:.7}main{display:grid;grid-template-columns:1fr 1fr;gap:18px;padding:0 28px}div{border-radius:14px;background:light-dark(#fff,#282622);padding:16px;box-shadow:0 1px 3px #0003}i{display:block;height:110px;border-radius:9px;margin-bottom:12px}b{float:right}a{display:inline-block;margin-top:12px;padding:7px 14px;border-radius:8px;background:#3a7d5c;color:#fff;text-decoration:none}nav{margin:0 28px 20px;display:flex;gap:12px}input,select{font:inherit;padding:6px 10px;border-radius:8px;border:1px solid #8888}</style><header><strong>Leaf and Cup</strong><span id=basket>Basket (2)</span></header><h1>New this week</h1><p>Small farms, picked in spring.</p><nav><input aria-label='Words on the card' placeholder='Words on the card'><select aria-label=Parcel><option>Plain parcel<option>Gift box</select></nav><main></main><script>let teas=2;const add=()=>{basket.textContent='Basket ('+ ++teas+')';return false};for(const [n,p,c] of [['Sencha','12','#9fc08a'],['Oolong','16','#c9a26b'],['Assam','9','#a8583a'],['White Peony','21','#d9d2b8'],['Genmaicha','11','#b7b06a'],['Earl Grey','10','#6f7f9c']])document.querySelector('main').insertAdjacentHTML('beforeend',`<div><i style='background:linear-gradient(135deg,${c},${c}88)'></i><b>${p} EUR</b>${n}<br><a href='#' onclick='return add()'>Add</a></div>`)</script>" },
    { "/point", "", "<!doctype html><title>point</title><style>body{margin:0;font:16px system-ui}.at{position:absolute}iframe{border:2px solid #000;padding:3px}</style><h1 class=at style='left:20px;top:0;margin:0'>Tea <b>today</b></h1><p style='display:none'>never seen</p><form><input name=children type=hidden><input name=parentNode type=hidden><button type=button class=at id=add data-k='1' style='left:20px;top:60px;width:120px;height:40px;background:#0a0;border:0'>Add   to\nbasket</button><label class=at style='left:160px;top:60px'>Mail <input id=mail value='a@b.c' size=8></label><input class=at type=password placeholder=Word value=geheim style='left:160px;top:90px;width:90px'></form><x-card class=at style='left:20px;top:120px;width:120px;height:40px'></x-card><div class=at style='left:160px;top:120px;cursor:pointer'>Div to click</div><div class=at id=old style='left:20px;top:300px;width:100px;height:40px'>old</div><div class=at id=new style='left:140px;top:300px;width:100px;height:40px'>new</div><script>const log=[];for(const k of ['mousemove','mouseover','mousedown','mouseup','click','pointerdown','pointermove','keydown','blur','focus','contextmenu','wheel'])addEventListener(k,()=>log.push(k),true);new MutationObserver(l=>log.push('changed')).observe(document,{childList:true,attributes:true,subtree:true});customElements.define('x-card',class extends HTMLElement{connectedCallback(){this.attachShadow({mode:'open'}).innerHTML='<div><button style=\"width:120px;height:40px\">Inside</button></div>'}});const f=document.createElement('iframe');f.src='http://localhost:'+location.port+'/inner';f.title='Other site';f.className='at';f.style='left:20px;top:180px;width:200px;height:100px';document.body.append(f);function Old(){}function New(){}const h=location.origin;old.__reactFiber$a={type:'div',_debugOwner:null,_debugSource:{fileName:'/w/src/Old.jsx',lineNumber:7,columnNumber:3},return:{type:Old}};document.getElementById('new').__reactFiber$a={type:'div',_debugOwner:null,_debugStack:{stack:'x@'+h+'/node_modules/r.js:1:1\\nNew@'+h+'/src/Add.jsx:3:9'},return:{type:{render:New}}};console.log('hello',{a:1});console.error('bad thing');fetch('/gone');setTimeout(()=>{throw new Error('oops')},10)</script>" },
    { "/words", "", "<title>words</title><body style='margin:0'><p id=p>Words of the frame</p><script>onmessage=e=>{if(e.data==='ask'){let s;try{s=typeof webkit.messageHandlers.select}catch(x){s=String(x)}parent.postMessage(s,'*')}else getSelection().selectAllChildren(p)}</script>" },
    { "/inner", "", "<title>inner</title><body style='margin:0'><a href='/b' id=go style='position:absolute;left:10px;top:10px;width:80px;height:30px;background:#00f'>Go there</a><script>const log=[];for(const k of ['mousemove','mousedown','click'])addEventListener(k,()=>log.push(k),true);console.warn('from inside')</script>" },
    { "/src/Add.jsx", "Content-Type: text/javascript\r\n", "a\nb\nc\n//# sourceMappingURL=data:application/json;base64,eyJ2ZXJzaW9uIjozLCJzb3VyY2VzIjpbIkFkZC5qc3giXSwibmFtZXMiOltdLCJtYXBwaW5ncyI6IkFBQUE7O0VBV1EsOEJBS0EifQ==" },
    { "/shift", "", "<!doctype html><title>shift</title><style>body{margin:0}button{position:absolute;left:0;width:200px;height:50px}</style><button id=one style='top:0'>One</button><button id=two style='top:60px'>Two</button><script>const log=[];for(const k of ['pointerdown','mousedown','mouseup','click','dblclick'])addEventListener(k,()=>log.push(k),true)</script>" },
    { "/grid", "", "<!doctype html><title>grid</title><body style='margin:0'><script>for(let i=0;i<12;i++)document.body.insertAdjacentHTML('beforeend',`<button id=row${i} style='display:block;width:300px;height:50px;margin:0;border:0'>Row ${i}</button>`)</script>" },
    { "/scaled", "", "<!doctype html><title>scaled</title><body style='margin:0'><iframe id=f src='/grid' style='position:absolute;left:0;top:0;width:600px;height:600px;border:0;transform:scale(.5);transform-origin:0 0'></iframe>" },
    { "/bundle", "", "<!doctype html><title>bundle</title><style>body{margin:0}button{position:absolute;left:0;width:200px;height:40px}</style><button id=a style='top:0'>a</button><button id=b style='top:50px'>b</button><button id=c style='top:100px'>c</button><script>function Card(){}const at='at x ('+location.origin+'/bundle.js:',put=(e,lines,name)=>e.__reactFiber$a={type:'button',_debugOwner:null,_debugStack:{stack:lines.map(l=>at+l+':1)').join('\\n')},return:{type:name?{displayName:name}:Card}};put(a,[1,2]);put(b,[1]);put(c,[1],'Card\\nName')</script>" },
    { "/bundle.js", "Content-Type: text/javascript\r\n", "a\nb\n//# sourceMappingURL=data:application/json;base64,eyJ2ZXJzaW9uIjozLCJzb3VyY2VzIjpbIm5vZGVfbW9kdWxlcy9yZWFjdC9qc3guanMiLCJzcmMvQ2FyZC5qc3giXSwibmFtZXMiOltdLCJtYXBwaW5ncyI6IkFBQUE7QUNJTSJ9" },
    { "/names", "", "<!doctype html><title>names</title><style>.x{position:relative}.x input{opacity:0;position:absolute}</style><p>plain words</p><label class=x><input type=checkbox checked><span>Styled checkbox</span></label><div contenteditable aria-label=Message>Draft in the editor</div><div role=combobox aria-label=City><input value=Riga><button>Open list</button></div>"
        "<ul role=tree><li role=treeitem>src<ul role=group><li role=treeitem>app.js</li></ul></li></ul><a href='#x'><p>Card text</p><button>Buy in card</button></a><div style='position:absolute;left:-9999px'>OFFSCREEN words</div><div style='font-size:0'>SIZE0 words</div><div style='height:0;overflow:hidden'>CLIPPED words</div><div style='opacity:0'>FAINT</div><div style='visibility:hidden'>INVISIBLE<span style='visibility:visible'>SHOWN CHILD</span></div><input type=password value=PASSVALUE>" },
    { "/huge", "", "<title>huge</title><body><script>document.body.innerHTML=Array.from({length:40000},(_,i)=>'<p>line '+i+'</p>').join('')</script>" },
    { "/sand", "Content-Security-Policy: sandbox allow-scripts allow-modals\r\n", "<title>sand</title>" },
    { "/turned", "Content-Type: application/zip\r\nContent-Disposition: attachment; filename*=UTF-8''photo%E2%80%AEgpj.app\r\n", "PK" },
    { "/zip", "Content-Type: application/zip\r\n", "PK" },
    { "/set", "Set-Cookie: kept=yes; Max-Age=86400\r\n", "<title>wait</title><script>localStorage.kept='yes';document.title='set'</script>" },
    { "/session", "Set-Cookie: kept=yes; Max-Age=86400\r\nSet-Cookie: short=yes\r\n", "<title>wait</title><script>localStorage.kept='yes';document.title='set'</script>" },
    { "/get", "", "<title>wait</title><script>document.title=document.cookie+'|'+localStorage.kept</script>" },
    { "/mail", "", "<title>mail</title><a href='mailto:a@b.c' style='position:fixed;inset:0'>mail</a>" },
    { "/mails-alone", "", "<title>alone</title><script>location='mailto:a@b.c'</script>" },
    { "/opens", "", "<title>opens</title><a onclick=\"w=window.open('/child');return false\" href='#' style='position:fixed;inset:0'>open</a><script>onmessage=e=>document.title='heard '+e.data</script>" },
    { "/opens-alone", "", "<title>wait</title><script>document.title=window.open('/child')?'opened':'refused'</script>" },
    { "/tricks", "", "<title>wait</title><script>onmessage=e=>document.title=JSON.stringify(e.data);const f=document.createElement('iframe');f.src='http://localhost:'+location.port+'/trick';document.write('<body>');document.body.append(f)</script>" },
    { "/trick", "", "<body><script>const t=s=>{const f=document.createElement('iframe');if(s)f.srcdoc='x';document.body.append(f);return f.contentWindow};onload=()=>parent.postMessage([prompt('Password?'),t().prompt('Password?'),t(1).prompt('Password?'),confirm('Sure?')],'*')</script>" },
    { "/ads", "", "<title>ads</title><body style='margin:0'><script>onmessage=e=>document.title=JSON.stringify(e.data);const f=document.createElement('iframe');f.allow='camera';f.style='position:fixed;inset:0;width:100%;height:100%;border:0';f.src='http://localhost:'+location.port+'/ad';document.body.append(f)</script>" },
    { "/ad", "", "<body style='margin:0'><a style='position:fixed;inset:0'>ad</a><script>const wait=ms=>new Promise(d=>setTimeout(d,ms));onclick=async()=>{const w=open('');await wait(1000);const said=w.prompt('Password?');const cam=await Promise.race([w.navigator.mediaDevices.getUserMedia({video:true}).then(()=>'sees',()=>'no'),wait(6000).then(()=>'silent')]);parent.postMessage([said,cam],'*');await wait(300);const f=document.createElement('iframe');f.src=URL.createObjectURL(new Blob(['PK'],{type:'application/zip'}));document.body.append(f)}</script>" },
    { "/nag", "", "<title>nag</title><body style='margin:0'><script>onmousedown=()=>{onmousedown=null;const a=document.createElement('a');a.href='#x';document.body.append(a);let n=0;const i=setInterval(()=>{if(++n>9)clearInterval(i);confirm('nag '+n);a.click()},200)}</script>" },
    { "/child", "", "<title>child</title><script>opener.postMessage('hello','*')</script>" },
    { "/endless", "", "<title>endless</title><script>setTimeout(()=>{for(;;);},300)</script>" },
    { "/file", "", "<title>file</title><input type=file id=f style='position:fixed;inset:0;width:100%;height:100%'><script>f.oncancel=()=>document.title='no file';f.onchange=()=>document.title='a file'</script>" },
    { "/asks", "", "<title>wait</title><script>const said=[],slow=()=>new Promise(r=>setTimeout(r,2000,'nothing'));(async()=>{for(const f of [()=>navigator.mediaDevices.getDisplayMedia()])said.push(await Promise.race([(async()=>f())().then(()=>'yes',()=>'no'),slow()]));said.push(!!(self.SpeechRecognition||self.webkitSpeechRecognition));document.title=said.join()})()</script>" },
    { "/nags", "", "<title>nags</title><script>var n=0;setTimeout(()=>{for(;n<500;n++)confirm('again '+n)})</script>" },
    { "/unsaved", "", "<title>unsaved</title><body style='height:100vh;margin:0'><script>onclick=()=>used=true;onbeforeunload=e=>{e.preventDefault();return 'x'}</script>" },
    { "/named", "Content-Disposition: attachment; filename=\"../.profile\"\r\n", "<title>named</title>" },
    { "/drive", "", "<!doctype html><title>drive</title><style>body{margin:0;font:13px system-ui;height:3200px}.at{position:absolute;left:20px;height:28px;box-sizing:border-box}</style>"
        "<button class=at id=b style='top:20px;width:100px' onclick=\"said.textContent='tea added'\">Put in basket</button><input class=at id=i placeholder=Name style='top:60px'><select class=at id=s aria-label=Size style='top:100px' onchange=\"said.textContent='size '+this.value\"><option value=s>Small<option value=l>Large</select>"
        "<button class=at id=c style='top:140px'>Under</button><div style='position:absolute;left:10px;top:136px;width:90px;height:36px;background:#fc0'>Banner</div><button class=at disabled style='top:180px'>Off</button><div class=at contenteditable id=note aria-label=Note style='top:220px;width:120px;border:1px solid'></div>"
        "<input class=at type=date id=day aria-label=Day style='top:260px'><button class=at style='top:300px' onclick=\"self.sure=confirm('sure?')\">Ask</button><button class=at style='top:340px' onmouseenter=\"said.textContent='menu open'\">Menu</button><button class=at style='top:380px' ondblclick=\"said.textContent='twice'\">Twice</button><button class=at id=gone style='top:420px'>Gone soon</button>"
        "<button class=at style='top:3000px' onclick=\"said.textContent='far clicked'\">Far</button><p id=said style='position:absolute;left:180px;top:200px'></p><script>const log=[];for(const k of ['mousemove','mousedown','mouseup','click','keydown','input','change'])addEventListener(k,e=>log.push(k+(e.key?':'+e.key:'')+(e.isTrusted?'+':'-')+(k==='click'&&e.target.id==='c'?':c':'')),true);"
        "const f=document.createElement('iframe');f.src='http://localhost:'+location.port+'/deep';f.style='position:absolute;left:180px;top:20px;width:180px;height:120px;border:3px solid;padding:5px';document.body.append(f)</script>" },
    { "/deep", "", "<title>deep</title><body style='margin:0;height:600px'><div id=w></div><button style='position:absolute;left:10px;top:400px' onclick=\"w.textContent='inside '+event.isTrusted\">Inner button</button><a href='/shop' target=_top style='position:absolute;left:10px;top:460px'>Leave</a>" },
    { "/where", "", "<title>wait</title><script>navigator.geolocation.getCurrentPosition(()=>document.title='here',()=>document.title='no place')</script>" },
    { "/keys", "", "<title>keys</title><input id=i><script>let log='',use='';onkeydown=e=>{if(e.key==='Control')return;log+=(e.metaKey||e.ctrlKey?'cmd-':'')+e.key+' ';if(e.key===use)e.preventDefault()}</script>" },
    { "/crypto", "", "<title>wait</title><script>(" STORES_KEY ")().catch(e=>'error '+e).then(x=>document.title=x)</script>" },
    { "/worker", "", "<title>wait</title><script>(async()=>{navigator.serviceWorker.onmessage=e=>document.title=e.data;await navigator.serviceWorker.register('/worker.js');(await navigator.serviceWorker.ready).active.postMessage(1)})().catch(e=>document.title='error '+e)</script>" },
    { "/worker.js", "Content-Type: text/javascript\r\n", "onmessage=e=>(" STORES_KEY ")().catch(x=>'error '+x).then(x=>e.source.postMessage(x))" },
    { "/framed", "", "<title>wait</title><script>onmessage=e=>document.title=e.data;const f=document.createElement('iframe');f.style='position:fixed;inset:0;width:100%;height:100%;border:0';f.src='http://localhost:'+location.search.slice(1)+'/wants';document.documentElement.append(f)</script>" },
    { "/wants", "", "<body style='height:100vh;margin:0'><script>onclick=()=>document.requestStorageAccess().then(()=>parent.postMessage('access yes','*'),()=>parent.postMessage('access no','*'));parent.postMessage('ready','*')</script>" },
};

#ifdef _WIN32
// A slow machine: each page comes so many seconds late.
static volatile float late;
void check_late(float seconds) { late = seconds; }
#endif

static void *answer(void *arg) {
    int c = (int)(intptr_t)arg; char b[8192], path[256] = ""; size_t n = 0; ssize_t got;
    wf_patient(c);
    while (n < sizeof b - 1 && (got = read(c, b + n, sizeof b - 1 - n)) > 0) { n += (size_t)got; b[n] = 0; if (strstr(b, "\r\n\r\n")) break; }
    if (n) sscanf(b, "%*s %255s", path);
    path[strcspn(path, "?")] = 0;
#ifdef _WIN32
    usleep((unsigned)(late * 1e6f));
#endif
    if (!strncmp(path, "/camera", 7)) wf_site_said = (uint32_t)(path[7] - '0');
    if (!strcmp(path, "/held")) for (int i = 0; i < 3000 && !go_on; i++) usleep(10000);
    const char *state = "404 Not Found", *more = "", *body = "<title>not there</title>"; char own[64];
    for (size_t i = 0; i < sizeof PAGES / sizeof *PAGES; i++) if (!strcmp(path, PAGES[i].path)) state = "200 OK", more = PAGES[i].more, body = PAGES[i].body;
    static _Atomic int late;
    if (!strcmp(path, "/later")) { if (late++) for (int i = 0; i < 400; i++) usleep(10000); state = "200 OK"; body = "<title>later</title>"; }
    if (!strcmp(path, "/count")) { snprintf(own, sizeof own, "<title>count %d</title>", ++times); state = "200 OK"; body = own; }
    // WebKitGTK sends the letter as Latin 1, the others as UTF-8.
    bool knows = strstr(b, "Basic YW5uOnfDtnJk") || strstr(b, "Basic YW5uOnf2cmQ=");
    if (!strcmp(path, "/secret") && knows) { state = "200 OK"; body = "<title>open</title>"; }
    else if (!strcmp(path, "/secret")) { state = "401 Unauthorized"; more = "WWW-Authenticate: Basic realm=\"check\"\r\n"; body = "<title>secret</title>"; }
    if (!strcmp(path, "/held")) { state = "200 OK"; body = "<title>held</title>"; }
    // 300000 bytes in 3 seconds, or less than it says.
    bool broken = !strcmp(path, "/broken");
    if (broken || !strcmp(path, "/slow")) {
        static const char some[10000];
        dprintf(c, "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: 300000\r\nConnection: close\r\n\r\n");
        for (int i = 0; i < (broken ? 5 : 30) && write(c, some, sizeof some) > 0; i++) usleep(100000);
        n = 0;
    }
    if (n) dprintf(c, "HTTP/1.1 %s\r\n%s%sCache-Control: no-store\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s", state, strstr(more, "Content-Type") ? "" : "Content-Type: text/html\r\n", more, strlen(body), body);
    close(c);
    return NULL;
}
static void *serve(void *arg) { for (;;) { int c = accept(site, NULL, NULL); if (c < 0) continue; pthread_t t; pthread_create(&t, NULL, answer, (void *)(intptr_t)c); pthread_detach(t); } }

uint32_t check_site_port(void) {
    go_on = 0;
    place = (struct sockaddr_in){ .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) }; socklen_t l = sizeof place;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    bool wrong = bind(s, (void *)&place, sizeof place) || getsockname(s, (void *)&place, &l);
    close(s);
    return wrong ? 0 : ntohs(place.sin_port);
}
uint32_t check_site_open(void) { pthread_t t; site = socket(AF_INET, SOCK_STREAM, 0); return !bind(site, (void *)&place, sizeof place) && !listen(site, 64) && !pthread_create(&t, NULL, serve, NULL); }
