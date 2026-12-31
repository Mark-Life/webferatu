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
| `web.run(id, script)` | Runs a script. One answer comes for each ticket, as an error when the page ended before. Only a widget you closed tells nothing more |

Nothing waits for a page. Each call returns at once.

| Option | Default | |
|---|---|---|
| `network` | on | Scripts, styles, pictures, frames and requests from the web |
| `localhost` | on | Servers on this computer, under the names in [Limits](#limits) |
| `height` | `.Fit { most: 4000.0 }` | As high as its content, or `.Fixed` |
| `first` | 120 | The height until the page tells its own |
| `radius` | 0 | Round corners |
| `theme` | light | Colors, fonts and light or dark, as CSS variables with the names of shadcn/ui: `var(--primary)` |

| Event | |
|---|---|
| `Height` | The page is higher or lower now |
| `Link` | A person clicked a link. The widget stays: you open the address |
| `Message` | The page called `webferatu.send(value)`. A page can also send text that is not JSON: check it |
| `Console` | A line of the console, an error, or that texts were dropped because the page sent too many |
| `Answer` | What a script gave |
| `Stopped`, `Awake` | It crashed, hangs, could not be guarded, or this system has no engine. It answers again. See [Limits](#limits) for how soon a page that hangs is found |

Height: `100vh` in a page is 480 points, or the height you fixed. It does not follow the content, so a page with `min-height: 100vh` is 480 points high, or higher if its content is. What still follows the window, such as `dvh` or a canvas that a script makes as high as the window, gets a few changes and then stays.

Keys: a shortcut of your app such as Command and K works while a widget has the keys. Copy, cut, paste, select all and undo stay in the widget. Escape gives the keys back, Tab goes out at the end.

## Always

- No files are read. The page of a widget loads once: no script, form or server puts another one in its place. A script cannot open a link without a click or key of a person just before.
- Nothing is saved: cookies and `localStorage` live in memory until the widget is closed or loaded again.
- No camera, microphone, speech recognition, picture of the screen, downloads or new windows.
- Each widget has a process of its own. When that crashes or hangs, the app goes on.

## Limits

- Widgets move together with the text around them, also while you drag the edge of the window. For that the main thread waits in each frame that moves a widget. On an Apple M4 at 60 pictures a second half of these frames take under 4.4 ms and 99 of 100 under 14 ms, wait included: before it was 1.0 and 3.8. The page lost no picture by that. A widget that scrolls into view can come one frame late.
- While you drag the edge, a widget keeps its height and gets a new one when you let go. If you have a `View.surface` of your own in the page, or the page still scrolls when you begin, nothing is drawn until you let go: `ui` does so with each surface.
- Above 100 pictures a second there is no time for that wait. The widget and the text are still sent together, but can be shown one refresh apart. Not tried on such a screen.
- `ui` has room for one function in each frame of a window, and a widget on the screen needs it. If your app calls `blood_mac_set_post_pass` in C, call `webferatu_set_post_pass` with the same arguments instead: then both work.
- The two points about moving together rest on the inside of `ui` in Blood 0.0.28: see [DESIGN.md](DESIGN.md#moving-together). Run `tools/lag.sh` after an update of Blood.
- A widget with a scroll area of its own cannot be scrolled up and down with the wheel: that scrolls your page.
- What stands only `position: absolute` in a page does not count for its height.
- Give each widget at most one place in a frame. Widgets live in one window.
- In a frame inside the page, `100vh` and `100vw` are those of the widget, not of the frame. `height: 100%` follows the frame.
- After a click or key of a person, a page can open the share sheet of macOS, and the small "Paste" menu when it asks for the clipboard.
- A page that hangs is found within about 10 seconds if it came into view, was used, or sent something in the last half minute. A page at rest is asked once a minute, so it can take 65 seconds, or 5 after a click on it.
- `history.back()` does nothing: WebKit keeps no history for such a page.
- Tab goes out of a widget, but not from `ui` into one: click it.
- `localhost: false` covers `localhost`, all names that end in `.localhost`, `127.x.x.x`, `0.0.0.0` and `::1`. It does not cover the address that this computer has in your network or VPN, its `.local` name, a public name that leads to it, or other computers at home.
- `network: false` is for pages with mistakes, and tested against the ways we know. It is no promise against an attacker.
- All widgets stay loaded, also far from the screen. Ten small ones on an Apple M4: 109 MB in their ten processes. More than ten, or large ones: not measured.
- VoiceOver: not tried.
- A page with bad intent can fill the memory of your app for a moment, with one huge text. What the app did not read in time is limited to 4 MB for each widget.
- It uses three names of WebKit that Apple does not document: `drawsBackground`, `_webProcessIdentifier` and `_setViewportSizeForCSSViewportUnits:`. The App Store may refuse them. On a macOS without them a widget still opens: it may have a background, an endless page may go on after you close it (a console line says so), and `vh` follows the window for a few changes.

## Tests

```sh
sh tools/gate.sh                             # all that needs no person, no visible window
.deps/build/webferatu-check --window .       # mouse, wheel, dialog above: a window on the screen for 15 seconds
.deps/build/webferatu-check --demo .         # the demo, and pictures of it
.deps/build/webferatu-check --lag            # are widgets beside their place in scroll and resize: 30 seconds, macOS 14.4
sh tools/lag.sh main                         # the same for this checkout and main, 6 runs of each in turns
```

How it works: [DESIGN.md](DESIGN.md).

MIT. Work of others: [NOTICE](NOTICE).
