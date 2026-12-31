# Webferatu

HTML widgets inside a native app, for the [Blood](https://github.com/anomalyco/blood) language: a calculator, a slider, a chart, between two texts of a page drawn by `ui`.

![The demo: a chat with three widgets, light and dark](docs/demo.png)

## State

Early. macOS on Apple silicon only, with the stock `ui` of Blood 0.0.28. On Linux and Windows it compiles, and each widget says `NotSupported`.

## Quick start

Add the package to yours:

```
Dep { name: "webferatu", source: .Path { path: "../webferatu" }, allow_ffi: true }
```

This is all of [example/main.blood](example/main.blood):

```blood
namespace webferatu.example

@derive(Copy)
enum Msg { Again }

@derive(Copy)
struct State { widget: webferatu.Id, presses: u64 = 0 }

fn draw(s: State, web: webferatu.Widgets, mut v: ui.View<Msg>) {
    v.scroll("page", ui.Box { w: .Fill, h: .Fill, gap: 12.0, pad: ui.Insets.all(40.0) }) { mut v =>
        v.text("above", "Blood text above the widget", ui.StyleId.none())
        web.draw(mut v, "widget", s.widget)
        v.text("below", "Pressed ${s.presses} times", ui.StyleId.none())
        if web.stopped(s.widget) is .Some(_) { v.button("again", "Load it again", .Again) }
    }
}

pub fn main() -> u8 {
    provide { std.sys.Host, ui.WindowHost, webferatu.System } {
        let web = webferatu.Widgets.new()
        let html = "<button onclick='webferatu.send(1)'>Press me</button> <a href='https://example.com'>A link</a>"
        let s = State { widget: web.open(html, webferatu.Options {}) }
        let r = ui.app.Runner.open<ui.app.Main, Msg>()
        defer r.close()
        while web.next(mut r, ui.app.MAIN, mut s,
            { _, mut sh => sh.window(ui.app.MAIN, "Webferatu", 640.0, 480.0) },
            { _, s, web, mut v => draw(s, web, mut v) },
            { mut s, mut web, move _msg, mut _cmds => web.reload(s.widget) }) {
            for e in move web.events() {
                match e.what {
                    .Message { .. } => { s.presses += 1; r.invalidate(ui.app.MAIN) }
                    .Link { address } => std.sys.Stdio.eprintln("open $address")
                    _ => ()
                }
            }
        }
        0
    }
}
```

```sh
blood build webferatu.example.main -o example-app && ./example-app
blood build webferatu.demo.main -o demo-app && ./demo-app
```

## What it does

| You call | It does |
|---|---|
| `web.open(html, options)` | Loads HTML in a web view of its own. Gives an `Id` |
| `web.draw(mut v, key, id)` | Keeps the place of the widget in your page. As wide as what is around it, as high as its content |
| `web.next(...)` | Your loop: in place of `Runner.next` |
| `web.events()` | What happened since the last call |
| `web.close(id)`, `web.reload(id)` | Ends it, starts it again |
| `web.resize`, `web.restyle`, `web.restyle_all` | Another height, other colors, without a new load |
| `web.tell(id, json)` | Calls the function the page has set as `webferatu.onmessage` |
| `web.run(id, script)` | Runs a script. The answer is an event with the same ticket |

Nothing waits for a page. Each call returns at once.

| Option | Default | |
|---|---|---|
| `network` | on | Scripts, styles, pictures, frames and requests from the web |
| `localhost` | on | Servers on this computer |
| `height` | `.Fit { most: 4000.0 }` | As high as its content, or `.Fixed` |
| `first` | 120 | The height until the page tells its own |
| `radius` | 0 | Round corners |
| `theme` | light | Colors, fonts and light or dark, as CSS variables with the names of shadcn/ui: `var(--primary)` |

| Event | |
|---|---|
| `Height` | The page is higher or lower now |
| `Link` | A person clicked a link. The widget stays: you open the address |
| `Message` | The page called `webferatu.send(value)` |
| `Console` | A line of the console, or an error |
| `Answer` | What a script gave |
| `Stopped`, `Awake` | It crashed, hangs, could not be guarded, or this system has no engine. It answers again |

Keys: a shortcut of your app such as Command and K works while a widget has the keys. Copy, cut, paste, select all and undo stay in the widget. Escape gives the keys back, Tab goes out at the end.

## Always

- No files are read. A widget never goes to another page. A script cannot open a link without a click or key of a person just before.
- Nothing is saved: cookies and `localStorage` live in memory until the widget is closed or loaded again.
- No camera, microphone, downloads or new windows.
- Each widget has a process of its own. When that crashes or hangs, the app goes on.

## Limits

- While you scroll, a widget can be one frame beside the text around it.
- While you drag the edge of the window, widgets stand in the wrong place until you let go. This and the one above need a change in `ui`.
- A widget with a scroll area of its own cannot be scrolled up and down with the wheel: that scrolls your page.
- What stands only `position: absolute` in a page does not count for its height.
- Give each widget at most one place in a frame. Widgets live in one window.
- Tab goes out of a widget, but not from `ui` into one: click it.
- `localhost: false` knows the names and numbers of this computer. A name of the public web that leads to it is not seen, nor are other computers at home.
- `network: false` is for pages with mistakes, and tested against the ways we know. It is no promise against an attacker.
- Many widgets at once: not measured. All stay loaded, also far from the screen.
- VoiceOver and screens with 120 pictures a second: not tried.
- It uses two names of WebKit that Apple does not document: `drawsBackground` and `_webProcessIdentifier`. The App Store may refuse them.

## Tests

```sh
sh tools/gate.sh                             # all that needs no person, no visible window
.deps/build/webferatu-check --window .       # mouse, wheel, dialog above: a window on the screen for 10 seconds
.deps/build/webferatu-check --demo .         # the demo, and pictures of it
```

How it works: [DESIGN.md](DESIGN.md).

MIT. Work of others: [NOTICE](NOTICE).
