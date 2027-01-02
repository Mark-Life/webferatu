# Webferatu

HTML widgets inside a native app, for the [Blood](https://github.com/anomalyco/blood) language: a calculator, a slider, a chart, between two texts of a page drawn by `ui`. And panels: browser pages beside it, that a person and an agent use together.

![The demo: a chat with three widgets, light and dark](docs/demo.png)

## Quick start

You need Blood 0.0.28. There is no release yet: this takes the newest commit of `main`. Make a folder with two files.

`package.blood`:

```
Package {
    name: "my.app"
    version: "0.1.0"
    src: "."
    entry: "my.app.main"
    deps: [
        Dep { name: "webferatu", source: .Git { url: "https://github.com/Mark-Life/webferatu", branch: "main", path: "webferatu" }, allow_ffi: true }
        Dep { name: "ui", source: .Blood, allow_ffi: true, allow_callbacks: ["blood_ui_live_relayout_cb"] }
        Dep { name: "ui.app", source: .Blood, allow_ffi: true }
    ]
}
```

`main.blood`, the same as [example/main.blood](example/main.blood):

```blood
namespace my.app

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
        let s = State { widget: web.open(html, webferatu.Options { theme: webferatu.Theme.dark() }) }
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
blood pkg lock
blood build my.app.main -o example-app && ./example-app
```

The window of `ui` is dark if you do not say else, and a widget is light. So give it the theme of your app: `Theme.dark()`, `Theme.light()`, or `Theme.of(dark, colors)` with your own `ui.Theme`. On Linux `ui` needs some packages before it can open a window: see [Linux](docs/linux.md#what-the-computer-needs).

## What you can do

| You want | Example, without a model and without a key | All about it |
|---|---|---|
| A widget of your model in the chat, that talks to your app | [examples/stream](examples/stream/main.blood) | [Widgets](docs/widgets.md) |
| A picture of it for the model, before the person sees it | [examples/preview](examples/preview/main.blood) | [Pictures](docs/pictures.md), also as a command |
| A browser page beside the chat: your app on `localhost`, or any site | [chat/browser.blood](chat/browser.blood), in the demo | [Panels](docs/panels.md) |
| The person points at something in it, the agent does a step after a yes | [examples/beside](examples/beside/main.blood) | [An agent in a panel](docs/agent.md) |
| A model that knows how to write a widget | | [Text for your prompt](docs/prompt.md) |

These are for a clone of this repository:

```sh
git clone https://github.com/Mark-Life/webferatu && cd webferatu
blood build webferatu.stream.main -o stream-app && ./stream-app
blood build webferatu.preview.main -o preview-app && ./preview-app
blood build webferatu.beside.main -o beside-app && ./beside-app              # or: ./beside-app localhost:3000
blood build webferatu.demo.main -o demo-app && ./demo-app localhost:3000     # all of it in one chat
```

## State

Early. It works with the stock `ui` of Blood 0.0.28.

| | macOS, Apple silicon | [Windows 11](docs/windows.md) | [Linux](docs/linux.md) |
|---|---|---|---|
| Widgets | yes | yes | yes |
| Pictures, also as a command | yes | yes | yes, also without a screen |
| The text that a person selected, as an event | yes | not yet | not yet |
| Panels | yes | [yes](docs/windows.md#panels) | not yet |
| An agent in a panel: `see`, `pick`, `act`, and `find` | yes | not yet | not yet |

What is not there yet does not break your app. On Linux a panel answers `Stopped { why: .NotSupported }`. On Windows a panel shows the page, but pointing finds nothing and an act says `Cannot`.

## Limits that matter most

- A widget cannot be scrolled up and down with the wheel: that scrolls your page. It is as high as its content.
- A widget far from the screen may end and begin again later. What its page does not [save](docs/widgets.md#many-widgets) is lost, but a page that a person used stays.
- Nothing from a page is sure: messages, selected text and what an agent reads can hold anything. Check it, and ask the person before an agent acts.
- `network: false` is for pages with mistakes. It is no promise against an attacker.
- A panel does not know the sign-ins of Safari. A person signs in once more.
- On macOS it uses names of WebKit that Apple does not document. The App Store may refuse them.

All of them: [widgets](docs/widgets.md#limits), [pictures](docs/pictures.md#limits), [panels](docs/panels.md#limits), [agent](docs/agent.md#limits), [Windows](docs/windows.md#limits), [Linux](docs/linux.md#limits).

## More

How it works: [DESIGN.md](DESIGN.md). How to test it: [docs/tests.md](docs/tests.md).

MIT. Work of others: [NOTICE](NOTICE).
