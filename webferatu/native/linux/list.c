// The list of a `<select>`. WebKit would open a window for it. Here it lies in the page, above all else, and the page cannot look into it.
#define _GNU_SOURCE
#include "helper.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// `v`: the place, and a line for each item. Its first letter: on, off, a title, or the one that is chosen now.
static const char SHOWS[] =
    "const [at,...lines]=v.split('\\n'),[x,y,w,h]=at.split(',').map(Number),host=document.createElement('div'),root=host.attachShadow({mode:'closed'}),tell=webkit.messageHandlers.used;"
    "globalThis.noList?.();host.popover='manual';host.style.cssText='all:initial;position:fixed;inset:auto;margin:0;padding:0;border:0;background:none;overflow:visible';"
    "root.innerHTML='<style>:host{color-scheme:light dark}ul{all:initial;display:block;box-sizing:border-box;margin:0;padding:4px;overflow:auto;border-radius:8px;border:1px solid #8885;background:light-dark(#fff,#2b2b2b);color:light-dark(#111,#eee);font:13px system-ui;box-shadow:0 4px 16px #0004;cursor:default;user-select:none}li{list-style:none;padding:4px 10px;border-radius:5px;white-space:nowrap}li.on{background:#3478f6;color:#fff}li.off{opacity:.45}li.title{font-weight:600;opacity:.6}</style><ul></ul>';"
    "const ul=root.querySelector('ul'),items=lines.map((l,i)=>{const li=document.createElement('li');li.textContent=l.slice(1);li.className=l[0]==='x'?'off':l[0]==='t'?'title':'';ul.append(li);return {li,i,can:l[0]==='.'||l[0]==='*'}});"
    "let on=lines.findIndex(l=>l[0]==='*');const light=(i,see)=>{items[on]?.li.classList.remove('on');on=i;items[i]?.li.classList.add('on');if(see)items[i]?.li.scrollIntoView({block:'nearest'})};"
    "const end=i=>{globalThis.noList=null;host.remove();for(const [what,f] of hears)removeEventListener(what,f,true);tell.postMessage('pick:'+i)};globalThis.noList=()=>end(-1);"
    "const step=d=>{for(let i=on+d;i>=0&&i<items.length;i+=d)if(items[i].can)return light(i,true)};"
    "const mine=e=>e.composedPath()[0]?.getRootNode?.()===root?items.find(t=>t.li===e.composedPath()[0].closest?.('li')):null;"
    "const hears=[['mousedown',e=>{if(e.target!==host){end(-1);return}e.preventDefault();e.stopImmediatePropagation()}],['mouseup',e=>{if(e.target===host)e.stopImmediatePropagation()}],['blur',e=>{if(e.target===window)end(-1)}],['resize',()=>0],"
    "['keydown',e=>{const d={ArrowDown:1,ArrowUp:-1}[e.key];if(d)step(d);else if(e.key==='Enter'||e.key===' ')end(on);else if(e.key==='Escape'||e.key==='Tab')end(-1);else if(e.key.length===1){const k=e.key.toLowerCase(),next=[...items.slice(on+1),...items.slice(0,on+1)].find(t=>t.can&&t.li.textContent.trim().toLowerCase().startsWith(k));if(next)light(next.i,true)}e.preventDefault();e.stopImmediatePropagation()}]];"
    "for(const [what,f] of hears)addEventListener(what,f,true);"
    "ul.addEventListener('mousemove',e=>{const t=e.target.closest('li'),i=items.findIndex(x=>x.li===t);if(i>=0&&items[i].can&&i!==on)light(i)});ul.addEventListener('click',e=>{const t=e.target.closest('li'),i=items.findIndex(x=>x.li===t);if(items[i]?.can)end(i)});"
    "document.documentElement.append(host);host.showPopover();"
    "const below=innerHeight-y-h-4,above=y-4,all=ul.offsetHeight,down=below>=all||below>=above,most=Math.max(40,Math.min(all,down?below:above));"
    "ul.style.minWidth=w+'px';ul.style.maxHeight=most+'px';host.style.left=Math.max(0,Math.min(x,innerWidth-Math.max(w,ul.offsetWidth)))+'px';host.style.top=Math.max(0,down?y+h+2:y-most-2)+'px';light(on,true)";

void wf_no_list(Page *p) {
    Object *menu = p->menu;
    p->menu = NULL;
    if (!menu) return;
    webkit_option_menu_close(menu);
    g_object_unref(menu);
}

int wf_lists(Object *view, Object *menu, void *event, Box *at, Page *p) {
    (void)view; (void)event;
    wf_no_list(p);
    if (wf_agent_works(p)) { webkit_option_menu_close(menu); return 1; }
    unsigned count = webkit_option_menu_get_n_items(menu);
    size_t size = 100;
    for (unsigned i = 0; i < count; i++) size += strlen(webkit_option_menu_item_get_label(webkit_option_menu_get_item(menu, i))) + 2;
    char *all = malloc(size);
    if (!all) return 1;
    double dots = p->dots / gtk_widget_get_scale_factor(p->view);
    size_t to = (size_t)snprintf(all, 100, "%.1f,%.1f,%.1f,%.1f", at->x / dots, at->y / dots, at->w / dots, at->h / dots);
    for (unsigned i = 0; i < count; i++) {
        void *item = webkit_option_menu_get_item(menu, i);
        bool title = webkit_option_menu_item_is_group_label(item), on = webkit_option_menu_item_is_enabled(item), now = webkit_option_menu_item_is_selected(item);
        all[to++] = '\n'; all[to++] = title ? 't' : !on ? 'x' : now ? '*' : '.';
        for (const char *c = webkit_option_menu_item_get_label(item); *c; c++) all[to++] = *c == '\n' ? ' ' : *c;
    }
    all[to] = 0;
    p->menu = g_object_ref(menu);
    wf_ours(p, SHOWS, all);
    free(all);
    return 1;
}

void wf_picked(Page *p, int item) {
    Object *menu = p->menu;
    if (!menu) return;
    if (item >= 0 && (unsigned)item < webkit_option_menu_get_n_items(menu)) webkit_option_menu_activate_item(menu, (unsigned)item);
    wf_no_list(p);
}
