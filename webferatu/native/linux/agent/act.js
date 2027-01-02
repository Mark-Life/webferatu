// An agent uses a page. Its clicks and keys go straight into the page, past the window: so the mouse and the keys of the person stay where they are.
// A second pointer shows where. As soon as the person uses the page, all of it ends.

const CLICK = 0, TWICE = 1, HOVER = 2, TYPE = 3, KEYS = 4, CHOOSE = 5, SCROLL = 6, WAIT = 7, RIGHT = 8, DRAG = 9, FIND = 10;
const NAMES = ['click', 'click', 'hover', 'type', '', 'choose', 'scroll', '', 'right', 'drag'];
const DONE = 0, GONE = 1, COVERED = 2, OUTSIDE = 3, NOT_READY = 4, CANNOT = 5, TIME_UP = 6, REFUSED = 7;
const FREE = 0, ASKED = 1, OFF = 2;
const HAS_TEXT = 0, HAS_ELEMENT = 1, AT_ADDRESS = 2, IS_QUIET = 3;
// Seconds. The person has to be quiet for `PERSON`; the pointer goes `LEAVES` after the last act. Within `LIMIT` each act has its answer, whatever the page does.
const PERSON = 1, LEAVES = 3, AT_LEAST = 0.15, REST = 0.3, STEP = 0.05, LOOKS = 0.25, LIMIT = 20, MOVES = 0.25;
const MOUSE_MOVES = 0, MOUSE_DOWN = 1, MOUSE_UP = 2;
const STOPPED = 'it opens a menu or a window of Linux: that was stopped', NO_ANSWER = 'the page does not answer';

// An act is a walk of questions to the page. After each of them it can be over, or something else is first in the line: then the walk ends there.
const OVER = Symbol('over');
const whole = a => a.of ?? a;
const lives = a => { a = whole(a); return !a.over && pages.get(a.p.n) === a.p && a.p.acts[0] === a && now_of(a.p).lives; };
const still = async (a, work) => { const r = await work; if (!lives(a)) throw OVER; return r; };
const sleep = (a, seconds) => still(a, later(seconds));
const until = async (a, right) => { while (!right()) await sleep(a, 0.02); };
const goes = (a, walk) => walk(a).catch(e => { if (e !== OVER) { host('broken', `${e}\n${e?.stack}`); finish(a, NOT_READY, NO_ANSWER); } });
const ends = (a, how, say = '', after, look) => { finish(a, how, say, after, look); throw OVER; };

const moved = a => { const s = now_of(a.p); return a.address !== undefined && (a.address !== s.address || a.item !== s.item); };
const finish = (a, how, say = '', after, look = how === GONE ? a.p.looks : 0) => {
    if (!lives(a)) return;
    if (a.of) {
        a = a.of;
        if (how !== COVERED && how !== NOT_READY) say = say ? `where it goes: ${say}` : 'where it goes';
    }
    const p = a.p;
    a.over = true;
    lets_go(a);
    p.acts.shift();
    note(p, DID, a.ticket, how, (moved(a) ? 1 : 0) + (now_of(p).asks ? 2 : 0) + look * 4, 0, [say, after === undefined ? '' : a.before, after ?? ''].join('\x1e'));
    begins(p);
};

