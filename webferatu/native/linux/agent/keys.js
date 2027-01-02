// An agent presses keys in a page. None of them goes on to the app.
const KEY_NAMES = { Enter: 0xff0d, Tab: 0xff09, Escape: 0xff1b, Backspace: 0xff08, Space: 0x20, Delete: 0xffff, ArrowUp: 0xff52, ArrowDown: 0xff54, ArrowLeft: 0xff51, ArrowRight: 0xff53, Home: 0xff50, End: 0xff57, PageUp: 0xff55, PageDown: 0xff56 };
// As GTK has them. `Command` is Control here, as in all apps of this system.
const SHIFT = 1, CONTROL = 4, ALT = 8, WITH = { Command: CONTROL, Control: CONTROL, Option: ALT, Shift: SHIFT };

// `Command+Shift+K`. What is wrong with it, or nothing.
const reads_key = a => {
    const parts = a.text.split('+'), key = a.key = parts.pop(), named = key in KEY_NAMES, letter = /^[a-z0-9=\-\][';\\,/.`]$/i.test(key);
    const wrong = parts.some((k, i) => !(k in WITH) || parts.indexOf(k) !== i), state = wrong ? 0 : parts.reduce((all, k) => all | WITH[k], 0);
    a.state = state; a.strong = !!(state & CONTROL);
    if (!wrong && (a.strong && ['c', 'x', 'v'].includes(key.toLowerCase()) || state & SHIFT && key === 'Delete')) return 'copy, cut and paste would use the clipboard of the person: use Type';
    if (!wrong && letter && parts.length && !a.strong) return 'this only writes: use Type';
    if (!wrong && (named || letter && a.strong)) return '';
    return `keys: ${Object.keys(KEY_NAMES).sort().join(', ')}, also with Command, Control, Option and Shift, as Shift+Tab. Letters, digits and signs only with Command or Control, as Command+K`;
};
// A key goes to what has the focus, so that must be no field that opens a menu with it.
const presses = async a => {
    const p = a.p, wrong = reads_key(a);
    if (wrong) ends(a, CANNOT, wrong);
    consents(a, await focus(a, !!a.asked));
    await guards(a, '');
    consents(a, await focus(a, true));
    // The person looked for words meanwhile.
    if (p.strayed) return presses(a);
    counts(p);
    pressed(a);
    const { key, state } = a, name = KEY_NAMES[key] ?? (state & SHIFT ? key.toUpperCase() : key.toLowerCase()).codePointAt(0);
    // Shift and Tab have a name of their own together.
    host('key', p.n, key === 'Tab' && state & SHIFT ? 0xfe20 : name, state);
    await handled(a, AT_MOST, 2);
    return settles(a);
};
const focus = async (a, again) => {
    const p = a.p;
    a.frame = null;
    for (let node = null; ;) {
        const r = await still(a, ask_in(p, node, 'focus', { from: 0, key: a.key === 'Space' ? ' ' : a.key, again, strayed: p.strayed, must: a.must ?? null }));
        if (!r) ends(a, NOT_READY, NO_ANSWER);
        if ('why' in r) ends(a, r.why, r.say);
        if (!('inner' in r)) { a.frame = node; numbers(r, a); return r; }
        node = child(node ?? await still(a, tree(p)), r.inner, r.count);
        if (!node) ends(a, CANNOT, 'the frame that has the focus cannot be found');
    }
};
