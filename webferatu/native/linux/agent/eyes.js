// What an agent and a person see of a page: a tree in words, a picture, and what stands at a point.

// A page is at rest when it asked the web for nothing for `QUIET` seconds. One that loads gets `LOADS`, another `AT_MOST`.
const QUIET = 0.5, AT_MOST = 3, LOADS = 10, EVERY = 0.1, ANSWERS = 4;
// Letters of the whole tree, frames, and how deep these may stand in each other. `BLOCK`: names kept free while the page answers.
const LETTERS = 30000, FRAMES = 30, DEEP = 5, BLOCK = 5000;

const take_names = p => { const from = p.names; p.names += BLOCK; return from; };
const used_names = (p, from, last) => { if (last !== undefined && p.names === from + BLOCK) p.names = last; };

// The lines, or null when the page does not answer. `look`: its number when the agent reads it, or 0.
const words_in = async (p, look) => {
    const all = { left: LETTERS, frames: 0, cut: false, root: null };
    const read = async (node, deep) => {
        const from = take_names(p), r = await ask_in(p, node, 'tree', { from, most: Math.max(all.left, 0), look });
        if (!r) return node ? [] : null;
        used_names(p, from, r.next);
        all.cut ||= r.cut;
        all.left = r.left;
        const lines = r.out;
        // From the last to the first, so the lines that are not yet done keep their numbers.
        for (const [at, k] of r.frames.reverse()) {
            all.root ??= await tree(p);
            const inner = child(node ?? all.root, k, r.count);
            if (!inner || deep >= DEEP || ++all.frames > FRAMES) continue;
            const by = lines[at].slice(0, lines[at].indexOf('f'));
            lines[at] += ' ' + inner.address.slice(0, 300);
            lines.splice(at + 1, 0, ...(await read(inner, deep + 1)).map(l => `${by}  ${l}`));
        }
        return lines;
    };
    const lines = await read(null, 0);
    return { lines, cut: all.cut };
};
// For an act. `told`: the agent reads it.
const words_of = async (p, told) => {
    const look = told ? ++p.looks : 0, r = await within(ANSWERS, words_in(p, look));
    return { words: r?.lines?.join('\n') ?? '', look };
};

heard.see = async (n, ticket) => {
    const p = pages.get(n), began = now();
    for (;;) {
        const s = now_of(p), waited = now() - began;
        if (!s.lives) return;
        if (s.loads ? waited > LOADS : s.gone || waited > AT_MOST || (!s.open && !s.goes && s.quiet > QUIET)) break;
        await later(EVERY);
    }
    const nothing = now_of(p).gone, look = nothing ? 0 : ++p.looks, r = nothing ? null : await within(ANSWERS, words_in(p, look)), s = now_of(p);
    if (!s.lives) return;
    const lines = r?.lines;
    host('sight', p.n, SAW, ticket, lines ? s.w : 0, lines ? s.h : 0, (r?.cut ? 1 : 0) + (lines || s.gone ? 0 : 2) + (lines ? look * 4 : 0), whole_letters(lines?.join('\n') ?? ''), 0, 0, lines ? s.w : 0, lines ? s.h : 0);
};

// What stands at a point of the page. `rect`: where, in the page itself.
const at = async (p, x, y, full) => {
    let node = null, move = [0, 0], by = [1, 1];
    for (let deep = 0; ; deep++) {
        const from = full ? take_names(p) : 0, r = await ask_in(p, node, 'at', { x, y, full, from });
        if (full) used_names(p, from, r?.next ?? from);
        if (!r) return null;
        if (!('inner' in r)) return { ...r, node, rect: [r.box[0] * by[0] + move[0], r.box[1] * by[1] + move[1], r.box[2] * by[0], r.box[3] * by[1]] };
        const inner = child(node ?? await tree(p), r.inner, r.count);
        if (!inner || deep >= DEEP || !(r.scale[0] > 0 && r.scale[1] > 0)) return null;
        x = (x - r.out[0]) / r.scale[0]; y = (y - r.out[1]) / r.scale[1];
        move = [move[0] + r.out[0] * by[0], move[1] + r.out[1] * by[1]];
        by = [by[0] * r.scale[0], by[1] * r.scale[1]];
        node = inner;
    }
};

// Who points. The app sends the mouse here for the time, so the page hears nothing. `drawn`: what the frame shows, and where the mouse was then.
const POINTS = 3, DOUBLE = 0.4;
heard.pick = (n, on) => {
    const p = pages.get(n), s = now_of(p);
    if (!on || s.gone || s.hidden) { if (p.pick && !p.pick.over) ends_picking(p); else note(p, PICKED); return; }
    if (p.pick && !p.pick.over) return;
    p.pick = { at: null, drawn: [], drawn_at: '', clicks: 0, presses: 0 };
    host('points', p.n, 1);
};
const over = (p, k, seconds) => {
    k.over = true;
    host('marks', p.n);
    const mine = ++k.presses;
    later(seconds).then(() => { if (p.pick === k && k.presses === mine) { p.pick = null; host('points', p.n, 0); } });
};
const ends_picking = p => { const k = p.pick; if (!k || k.over) return; over(p, k, k.picked ? DOUBLE : 0); note(p, PICKED); };

