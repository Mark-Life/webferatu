// The agent in a panel, and the person who points: this runs in the helper, in a room of JavaScript of its own that no page can reach.
// `host` does what only C can do: see agent.c. `heard` has what C tells.
const SAW = 20, PICKED = 21, DID = 25, TAKEN = 26, WANTS = 27, PRESSED = 28, FOUND = 29;
const heard = {}, pages = new Map, frames = new Map, waits = new Map;
let count = 0;

const now = () => Number(host('now')) / 1000;
// Answers once C calls back with the number.
const waited = begin => new Promise(then => { const n = ++count; waits.set(n, then); begin(n); });
heard.back = (n, text) => { const then = waits.get(n); waits.delete(n); then?.(text); };
const later = seconds => waited(n => host('later', n, seconds * 1000));
const within = (seconds, work) => Promise.race([work, later(seconds).then(() => undefined)]);
const safely = work => work.catch(e => host('broken', `${e}\n${e?.stack}`));

// What is true of a page just now. `places`: how many points make one of the page. `open`: a request that is not old waits for its answer. `quiet`: seconds since the last one.
const now_of = p => {
    const [numbers, doors, item, address, site] = host('state', p.n).split('\x1f'), n = numbers.split(' ').map(Number);
    return { lives: !!n[0], gone: !!n[1], hidden: !!n[2], loads: !!n[3], goes: !!n[4], still: !!n[5], hung: !!n[6], asks: !!n[7], open: !!n[8], quiet: n[9] / 1000, w: n[10], h: n[11], zoom: n[12], family: n[13], doors, item, address, site };
};
// A page can have half a letter in its words, and a text with one would not arrive.
const whole_letters = text => String(text).replace(/\p{Cs}/gu, '\ufffd');
const note = (p, kind, a = 0, b = 0, c = 0, d = 0, text = '') => host('note', p.n, kind, a, b, c, d, whole_letters(text));

heard.opens = n => pages.set(n, { n, looks: 0, first: 0, names: 0, changed: 0, person: -100, acts: [], count: 0, guarded: new Map, owed: 0, sought: false, strayed: false });
heard.closes = n => { const p = pages.get(n); if (!p) return; pages.delete(n); stop(p); };
// Another page is there. `first`: the first look that can be of it.
heard.began = n => { const p = pages.get(n); p.sought = p.strayed = false; p.first = p.looks + 1; p.top = null; };
// Its page has failed, ended or hangs. `dead`: nobody is there who could say so.
heard.ends = (n, dead) => {
    const p = pages.get(n), { doors, family } = now_of(p);
    ends_picking(p);
    stop(p);
    p.top = null;
    if (dead && family < 2) heard.shuts(doors);
};

// Its page could not load. The acts go on: each of them finds that out, and says so.
heard.fails = n => { const p = pages.get(n); ends_picking(p); p.top = null; };

// A frame: its doors are those of its page, and of the windows that this opened.
heard.asks = (doors, text, door) => {
    const [id, top] = text.split(' ');
    let f = frames.get(id);
    if (!f) frames.set(id, f = { id, doors, top: !!top, born: ++count, tasks: [], waits: new Map });
    if (f.door) host('drop', f.door);
    f.door = door;
    give(f);
};
heard.says = text => {
    const [id, n] = text.split(' ', 2), f = frames.get(id);
    if (!f) return;
    if (!n) { lose(f); return; }
    const then = f.waits.get(Number(n));
    f.waits.delete(Number(n));
    then?.(JSON.parse(text.slice(id.length + n.length + 2)));
};
heard.shuts = doors => { for (const f of [...frames.values()]) if (f.doors === doors) lose(f); };
const lose = f => {
    frames.delete(f.id);
    if (f.door) host('drop', f.door);
    for (const then of f.waits.values()) then(null);
};
const give = f => { if (f.door && f.tasks.length) { const door = f.door; f.door = ''; host('answer', door, f.tasks.shift()); } };
// null: the frame is gone, or it broke.
const ask = (f, does, args = {}) => new Promise(then => {
    if (!f || !frames.has(f.id)) { then(null); return; }
    const n = ++count;
    f.waits.set(n, then);
    f.tasks.push(JSON.stringify({ n, does, with: args }));
    give(f);
});
// A script in the page itself, as by a click. `world`: 0 is ours, 1 that of the page.
const run = async (p, world, script, args = {}) => JSON.parse(await waited(n => host('run', p.n, n, world, script, JSON.stringify(args))) || 'null');

// Windows that a page opened have the same doors, and one that was closed says nothing. So with more than one the page itself is asked, once.
const top_now = async p => {
    const { doors, family } = now_of(p), all = [...frames.values()].filter(f => f.top && f.doors === doors);
    if (family < 2 && all.length < 2) return all[0] ?? null;
    if (!all.includes(p.top)) p.top = frames.get(await run(p, 0, "return globalThis[Symbol.for('webferatu.me')]?.me")) ?? null;
    if (p.top && family < 2) for (const f of all) if (f !== p.top) lose(f);
    return p.top;
};
// A page that has just begun has not asked yet.
const top_of = async p => {
    for (let i = 0; i < 25; i++) { const f = await top_now(p); if (f || !now_of(p).lives) return f; await later(0.02); }
    return null;
};
// Seconds that a frame has to come for its question, and how often the page answers meanwhile: this program can have stood still itself.
const BUSY = 0.2, TURNS_FOR_IT = 10;
// The page and its frames: `k` and `of` are as the page around it counts them.
const tree = async p => {
    const first = await top_of(p), { doors, family } = now_of(p);
    if (!first) return null;
    const mark = family > 1 ? `${++count} ${Math.random()}` : '';
    if (mark) await ask(first, 'mark', { mark });
    const all = [...frames.values()].filter(f => f.doors === doors && !f.top), told = new Map;
    for (const f of all) ask(f, 'where').then(r => { if (r) told.set(f, r); });
    // Frames of other sites answer in any order, and one can be busy. Who is still silent when the page itself has answered often is gone.
    const began = now(), silent = () => all.filter(f => frames.has(f.id) && !told.has(f));
    let own = null;
    for (let turn = 1; ; turn++) {
        own = await ask(first, 'where');
        if (!own) return null;
        if (!silent().length) break;
        // One that lives after all asks again, and is known again then.
        if (now() - began > BUSY && turn >= TURNS_FOR_IT) { silent().forEach(lose); break; }
        await later(0.005);
    }
    const known = new Map([['[]', { f: first, up: null, site: own.site, address: own.address, inner: [] }]]);
    const good = [...told].filter(([, r]) => !mark || r.seen === mark).sort(([a], [b]) => b.born - a.born).sort(([, a], [, b]) => a.way.length - b.way.length);
    for (const [f, r] of good) {
        const key = JSON.stringify(r.way), up = known.get(JSON.stringify(r.way.slice(0, -1))), [k, of] = r.way.at(-1) ?? [-1, 0];
        if (!up || known.has(key)) continue;
        const node = { f, up, k, of, site: r.site, address: r.address, inner: [] };
        known.set(key, node);
        up.inner.push(node);
    }
    return known.get('[]');
};
const child = (node, k, of) => node?.inner.find(c => c.k === k && c.of === of) ?? null;
const all_of = node => node ? [node, ...node.inner.sort((a, b) => a.k - b.k).flatMap(all_of)] : [];
// `node` can be of a page before. Then the page that is there now answers, and does not know the names.
const ask_in = async (p, node, does, args = {}) => node?.up ? ask(node.f, does, { ...args, top: false }) : ask(await top_of(p), does, { ...args, top: true });
