// In each frame of a panel, in our own world, from its first moment on. WebKitGTK gives a question only to the page itself, never to a frame, and counts it as a click.
// So each frame asks us: `webferatuAsks` answers when there is something to do. `T`: what can be done, see reach.c.
T => {
    const { webferatuAsks: asks, webferatuSays: says } = webkit.messageHandlers, OURS = 'webferatu:which';
    const me = [...crypto.getRandomValues(new Uint32Array(4))].map(n => n.toString(36)).join('-');
    let seen = '', turn = 0;
    globalThis[Symbol.for('webferatu.me')]?.end();
    globalThis[Symbol.for('webferatu.me')] = { me, T, end: () => turn++ };

    // The way to this frame: its number among those of the page around it, and how many these are.
    const way = () => {
        const all = [];
        for (let f = self; f !== top; f = f.parent) {
            let k = 0;
            while (k < f.parent.length && f.parent[k] !== f) k++;
            all.unshift([k, f.parent.length]);
        }
        return all;
    };
    T.where = async () => ({ way: way(), seen, address: location.href.slice(0, 2000), site: origin === 'null' ? '' : origin });
    // Windows that a page opened share these doors. Only the frames of this one get the mark, and the page does not hear of it.
    T.mark = async ({ mark }) => {
        const all = w => { for (let k = 0; k < w.length; k++) { w[k].postMessage([OURS, mark], '*'); all(w[k]); } };
        all(self);
        seen = mark;
        const line = new MessageChannel;
        await new Promise(then => { line.port1.onmessage = then; line.port2.postMessage(0); });
    };
    addEventListener('message', e => {
        if (!Array.isArray(e.data) || e.data[0] !== OURS) return;
        e.stopImmediatePropagation();
        seen = e.data[1];
    }, true);

    const does = async ({ n, does, with: args }) => {
        let r = null;
        try { r = await T[does](args); } catch {}
        says.postMessage(`${me} ${n} ${JSON.stringify(r ?? null)}`);
    };
    const run = async () => {
        const mine = ++turn;
        while (mine === turn) {
            const task = await asks.postMessage(me + (self === top ? ' top' : '')).catch(() => '');
            if (!task || mine !== turn) return;
            does(JSON.parse(task));
        }
    };
    addEventListener('pagehide', e => { if (!e.isTrusted) return; turn++; says.postMessage(me); });
    addEventListener('pageshow', e => { if (e.isTrusted && e.persisted) run(); });
    run();
}