heard.act = (n, ticket, read, asks, kind, x, y, a, b, on, text) => {
    if (kind === FIND) return heard.find(n, ticket, text, !!a);
    const p = pages.get(n), act = { p, ticket, read, asks: !!asks && kind !== WAIT, kind, x, y, a, b, on, text, fixed: !on && x >= 0 && kind !== WAIT && kind !== KEYS };
    if (kind === DRAG) act.to = { p, of: act, kind, read, x: a, y: b, on: text, fixed: !text };
    if (p.taken) return;
    p.on = true; p.leaves = false; p.count++;
    p.acts.push(act);
    for (const e of [act, act.to]) if (e?.fixed) safely(pins(e));
    if (p.acts.length === 1) begins(p);
};
const begins = p => {
    const a = p.acts[0];
    if (!a) {
        // The pointer stays for a moment.
        const mine = p.count;
        later(LEAVES).then(() => { if (p.count === mine && !p.acts.length) leaves(p); });
        return;
    }
    a.began = now();
    safely(limits(a));
    goes(a, starts);
};
const limits = async a => {
    for (;;) {
        if (!lives(a)) return;
        const left = a.asked && !a.allowed ? 1 : a.began + LIMIT + (a.kind === WAIT ? Math.min(Math.max(a.a, 0), 1e6) : 0) - now();
        if (left <= 0) break;
        await later(left);
    }
    if (a.pressed) finish(a, DONE); else finish(a, NOT_READY, NO_ANSWER);
};
const leaves = p => { p.ghost = null; if (!p.pick) host('marks', p.n); p.leaves = true; unguards(p); };
// One rule for all that an act could still bring: its guards stay until the page has handled the last event, or is gone.
const unguards = p => {
    if (!p.leaves || p.owed) return;
    p.leaves = false;
    for (const [f, top] of p.guarded) ask(f, 'guard', { on: false, drags: false, id: '', from: 0, top });
    p.guarded.clear();
    host('works', p.n, 0);
};
const stop = p => {
    const all = p.acts;
    p.acts = [];
    for (const a of all) { a.over = true; lets_go(a); }
    leaves(p);
};
heard.hands = (n, how) => {
    const p = pages.get(n), first = p.acts[0];
    if (how === OFF && first) { for (const a of p.acts) note(p, DID, a.ticket, a.pressed ? DONE : REFUSED); stop(p); }
    if (how !== OFF) for (const a of p.acts) a.asks = how === ASKED && a.kind !== WAIT;
    p.on = how !== OFF; p.taken = false;
    if (how === FREE && first) heard.allow(n, first.ticket, true);
};
heard.allow = (n, ticket, yes) => {
    const p = pages.get(n), a = p.acts[0];
    if (!a || a.ticket !== ticket || !a.asked || a.allowed) return;
    if (!yes) { finish(a, REFUSED); return; }
    a.allowed = true; a.began = now();
    if (a.where === now_of(p).address) goes(a, starts); else finish(a, GONE, 'the page has another address now');
};
// A click or a key of the person, before the page has it.
heard.person = n => {
    const p = pages.get(n);
    p.person = now();
    if (!p.on) { leaves(p); return; }
    stop(p);
    p.on = false; p.taken = true;
    note(p, TAKEN);
};
heard.shut = n => { const a = pages.get(n).acts[0]; if (a) a.shut = true; };
heard.unused = n => { const a = pages.get(n).acts[0]; if (a) a.unused = true; };

// The person has to say yes first. Then all of it is looked at again.
const consents = (a, r = {}) => {
    if (!a.asks || a.allowed) return;
    const s = now_of(a.p);
    a.asked = true; a.must = r.must; a.where = s.address;
    note(a.p, WANTS, a.ticket, r.secret ? 1 : 0, 0, 0, [r.as ?? '', s.site, a.frame?.up ? a.frame.site : ''].join('\x1f'));
    throw OVER;
};
// Only a number is another one since the person said yes: it is shown once more.
const numbers = (r, a) => {
    a = whole(a);
    if (!r?.digits || !a.allowed || a.anew) return;
    a.anew = true; a.asked = a.allowed = false; a.must = undefined;
    if (a.to) a.to.must = undefined;
};
// From here on it counts as done, also when the page then leads elsewhere.
const pressed = a => {
    const p = a.p;
    a.pressed = true;
    if ([CLICK, TWICE, TYPE].includes(a.kind)) p.strayed = false;
    p.changed = p.looks;
    note(p, PRESSED, a.ticket);
};

