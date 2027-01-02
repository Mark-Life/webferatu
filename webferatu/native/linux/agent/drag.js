// An agent drags: the button goes down at one place, moves as a hand does, and comes up at another.
const TURNS = 12, RESTS = 3, TURN = 0.02;

const drags = async a => {
    // Both ends are known first: each in its turn comes here.
    if (!a.of && !a.to.fixed) return finds(a.to);
    a = whole(a);
    const p = a.p;
    shows_hand(p, (await both(a)).from);
    await sleep(a, MOVES + 0.05);
    await guards(a, a.on);
    const first = await both(a);
    shows_hand(p, first.from);
    agrees(a, first.r);
    mouse(p, MOUSE_MOVES, first.from.x, first.from.y);
    await handled(a, AT_LEAST);
    const { r, from, to } = await both(a);
    agrees(a, r);
    a.to.must = r.to;
    return takes(a, from, to);
};
const agrees = (a, r) => {
    const before = a.to.must;
    a.to.must = r.to;
    consents(a, r);
    a.to.must = before;
};
// To bring one end into view can move the other one out of it: so the first one is asked again, and stays where it is.
const both = async a => {
    await plans(a);
    const to = await plans(a.to), here = await still(a, ask_in(a.p, a.frame, 'has', { id: a.to.on, from: 0 }));
    if (!here || 'why' in here) ends(a, CANNOT, 'it cannot go from one frame to another');
    a.still = true;
    const from = await plans(a), then = to.r.during;
    a.still = false;
    a.to.during = then?.now;
    return { from, to, r: { ...from.r, as: `${from.r.as} to ${to.r.as}${then ? `, which then says ${then.say}` : ''}`, to: to.r.must } };
};
const takes = async (a, from, to) => {
    const p = a.p;
    counts(p);
    a.down = true; a.start = from;
    p.changed = p.looks;
    mouse(p, MOUSE_DOWN, from.x, from.y);
    await handled(a, AT_MOST);
    const r = await still(a, ask_in(p, a.frame, 'came'));
    if (a.shut || r?.shut) ends(a, CANNOT, STOPPED);
    if (r?.hit) ends(a, COVERED, r.hit);
    shows_hand(p, to);
    for (let i = 1; i <= TURNS + RESTS; i++) {
        stays(a);
        const k = Math.min(i / TURNS, 1);
        mouse(p, MOUSE_MOVES, from.x + (to.x - from.x) * k, from.y + (to.y - from.y) * k, 1, 0);
        await handled(a, AT_LEAST);
        await sleep(a, TURN);
    }
    // A busy page gets the last moves late. So nothing is dropped before it has them all.
    const since = now();
    await until(a, () => !p.owed || p.first !== a.first || now() - since > AT_MOST);
    stays(a);
    if (p.owed) ends(a, NOT_READY, NO_ANSWER);
    return releases(a, to);
};
// The page that had the press is gone.
const stays = a => { if (a.p.first !== a.first) ends(a, GONE, 'another page came before the drop: look again'); };
// The page may have brought something else there since the button went down.
const releases = async (a, to) => {
    const p = a.p, z = now_of(p).zoom, look = p.looks + 1;
    const r = await still(a, ask_in(p, a.frame, 'end', { from: 0, id: a.on, to: a.to.on, must: a.to.must, told: a.to.during ?? null, look, right: (to.x - a.start.x) / z, down: (to.y - a.start.y) / z }));
    stays(a);
    if (!r) ends(a, NOT_READY, NO_ANSWER);
    if (r.told) p.looks = Math.max(p.looks, look);
    if ('why' in r) ends(a.to, r.why, r.say);
    a.down = false;
    pressed(a);
    mouse(p, MOUSE_UP, to.x, to.y);
    await handled(a, AT_MOST);
    return settles(a);
};
// It ended on its way. So all goes back to where it was; the guard in the page lets no drop and no click come of it.
const lets_go = a => {
    if (!a.down) return;
    a.down = false;
    mouse(a.p, MOUSE_MOVES, a.start.x, a.start.y, 1, 0);
    mouse(a.p, MOUSE_UP, a.start.x, a.start.y);
    answers(a.p, 2);
};
