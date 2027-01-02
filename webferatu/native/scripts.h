// Scripts that run in a page, the same for each system.
#pragma once

// In a world of its own: the page can neither fake nor stop it.
// Its height changes our frame, and the frame may change its height again. Such changes come in the same turn as `resize`,
// or soon after it and as much larger than the window as the one before. A message ends the turn: timers are slow in a page off the screen.
// A scroll bar that comes and goes changes only the width, which says nothing about this.
// Three in a row are followed at once, then two after a rest, one more if the page would be cut. Then only a change of its own counts.
#define WF_SIZE_JS \
    "(()=>{const root=document.documentElement,tell=webkit.messageHandlers.size;let seen='',told='',times=0,ours=false,resized=-1e9,high=0,over=0,later=0,width=innerWidth;const turn=new MessageChannel;turn.port1.onmessage=()=>ours=false;" \
    "const size=()=>{const box=root.getBoundingClientRect().height,full=root.scrollHeight;return [Math.ceil(Math.max(box,full>innerHeight?full:0)),root.scrollWidth]};" \
    "const say=()=>{const now=size();if(''+now!==told){told=''+now;tell.postMessage(now)}};" \
    "const measure=()=>{const now=size();if(''+now===seen)return;seen=''+now;if(now[0]!==high){const more=now[0]-innerHeight;times=ours||more===over&&performance.now()-resized<1500?times+1:0;high=now[0];over=more}clearTimeout(later);" \
    "if(times<4)say();else if(times<(now[0]>innerHeight?7:6))later=setTimeout(say,400)};" \
    "addEventListener('resize',()=>{if(innerWidth===width){ours=true;resized=performance.now();turn.port2.postMessage(0)}width=innerWidth});" \
    "const see=new ResizeObserver(measure);see.observe(root);" \
    "const ready=()=>{if(document.body)see.observe(document.body);measure();tell.postMessage('ready')};" \
    "document.readyState==='loading'?addEventListener('DOMContentLoaded',ready,{once:true}):ready()})()"

// The console and the errors of a page, in its own world. `port` is the name of the handler that hears them.
// A script that talks without end would fill the memory of the app, which cannot read as fast: after 16 million letters in one turn the rest is dropped. But the last `save` always goes, in the next turn.
#define WF_CONSOLE(port) "const port=webkit.messageHandlers." port ",put=port.postMessage.bind(port),text=JSON.stringify,most=1<<24,turn=new MessageChannel;let room=most,last='',lost=false;" \
     "const post=s=>{if(room===most)turn.port2.postMessage(0);if(room>0){room-=s.length+100;put(s)}else if(/^(un)?saved:/.test(s))last=s;else if(!lost){lost=true;put('error:webferatu: the page talks faster than the app reads, so some of it was dropped')}};" \
     "turn.port1.onmessage=()=>{const s=last;room=most;last='';if(s)post(s)};" \
     "const say=(level,s)=>post(level+':'+String(s).slice(0,8192).replace(/[\\0\\p{Surrogate}]/gu,'\\ufffd'));" \
     "const show=v=>{if(typeof v==='string')return v;if(v instanceof Error)return v.name+': '+v.message;try{return text(v)??String(v)}catch{return String(v)}};" \
     "for(const level of ['log','info','warn','error','debug']){const old=console[level];console[level]=(...all)=>{say(level,all.map(show).join(' '));old.apply(console,all)}}" \
     "addEventListener('error',e=>{const at=e.target;say('error',at&&at!==window&&(at.src||at.href)?'not loaded: '+(at.src||at.href):e.message+' (line '+e.lineno+')')},true);" \
     "addEventListener('unhandledrejection',e=>say('error',show(e.reason)));"

// JavaScriptCore runs a script of only calls and values, as `draw([1,2])`, by a short way for JSONP. An error there has no place,
// so WebKit hides its text as that of another site. A comment before such a script sends it the long way. It changes nothing else:
// a script that has only half arrived goes on behind it. Later it is taken out again. A page with a policy of its own may allow only the exact text, so it is left alone.
// Chromium has no such short way.
#ifdef _WIN32
#define WF_ERRORS_JS ""
#else
#define WF_ERRORS_JS \
    "{const ours=[],see=new MutationObserver(all=>{if(document.querySelector('meta[http-equiv=\"content-security-policy\" i]:not(#webferatu-closed)'))return;for(const a of all)for(const s of a.addedNodes)" \
    "if(s.localName==='script'&&!s.hasAttribute('src')&&(!s.type||/javascript/i.test(s.type))&&s.text.length<20000&&/^(?=[^]*[(=])[\\s\\w$.,:;()[\\]{}=+-]+$/.test(s.text.replace(/\"(?:[^\"\\\\\\n]|\\\\.)*\"|'(?:[^'\\\\\\n]|\\\\.)*'/g,'0'))){const note=document.createTextNode('/**/');ours.push(note);s.prepend(note)}});" \
    "see.observe(document,{childList:true,subtree:true});addEventListener('DOMContentLoaded',()=>{see.disconnect();for(const note of ours)note.remove()},{capture:true,once:true})}"
#endif

// What a page may use: `webferatu.send(value)`, `webferatu.save(value)`, `webferatu.saved` and `webferatu.onmessage = value => {}`. And its console.
#define WF_PAGE_JS \
    "(()=>{" WF_CONSOLE("webferatu") WF_ERRORS_JS \
    "Object.defineProperty(window,'webferatu',{value:Object.seal({send(value){const s=text(value)??'null';s.length>1048576?say('error','webferatu: a text longer than 1 MB was dropped'):post('message:'+s)},save(value){let s;try{s=text(value)??'null'}catch(e){post('unsaved:'+show(e));return}s.length>1048576?post('unsaved:the value is longer than 1 MB'):post('saved:'+s)},saved:null,onmessage:null})})})()"

#define WF_USED_JS "for(const what of ['click','input','gesturestart'])addEventListener(what,e=>{if(e.isTrusted)webkit.messageHandlers.used.postMessage(1)},true)"

// WebRTC and WebTransport go around block lists and proxies.
#define WF_GUARD_JS \
    "for(const k of ['RTCPeerConnection','webkitRTCPeerConnection','RTCDataChannel','RTCIceCandidate','RTCSessionDescription','WebTransport','SharedWorker'])" \
    "try{Object.defineProperty(self,k,{value:undefined,writable:false,configurable:false})}catch{}"

// `document.execCommand('print')` opens the panel of Edge. What a page changes later in `String` or `Function` is not used here.
#define WF_NO_PRINT_JS \
    "if(self.Document){const own=Document.prototype.execCommand,{apply}=Reflect,lower=String.prototype.toLowerCase;" \
    "Document.prototype.execCommand=function execCommand(name,...more){name=`${name}`;return apply(lower,name,[])==='print'?false:apply(own,this,[name,...more])}}"

// The system would ask the person for speech recognition and a picture of the screen.
#define WF_NO_QUESTIONS_JS \
    "for(const k of ['SpeechRecognition','webkitSpeechRecognition'])try{Object.defineProperty(self,k,{value:undefined,writable:false,configurable:false})}catch{}" \
    "try{Object.defineProperty(MediaDevices.prototype,'getDisplayMedia',{value:()=>Promise.reject(new DOMException('A widget cannot see the screen','NotAllowedError')),writable:false,configurable:false})}catch{}"