const starts = async a => {
    const p = a.p, waits = a.kind === WAIT;
    for (;;) {
        const s = now_of(p);
        if (now() - p.person < PERSON) { await sleep(a, STEP); continue; }
        if (s.still) ends(a, NOT_READY, 'the page waits for an answer to its question');
        if (waits) break;
        if (s.hidden) ends(a, NOT_READY, 'the panel is not shown');
        if ((s.gone && !s.loads) || s.hung) ends(a, NOT_READY, 'there is no page');
        if (!s.loads && s.item) break;
        if (now() - a.began > LOADS) ends(a, NOT_READY, 'the page still loads');
        await sleep(a, STEP);
    }
    // The act before this one may have let go of something, and the page has not heard it yet.
    const since = now();
    await until(a, () => !p.owed || now() - since > AT_MOST || now_of(p).still);
    if (!waits && (a.fixed || !a.on) && a.read < p.first) ends(a, GONE, 'you have not seen this page yet: look first');
    const { words } = await still(a, words_of(p, false)), s = now_of(p);
    a.before = words; a.address = s.address; a.item = s.item; a.first = p.first;
    if (waits) return looks(a);
    if (a.kind === KEYS) return presses(a);
    if (a.fixed) return uses(a);
    if (a.on) return finds(a);
    consents(a);
    return scrolls(a);
};

// Which frame has the element with this name.
const finds = async a => {
    const all = all_of(await still(a, tree(a.p)));
    let gone = false;
    for (const f of all) {
        const r = await still(a, ask(f.f, 'has', { id: a.on, from: 0 }));
        if (!r || 'why' in r) { gone ||= r?.why === GONE; continue; }
        a.frame = f;
        return uses(a);
    }
    ends(a, GONE, gone ? '' : 'no page here ever had this name: look again');
};
// Does the same stand at the place as before?
const same = async a => {
    const z = now_of(a.p).zoom, d = await at(a.p, a.x / z, a.y / z, true);
    if (!d || a.over) return false;
    if (!a.on) { a.on = d.name; a.frame = d.node; }
    return a.on === d.name || await ask_in(a.p, d.node, 'holds', { id: a.on, other: d.name, from: 0 }) === true;
};
const in_view = (p, x, y) => { const s = now_of(p); return x >= 0 && y >= 0 && x < s.w && y < s.h; };
// An act for a place means what stands there when it is asked for, not what the acts before it bring there.
const pins = async a => {
    const s = now_of(a.p);
    if (a.read < a.p.first || s.loads || s.gone || s.hidden || s.still || !in_view(a.p, a.x, a.y) || !await same(a)) return;
    a.must ??= (await plan_of(a))?.must;
};
const plan_of = async a => {
    const p = a.p, look = p.looks + 1, kind = a.of ? 'drop' : NAMES[a.kind];
    const r = await ask_in(p, a.frame, 'plan', { id: a.on, from: 0, kind, fixed: !!a.fixed, read: a.fixed ? -1 : a.read, look, must: a.must ?? null, loose: a.read > p.changed, still: !!a.still, seen: a.read });
    // What `Gone` says counts as read.
    if (r?.told) p.looks = Math.max(p.looks, look);
    numbers(r, a);
    return r;
};
// Where it is, if it still is what the agent and the person meant.
const plans = async a => {
    const p = a.p;
    if (a.fixed) {
        if (!in_view(p, a.x, a.y)) ends(a, OUTSIDE, 'this is not in the panel');
        if (!await still(a, same(a))) ends(a, GONE, a.on ? 'something else stands there now' : 'nothing stands there');
    }
    const r = await still(a, plan_of(a));
    if (!r) ends(a, NOT_READY);
    if ('why' in r) ends(a, r.why || GONE, r.say);
    if (a.fixed) { a.must ??= r.must; return { r, x: a.x, y: a.y, box: [a.x - 8, a.y - 8, 16, 16] }; }
    if (a.kind === SCROLL) return { r };
    let { x, y, box } = r;
    for (let f = a.frame; f?.up; f = f.up) {
        const o = await still(a, ask_in(p, f.up, 'around', { from: 0, k: f.k, count: f.of, x, y, still: !!a.still }));
        if (!o) ends(a, NOT_READY);
        if ('why' in o) ends(a, o.why, o.say);
        x = o.x; y = o.y;
        box = [box[0] * o.w, box[1] * o.h, box[2] * o.w, box[3] * o.h];
    }
    const z = now_of(p).zoom;
    x *= z; y *= z;
    if (!in_view(p, x, y)) ends(a, OUTSIDE, 'it is out of sight');
    return { r, x, y, box: [x + box[0] * z, y + box[1] * z, box[2] * z, box[3] * z] };
};
const uses = async a => {
    if (a.kind === DRAG) return drags(a);
    if (a.kind === SCROLL) { consents(a, (await plans(a)).r); return scrolls(a); }
    shows_hand(a.p, await plans(a));
    await sleep(a, MOVES + 0.05);
    await guards(a, a.on);
    // It may have moved meanwhile.
    const to = await plans(a);
    shows_hand(a.p, to);
    consents(a, to.r);
    if (a.kind === HOVER) pressed(a);
    mouse(a.p, MOUSE_MOVES, to.x, to.y);
    await handled(a, AT_LEAST);
    if (a.kind === HOVER || a.kind === CHOOSE) return goes_on(a);
    // The mouse may have brought something up there.
    const last = await plans(a);
    consents(a, last.r);
    if (last.r.own) return goes_on(a);
    counts(a.p);
    if (a.kind !== TYPE) pressed(a);
    const button = a.kind === RIGHT ? 3 : 1, times = a.kind === TWICE ? 2 : 1;
    for (let n = 1; n <= times; n++) { mouse(a.p, MOUSE_DOWN, last.x, last.y, button, n); mouse(a.p, MOUSE_UP, last.x, last.y, button, n); }
    await handled(a, AT_MOST, 2 * times);
    return goes_on(a);
};
const mouse = (p, kind, x, y, button = 1, clicks = 1) => host('mouse', p.n, kind, x, y, button, clicks);
// For the page it is a click: it may open one window.
const counts = p => host('counts', p.n);