const draws = (p, d) => {
    const z = now_of(p).zoom, r = (d?.rect ?? []).map(v => v * z);
    if (d) host('marks', p.n, 1, r[0] - 2, r[1] - 2, r[2] + 4, r[3] + 4); else host('marks', p.n);
    return r;
};
const shows = async (p, k, x, y) => {
    k.at = [x, y];
    if (k.over || k.picked) return;
    if (k.asking) { k.again = true; return; }
    k.asking = true;
    const z = now_of(p).zoom, d = await at(p, x / z, y / z, false);
    k.asking = false;
    if (k.over || k.picked || !k.at) return;
    k.drawn = draws(p, d); k.drawn_at = `${x} ${y}`;
    if (k.again) { k.again = false; await shows(p, k, ...k.at); }
};
// Each side within 2 points.
const holds = (a, b) => a.length && b.length && a[0] - 2 <= b[0] && a[1] - 2 <= b[1] && a[0] + a[2] + 2 >= b[0] + b[2] && a[1] + a[3] + 2 >= b[1] + b[3];
const source_of = async (p, d) => {
    const way = [];
    for (let f = d.node; f?.up; f = f.up) way.unshift(f.k);
    const r = await run(p, 1, host('source'), { way, path: d.path ?? [] });
    const good = Array.isArray(r) && r.length === 4 && r.every((v, i) => typeof v === (i < 2 ? 'string' : 'number')) && (r[0] || r[1]) && r[0].length <= 200 && r[1].length <= 2000;
    return good ? r : ['', '', 0, 0];
};
const picks = async (p, k, x, y) => {
    const s = now_of(p);
    if (k.picked || k.over || x < 0 || y < 0 || x >= s.w || y >= s.h) return;
    k.picked = true;
    const click = ++k.clicks;
    let found = null, from = ['', '', 0, 0];
    const done = picture => {
        if (k.over) return;
        if (!found) { ends_picking(p); return; }
        const f = found, r = f.rect, z = now_of(p).zoom;
        const text = [f.name, f.selector, f.text, f.html, f.address, ...from].map(v => String(v).replace(/\p{Cc}/gu, ' ')).join('\x1f');
        over(p, k, DOUBLE);
        p.picked = [x, y, now()];
        host('sight', p.n, PICKED, ...r, whole_letters(text), ...(picture ? r.map(v => v * z) : [0, 0, 0, 0]));
    };
    later(POINTS).then(() => { if (k.picked && k.clicks === click) done(false); });
    const d = await at(p, x / s.zoom, y / s.zoom, true);
    if (k.over) return;
    // Nothing stands there: the person goes on pointing.
    if (!d) { k.picked = false; return; }
    const r = draws(p, d), before = k.drawn;
    // The page has moved under a mouse that stood still: the person has not seen yet what this is.
    const other = k.drawn_at === `${x} ${y}` && !(holds(before, r) && holds(r, before));
    k.drawn = r; k.drawn_at = `${x} ${y}`;
    if (other) { k.picked = false; return; }
    found = d;
    from = await source_of(p, d);
    done(true);
};
// kind: 0 moves, 1 down, 2 up, 3 away, 4 scrolls, 5 Escape.
heard.points = (n, kind, x, y) => {
    const p = pages.get(n), k = p.pick;
    if (!k) return;
    // The second click of a double click is not for the page.
    if (k.over) { if (kind === 1) over(p, k, DOUBLE); return; }
    if (kind === 0) return k.at?.[0] === x && k.at[1] === y ? undefined : shows(p, k, x, y);
    // That of the picker before this one can come now.
    if (kind === 1) k.down = !(p.picked && now() - p.picked[2] < DOUBLE && Math.hypot(x - p.picked[0], y - p.picked[1]) < 4);
    if (kind === 2 && k.down) { k.down = false; return picks(p, k, x, y); }
    if (kind === 3 && !k.picked) { k.at = null; host('marks', p.n); }
    if (kind === 4 && k.at) return later(0.05).then(() => shows(p, k, ...k.at));
    if (kind === 5) ends_picking(p);
};

// The person looks for words. WebKit tells only if there are any.
const FINDS = 5, NO = 0, YES = 1, NOTHING_SAID = 2;
heard.find = async (n, ticket, words, back) => {
    const p = pages.get(n), s = now_of(p), tell = (how, why = '') => note(p, FOUND, ticket, how, 0, 0, why);
    if (s.gone || s.hung || s.still || !s.item) { tell(NOTHING_SAID, s.still ? 'the page waits for an answer to its question' : 'there is no page'); return; }
    if (!words) {
        const marks = p.sought ? within(FINDS, tree(p).then(t => Promise.all(all_of(t).map(f => ask(f.f, 'unmark'))))) : null;
        p.strayed = p.sought;
        host('find', p.n, '', 0);
        await marks;
        tell(NO);
        return;
    }
    p.sought = p.strayed = true;
    const r = await within(FINDS, new Promise(then => { p.found = then; host('find', p.n, words, back); }));
    if (r === undefined) tell(NOTHING_SAID, 'the page does not answer'); else tell(r ? YES : NO);
};
heard.hides = n => ends_picking(pages.get(n));
heard.found = (n, yes) => pages.get(n)?.found?.(yes);