// In the frame of the act and in those around it.
const guards = async (a, name) => {
    const p = a.p, all = [];
    for (let f = a.frame; f?.up; f = f.up) all.push([f.f, false]);
    all.push([await still(a, top_of(p)), true]);
    for (const [f, top] of all) if (f) p.guarded.set(f, top);
    host('works', p.n, 1);
    await still(a, Promise.all(all.map(([f, top], i) => ask(f, 'guard', { on: true, drags: a.kind === DRAG, id: i ? '' : name, from: 0, top }))));
};
// From where it was, as a hand does it.
const shows_hand = (p, { x, y, box }) => {
    const s = now_of(p), from = p.ghost ?? [s.w / 2, s.h / 2, s.w / 2, s.h / 2, 0, 0], to = [x, y, box[0] - 3, box[1] - 3, box[2] + 6, box[3] + 6], began = now(), mine = p.moving = {};
    const step = async () => {
        for (;;) {
            if (p.moving !== mine || p.leaves || !now_of(p).lives) return;
            const k = Math.min((now() - began) / MOVES, 1), e = k * (2 - k);
            p.ghost = to.map((v, i) => from[i] + (v - from[i]) * e);
            host('marks', p.n, 2, ...p.ghost.slice(2), p.ghost[0], p.ghost[1]);
            if (k === 1) return;
            await later(0.03);
        }
    };
    if (from.some((v, i) => Math.abs(v - to[i]) > 0.5) || !p.ghost) safely(step());
};
// WebKit gives a page its next event when the last one was handled, and a question behind it. One that asks the person something does not answer until then.
const answers = (p, times) => {
    const o = { heard: false };
    p.owed++;
    const all = async () => { const f = await top_now(p); for (let i = 0; i < times; i++) await ask(f, 'where'); };
    all().finally(() => { o.heard = true; p.owed--; unguards(p); });
    return o;
};
const handled = (a, most, times = 1) => { const since = now(), o = answers(a.p, times); return until(a, () => o.heard || now() - since > most || now_of(a.p).still); };

const goes_on = a => {
    if (a.kind === TYPE) return script(a, 'type', { text: a.text, add: a.a !== 0 });
    if (a.kind === CHOOSE) return script(a, 'choose', { text: a.text });
    if (a.kind === HOVER) return script(a, 'hover', {});
    return settles(a);
};
const scrolls = a => script(a, 'scroll', { right: a.a, down: a.b });
const script = async (a, does, more) => {
    const args = { id: a.on, from: 0, ...more };
    if (!a.pressed) pressed(a);
    if (a.kind === CHOOSE) counts(a.p);
    // A choice is the click of a person, also for the page: it may add a place to the history then. WebKitGTK does that only for the page itself.
    const work = a.kind === CHOOSE && !a.frame?.up ? run(a.p, 0, `return globalThis[Symbol.for('webferatu.me')]?.T.${does}(v)`, args) : ask_in(a.p, a.frame, does, args);
    // It may ask the person something, and wait for that.
    const r = await still(a, within(AT_MOST, work));
    if (r && 'why' in r) ends(a, r.why || GONE, r.say);
    return settles(a);
};

const quiet = (p, since) => { const s = now_of(p); return !s.loads && !s.goes && !s.open && now() - since > AT_LEAST && s.quiet > REST; };
// What came of it. The page gets a moment to change.
const settles = async (a, since = now()) => {
    const p = a.p, soon = () => now() - since < AT_MOST;
    for (;;) {
        const s = now_of(p);
        if (s.still || s.gone) ends(a, DONE, '', a.before);
        if (!quiet(p, since) && soon()) { await sleep(a, STEP); continue; }
        const r = p.first !== a.first ? null : await still(a, ask_in(p, a.frame, 'came'));
        if (a.shut || r?.shut) ends(a, CANNOT, STOPPED);
        if (r?.hit && [CLICK, TWICE, RIGHT].includes(a.kind)) ends(a, COVERED, r.hit);
        if (r?.nodrop) ends(a, CANNOT, 'nothing takes it there');
        if (now_of(p).still) ends(a, DONE, '', a.before);
        const { words, look } = await still(a, words_of(p, true)), then = now_of(p);
        // Another page was on its way while this one was read.
        if ((then.goes || then.loads) && soon()) continue;
        const idle = a.kind === RIGHT && r?.unused ? 'the page has no menu of its own there' : a.strong && a.unused ? 'the page shows no sign of using this key' : '';
        if (idle && !moved(a) && words === a.before) ends(a, CANNOT, idle);
        ends(a, DONE, '', then.still ? a.before : words, look);
    }
};
const looks = async a => {
    const p = a.p;
    for (;;) {
        const s = now_of(p);
        let yes = false;
        if (a.x === IS_QUIET) yes = quiet(p, a.began);
        else if (a.x === AT_ADDRESS) yes = !s.loads && !s.gone && s.address.includes(a.text);
        else if (s.still) yes = false;
        else if (a.x === HAS_TEXT) yes = (await still(a, words_of(p, false))).words.includes(a.text);
        else {
            const r = await still(a, within(ANSWERS, ask_in(p, null, 'there', { from: 0, text: a.text })));
            if (r && 'why' in r) ends(a, CANNOT, r.say);
            yes = !!r?.there;
        }
        if (yes) return settles(a, 0);
        if (now() - a.began > a.a) ends(a, TIME_UP);
        await sleep(a, LOOKS);
    }
};
