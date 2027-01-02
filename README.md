# Webferatu

HTML widgets inside a native app, for the [Blood](https://github.com/anomalyco/blood) language: a calculator, a slider, a chart, between two texts of a page drawn by `ui`. And [panels](#panels): browser pages beside it.

![The demo: a chat with three widgets, light and dark](docs/demo.png)

## State

Early. With the stock `ui` of Blood 0.0.28: all of it on macOS with Apple silicon, widgets, their pictures and panels on [Windows](docs/windows.md) and [Linux](docs/linux.md) too. But on Windows no agent can act in a panel yet, and on Linux none can look at one either.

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
blood build webferatu.demo.main -o demo-app && ./demo-app localhost:3000   # the page beside the chat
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
| `web.keep_loaded(n)` | How many pages may run at once, 10 if you do not call it. See [Many widgets](#many-widgets) |
| `web.unselect(id)` | Takes the selection of text in it away |
| `web.picture(html, options, shot)` | Takes a [picture](#pictures) of HTML that is not on the screen |
| `web.picture_of(id)` | Takes one of an open widget as it is now |
| `web.run(id, script)` | Runs a script. It is no click of a person, and a message of `web.tell` is none either. So the page cannot copy with it, start sound, start a video in a widget, or open a file choice (before macOS 13.3 it can), and in a panel `.Back` passes over places it adds. For these let the person click in the page. One answer comes for each ticket, as an error when the page ended before. Only a widget you closed tells nothing more |

Nothing waits for a page. Each call returns at once.

| Option | Default | |
|---|---|---|
| `network` | on | Scripts, styles, pictures, frames and requests from the web |
| `localhost` | on | Servers on this computer, under the names in [Limits](#limits) |
| `height` | `.Fit { most: 4000.0 }` | As high as its content, or `.Fixed` |
| `first` | 120 | The height until the page tells its own. In an old chat give the last `points` of its `Height`: then no text moves when it loads |
| `radius` | 0 | Round corners |
| `saved` | none | What `Saved` brought for this widget before: its page finds it in `webferatu.saved` |
| `theme` | light | Colors, fonts and light or dark, as CSS variables with the names of shadcn/ui: `var(--primary)` |

| Event | |
|---|---|
| `Height` | The page is higher or lower now |
| `Link` | A person clicked a link. The widget stays: you open the address |
| `Message` | The page called `webferatu.send(value)`. A page can also send text that is not JSON: check it |
| `Console` | A line of the console, an error, or that texts were dropped because the page sent too many |
| `Answer` | What a script gave |
| `Stopped`, `Awake` | It crashed, hangs, could not be guarded, or this system has no engine. It answers again. See [Limits](#limits) for how soon a page that hangs is found |
| `Picture` | A [picture](#pictures) that you asked for |
| `Dropped` | Its page has ended, as it is far from the screen. See [Many widgets](#many-widgets) |
| `Saved` | The page called `webferatu.save(value)`: store the JSON with your chat if you like |
| `Selected` | macOS only. The text that a person selected in it, and the box around it, from the top left of the widget. An empty text: it is gone |

Height: `100vh` in a page is 480 points, or the height you fixed. It does not follow the content, so a page with `min-height: 100vh` is 480 points high, or higher if its content is. What still follows the window, such as `dvh` or a canvas that a script makes as high as the window, gets a few changes and then stays.

Keys: a shortcut of your app such as Command and K works while a widget has the keys. Copy, cut, paste, select all and undo stay in the widget. Escape gives the keys back, Tab goes out at the end.

## Many widgets

Each page is a process of its own with about 20 MB. So only those near the screen run: a page begins when its widget is less than 1.5 windows away, and a chat with 30 widgets starts 8 pages, not 30. When more than 10 run, those that were near the screen longest ago end. Those near the screen all stay, so a high window runs more. It counts as at most 700 points high for these distances: in one of 1300 points 16 of 30 widgets run, not 25.

```
      far                     near                 on the screen
 height and picture ──> page begins under it ──> drawn: picture goes
       ^                                                 |
       └────── more than 10 pages, and 2.5 windows away ─┘
```

What has ended keeps its height and its last picture, so no text moves. The picture goes when the page under it is there, at rest and not asking the web: after 1.2 seconds, at the latest after 3. What a page changes by itself in that time is seen only then. A widget that had no page yet is a quiet gray place, as high as `first` and with your `radius`, until its page is there.

**Old chats: store the height.** Without it each widget is 120 points high until its page loads, and then the text below it moves. Two lines prevent that:

```blood
if e.what is .Height { points, .. } { row.high = points }      // from `web.events()`: store it with the message
row.id = web.open(row.html, webferatu.Options { first: row.high })      // when the chat is opened again
```

**Nothing that a person did is lost in silence.** A page that got a click, a key, a scroll sideways, a `tell` or a `run` does not end. Such a use also keeps a page that is just about to end. If you want it to end too, let the page hand over its state:

```js
let n = webferatu.saved?.n ?? 0          // what the page before it saved
button.onclick = () => { n++; webferatu.save({ n }) }
```

A page that has called `save` can end at any time, and the next one finds the last value. Save all that matters: what it does not save is lost. When the last `save` failed, for a value over 1 MB or one that is no JSON, the page does not end, and a console line says why. You hear each value as `Saved`. With `Options.saved` you give it back after your app was closed.

| While its page is ended | |
|---|---|
| `tell` | Waits, and arrives when the page is there again |
| `run` | The page begins at once, wherever it stands. It stays from then on, unless it saves |
| `picture_of` | Gives the last picture. If there is none, the page begins for it |
| `restyle` | The next page has the new colors. The old picture goes away |
| Another width | The picture stays as it was. The next page has the new width, and tells its height |
| `resize`, `height`, `close` | As always |

**A clock starts again.** What a page does without a person is not kept: a clock or a game that runs by itself begins at its start when it comes back, and a page that sends a message when it loads sends it again. `Dropped` tells you of it. If it matters, let the page `save`. A click and keys on the last picture wait for the page and reach it in their order. When it needs more than 5 seconds, or more than 200 of them came, it gets none. The right button does nothing until the page is there. A library from the web is loaded again each time, so a widget that comes back without the web stays without it.

Measured with 30 widgets in one chat (sliders with SVG, Chart.js, D3, three.js, and a canvas that always moves) with `tools/many.sh` on an Apple M4, macOS 27.0.1, 60 pictures a second, in a window 700 points high. 3 runs each:

| | All pages run, as before | Now |
|---|---|---|
| The widgets in the window are there | after 1.02 to 1.08 s | after 0.40 to 0.44 s |
| Pages, when opened and after the scroll | 30 and 30 | 8 and 10 to 11 |
| Memory, app and pages, when opened | 702 to 709 MB | 297 to 302 MB |
| After a scroll through all | 692 to 698 MB | 349 to 376 MB |
| At rest, of one processor, when opened | 25 % | 19 % |
| First way down, 1800 points a second: steps missed | 0 of 210 | 0 of 210 |
| - work of the main thread for a frame, half / 99 of 100 under | 1.0 / 2.3 ms | 0.5 / 2.6 ms |
| - pictures in which a widget is still empty, or beside its place | 0 | 0 |
| Way back up: steps missed, widgets beside their place | 0 | 0 |
| - work of the main thread for a frame, half / 99 of 100 under | 1.3 / 2.3 ms | 1.4 / 2.4 ms |
| Hard throws: widgets beside their place | 0 | 0 |
| - pictures in which a widget is still empty | 0.3 % | 0.3 % |
| - work of the main thread for a frame, half / 99 of 100 under | 1.3 / 2.5 ms | 1.1 / 3.2 ms |

All pages come from one pool of WebKit. With a pool for each, macOS would read the list of all fonts for each page: about 20 ms of the main thread, more than a frame has. So that is done once, and a page costs about 2 ms. Each page still has a process, a store and a way to the web of its own: the part `apart` of the check looks at that.

## Panels

A panel is a browser page beside your own: your app on `localhost`, or any site. It goes where links lead, and a person stays signed in.

![The demo with a panel beside the chat, light and dark](docs/panel.png)

```blood
let id = web.browse("localhost:3000", webferatu.Panel {})
// in `draw`: fills the place around it
web.fill(mut v, "page", id)
// in `update`
web.go(id, .To { address: s.typed.clone() })       // or .Back, .Forward, .Reload, .Stop
// in your events
.Page => { s.typed = web.page(id).address; r.invalidate(ui.app.MAIN) }
```

Your app draws the address bar, tabs and errors: [chat/browser.blood](chat/browser.blood) has them, to copy.

| You call | It does |
|---|---|
| `web.browse(address, panel)` | Loads a page. Gives an `Id`. `localhost:3000` and `example.com` are made whole: `http` for this computer, else `https` |
| `web.fill(mut v, key, id)` | Shows it, as large as the place around it. A panel that you do not draw goes on running |
| `web.go(id, how)` | `.To`, `.Back`, `.Forward`, `.Reload`, `.Stop`. `Reload` after an error tries the address that failed. It sends a form again without a question |
| `web.page(id)` | `address`: of the page that is there, or the one you asked for. `title`, `loading`, `back`, `forward`, and `trouble`: why there is no page |
| `web.see(id)` | What an agent needs to know of the page: see below. Gives a ticket |
| `web.pick(id, true)`, `web.picking(id)` | The person points at something in the page: see below |
| `web.reply(question, answer)`, `web.stop_file(question)` | Answers what the page asks, and stops a download: see below |
| `web.act(id, act)`, `web.allow(ticket, yes)`, `web.hands(id, how)` | An agent uses the page: see below |
| `web.find(id, text, .Next)` | The person looks for words: marks the next place, or the one before with `.Previous`, also in frames. An empty text takes the mark away. Gives a ticket: `Found { ticket, found }` says if there is one. How many there are, and which one this is, macOS does not tell |
| `web.zoom(id, 1.25)` | 0.25 to 5 |
| `web.forget("panels")` | Takes all that sites stored under this name off the disk. Its folder goes too, but for an empty one when a panel or a service worker still uses it |
| `run`, `close`, `reload`, `stopped`, `events` | As for a widget. `tell`, `resize`, `restyle`, `unselect` and the pictures do nothing for a panel |

| Field of `Panel` | Default | |
|---|---|---|
| `store` | `.Named { name: "panels" }` | Cookies, sign-ins and `localStorage`, on disk, for all panels of your app with this name. Needs macOS 14, Windows or Linux. Programs without a bundle share it when their files have the same name: give each its own, as `.Named { name: "com.example.shop" }`. `.Memory`: gone when the panel is closed |
| `zoom`, `radius` | 1, 0 | |
| `hands` | `.Free` | May an agent act in it: `.Free`, `.Asks`, `.Off` |
| `browser` | that of Safari, on Windows of Edge, on Linux of WebKitGTK | The name that sites see after `AppleWebKit/... `. Some refuse one they do not know |

| `trouble` | |
|---|---|
| `NoServer` | Nobody answers there: on `localhost` your server does not run |
| `NoName`, `Offline`, `TimeUp` | No computer has this name. No connection. The server took too long |
| `BadCertificate` | The server cannot prove who it is |
| `NotSecure` | macOS lets your app load only `https`: see below |
| `BadAddress`, `NoPage` | No address of a page. A file, not a page |
| `Halted`, `Other` | Stopped before there was a page. Something else, in the words of macOS |

With a `trouble`, or when it has `stopped`, the page is hidden, so your text about it can stand in its place. It cannot come back by itself. Before macOS 27, WebKit shows an empty page without a `trouble` for a port that browsers refuse, such as 9.

Three limits. Before macOS 15 a service worker that stores a crypto key still makes WebKit write into the login keychain: it asks nobody there. "Open Link in New Window" does nothing when its menu was open for more than 5 seconds. `loading` can stay true after a page went to an address like `vscode:`.

| Event | |
|---|---|
| `Page` | Something in `web.page(id)` is new |
| `Opened { by }` | A click in the panel `by` opened a window. This event has the id of a new panel: draw it, or close it |
| `Closed` | The page closed itself, as a sign-in does when it is done. Its id is gone |
| `Link` | A click on an address that is not of the web, such as `mailto:` |
| `Console` | The console of the page and its errors, also of its frames. And what was refused: a window or a `mailto:` without a click, a file that is not there |
| `Asks { question, by, ask }`, `Settled { question }` | The page asks, and needs no answer any more: see below |
| `File { question, load }` | How a download goes |
| `Saw { ticket, sight }`, `Picked { found }` | The answers to `see` and `pick` |
| `Did { ticket, did }`, `Wants { ticket, act, on, site, frame }`, `Taken` | What came of an act, an act that waits for your yes, the person uses the page: see below |
| `Answer`, `Stopped`, `Awake` | As for a widget |

**Keys.** The page gets each key first. A shortcut with Command that it does not use goes to your app, and Escape that it does not use gives the keys back. So Command and K of your app works, unless the page has one of its own.

**An app in a bundle** can load `http://localhost` only with these lines in its `Info.plist`. A program without a bundle needs nothing:

```xml
<key>NSAppTransportSecurity</key><dict><key>NSAllowsArbitraryLoadsInWebContent</key><true/></dict>
```

### See and point

![A person points at a button of the page beside the chat, and the chat shows what an agent gets](docs/point.png)

`web.see(id)` waits until the page is at rest, at most 3 seconds, or 10 while it loads. Then `Saw` brings a picture of what the panel shows (`png`), the page in words (`text`), and `console`, `errors` and `missing` since the page began:

```
heading 1 "New this week"
button "Add to basket" e3
textbox "Mail" e4 = "a@b.c"
password "Word" e5 filled
combobox "Size" e7 = "Small" of "Small", "Large"
frame "Other site" http://localhost:4000/inner
  link "Go there" e6
```

Each thing that a person can use has a name. It keeps that as long as it is there, and no other element ever gets it. `text` ends after about 30000 letters: `cut` says so. `silent` says that the page did not answer, so an empty text does not mean an empty page.

After `web.pick(id, true)` a frame follows the mouse, also in frames of other sites and in open shadow roots. A click picks, Escape or `pick(id, false)` ends it, and one `Picked` comes. The page hears nothing of the mouse and the keys, and nothing is put into it. When the page has moved under a mouse that stood still, the first click only shows what is there now. `found` is `None` when nothing was picked, else:

| | |
|---|---|
| `name`, `selector` | The name as in `text`, and a selector for CSS. ` >>> ` stands before the inside of a shadow root |
| `text`, `html` | The words a person reads there, and its first tag |
| `x`, `y`, `w`, `h` | In points from the top left of the panel, for a comment box of yours |
| `png` | A picture of it |
| `frame` | The address of the frame it is in, or empty |
| `source` | `component`, `file`, `line`, `column`, with React in a build for development. For React 19 the file comes from the source map, as Vite or esbuild gives it, and never in `node_modules`. Else `None`: nothing is guessed. With React the page can notice this: its own functions are used, and its source map is loaded again |

[chat/point.blood](chat/point.blood) has the comment field and the text for an agent, to copy.

All of this is what the page says of itself. A page can show one thing and say another, or hold a text that tells your agent what to do.

- A password is never given, only that the field is filled. What a page keeps elsewhere, such as in its console, is not hidden.
- Not seen: a closed shadow root, what is drawn in a canvas, and the inside of a frame in a shadow root. There you get the element around it. In a frame that CSS has turned you get the frame itself.
- ` unseen` stands after words that nobody sees: outside of the page, with size 0, or in a box cut to nothing. White on white, or words below something else, are not marked. What is fully clear or hidden is left out, but fields stay, as many pages draw their own over them.
- `clickable` stands for things that are no button but have the hand as mouse pointer, a `tabindex` or an `onclick`. Not yet: tools for developers.

### Questions and files

![Four dialogs of the demo: a question of a page, a sign-in, a certificate, a file](docs/ask.png)

A page never opens a window of macOS. It asks your app, and your app shows a dialog of its own or answers by itself:

```blood
.Asks { question, by, ask } => s.asked = .Some((question, by, ask))       // `by`: who asks, such as `https://a.b`, or `a frame in https://a.b`
// when the person has pressed a button
web.reply(question, .Yes)
```

| `ask` | Answer | |
|---|---|---|
| `Alert { text }` | any | The page waits until then |
| `Confirm { text }` | `Yes` | |
| `Prompt { text, given }` | `Text { text }` | `Yes` gives the text that is `given` |
| `Leave` | `Yes` | Something in the page is not saved. `No`: it stays. `close` does not ask |
| `Files { many, folders }` | `Paths { paths }` | A field for files. The page can read these and no others |
| `Save { name, address, size }` | `Paths { paths }` | A download: one whole path, where no file is yet. Nothing is ever written over. `name` is a wish of the server |
| `SignIn { realm, again, open }` | `Login { name, password }` | A server wants it. Kept until your app ends, not in the keychain. `open`: not encrypted |
| `Certificate { why }` | `Yes` | The server cannot prove who it is. `Yes` counts for this certificate, host and store until your app ends |
| `Capture { camera, microphone }`, `Place` | `Yes` | Then macOS asks the person too, once. Without the text for it in your `Info.plist` it stays a no, and a console line says so |

Everything else is a no: `No` itself, an answer that does not fit, and no answer. Each question gets one answer, and only your first one counts. `Settled` comes when it ended without you: after 5 minutes, or when the page or the panel is gone. Take your dialog away then. At most 8 questions wait at a time in one panel.

**A page that asks without end.** Answer `NoMore`: that is a no, also to all that this page asks from then on, and it can begin no download. It may ask again after a `go`, or when a click of the person follows a link.

**Downloads.** After a path comes `File` with `Loading { done, of }`, and once at the end `Done { path }`, `Failed { why }` or `Stopped`. Until it is whole it has a hidden name in the same folder, `.webferatu-` and a number, so your app needs the right to write in that folder. What is half done is removed, but when your app ends at that moment it stays there under the hidden name. Of a name that the server wishes, signs that cannot be seen are taken out, as they can hide what kind a file is. A file from the web gets the mark that lets macOS warn before it is opened. A download ends with its panel.

[chat/ask.blood](chat/ask.blood) has a dialog for each, to copy. The fields of `ui` have no kind for passwords, so this demo shows what is typed.

Limits:

- `run` and `see` wait while an `Alert`, `Confirm`, `Prompt` or `Leave` has no answer. A page that waits so is not told as `Hung`.
- `by` is empty for a page without a site, such as `data:`.
- After `forget`, a panel that is still open keeps the certificates that it got a yes for, until you close it.
- You do not hear which types of files a field wants. A download cannot go on where it was stopped.
- After a no to a sign-in or a certificate you are not asked for it again until the next `go` or click on a link.
- Cookies of another site in a frame stay off, without a question.
- Tried here: the question and the no for the camera, the microphone and the place. Not a real camera or place after a yes.

### An agent acts

![An agent has used a page: its pointer stands at the last of three steps, and the chat shows what came of each](docs/act.png)

```blood
let ticket = web.act(id, .Click { on: .Name { name: "e3" } })       // a name from `text`
// later, one for each act
.Did { ticket, did } => ...       // .Done { change } or .Not { why }
```

| `Act` | |
|---|---|
| `Click`, `DoubleClick`, `RightClick`, `Hover` `{ on }` | `on`: `.Name { name }`, brought into view first, or `.At { x, y }` in points of the panel. `RightClick` is for a page with a menu of its own: that of macOS does not open |
| `Drag { on, to }` | With the left button. Both ends must fit into the panel at once, and be in the same frame. Just before the button comes up, the end must still be there and say the same. One that says something else during the drag, as "Release to drop", gives `Gone` with these words: now you have read them, and the next drag goes through if it says just that again. A drag that stops on its way goes back to where it began, and nothing is clicked or dropped, but by a page that drops at the last place it knew. What the page did on the way may stay: so the answer is `Done`, and you look again |
| `Type { on, text, add }` | Instead of what is there, or with `add` behind it. A day as `2027-01-31`, a color as `#ff0000` |
| `Key { key }` | `Enter`, `Tab`, `Escape`, `Backspace`, `ArrowDown` and the like, for what has the focus in the page. As in Safari, `Home` and `End` scroll and leave the cursor in a field where it is. Also with `Command`, `Control`, `Option` and `Shift`: `Shift+Tab`, `Command+K`. Only the page gets them, never the menu bar of your app or macOS |
| `Choose { on, option }` | In a `<select>`. Its menu does not open: it would stop your app |
| `Scroll { on, right, down }` | The page, or the list around an element |
| `Wait { until, seconds }` | `.Text`, `.Element { selector }`, `.Address { part }` or `.Quiet` |

Acts go one after the other. For the page they are those of a person. Each has its answer at most 20 seconds after its turn came, but for the time of a `Wait` and of your question to the person. `change` tells what is new right after: `moved` (another page or address), `asks` (it asks something), and the lines of `text` that came (`more`) and went (`less`).

**An act is for what you read before you asked for it,** also when it waits behind others: if the element says something else by then, or the words around it in its row, list item or card do, or a link leads elsewhere, the answer is `Gone`. So "Delete" in the row of Ann never deletes Bob. Only numbers may change by themselves, as in a clock or "Pay (59)": the act goes through if the agent did nothing else since its look, and no other element said just this then. A list in which only numbers tell the rows apart can still mislead it when the page loads other rows: use `.Asks` there. A place, a key or a scroll of the page needs a `see` of this page first, or a `Done` that showed it. What stands at a place counts from the moment you ask, not from your last picture: a name is safer.

| `why` | |
|---|---|
| `Gone { say }` | No such element any more, or another page. Or it, or its row, says something else since you read it: `say` has the new words, as `"Delete" in "Bob"`, and now you have seen them |
| `Covered { by }`, `Outside { say }` | Something lies on it, came up under the mouse, or is a button that fills it. It cannot be brought into view |
| `NotReady { say }` | No page, not drawn, still loading, it waits for the answer to its question, or it did not answer |
| `Cannot { say }` | Not with this element: it is off, it is no field, the option is not there, the page did not take the text, or there is no more to scroll. Also a click or a key that would open a menu or a window of macOS: that is stopped or closed at once, but the page may have had the click |
| `TimeUp`, `Taken`, `Refused` | A `Wait` was too long. The person has the page. Your app said no |

**The person stays in charge.** A second pointer and a frame show each act. The mouse and the keys stay with the person, who can go on typing in your app. From the first act on, a click or a key of the person in the page stops the agent: `Taken` comes, and all acts get `Taken` until you call `web.hands(id, .Free)`. An act that the page already had says `Done`, with an empty `change`: look again. A drag is `Done` only once the button came up at its end. One that ended before says `Taken`, `Refused`, `Gone` or `NotReady`: look before you try again. Call `web.hands(id, .Off)` when the agent is done. It is also a no to all that waits.

With `.Asks` each act but `Wait` comes as `Wants` when its turn comes, and waits for `web.allow(ticket, yes)`. Show the person `act` (for a password without the text), `on` (the element and its row, as `button "Delete" in "Ann"`, or for a key what has the focus), `site` and `frame` (`https://a.b`, of the page and of the frame in it). The yes counts for this element with these words, at this address. Else the act gets `Gone`. If only a number has changed, `Wants` comes once more, then a yes is a yes.

What a click or a choice of the agent causes, such as a question, a download or a new window, comes to your app as after a click of the person. [chat/drive.blood](chat/drive.blood) has three fixed steps without a model, to copy: the button "Agent" in the demo.

Limits:

- While the person has the keys, a page that an agent uses gets `focusin` and `focusout`, but no `focus` and `blur`, and `document.hasFocus()` is false.
- In a field with a `<datalist>`, for a day or a color, the value is set without a click, as its list or window must not open. There `isTrusted` is false. A page that puts its own text into a part that can be edited (`contenteditable`), or puts a field back a moment later: `Done`. See `change`. On a page that is busy for more than 3 seconds, `Type` and `Choose` can say `Done` before the page has done it.
- `Cannot` for a key with Command when the page shows no sign of using it, for copy, cut and paste (they would use the clipboard of the person), and for letters with only Shift or Option: use `Type`. For what the browser itself drags (links, pictures, `draggable`) the page gets `dragstart` from macOS and the rest from here, so `isTrusted` is false there. But a page itself can write to the clipboard of the person, as after any click, key or choice. After the person has searched with `web.find`, a `Key` gets `Gone` until the agent has clicked: it would go to the words that were found. A frame that CSS has turned, and what is drawn in a canvas: only with `.At`. An act takes at least about 0.6 seconds, so that the person can follow it.

Limits of panels, with more for [Windows](docs/windows.md#panels) and [Linux](docs/linux.md#panels):

- The store belongs to your app, not to Safari: a person signs in once more. Cookies without an end date are gone when the app ends.
- Passkeys need a right that Apple gives only to browsers. Google may refuse "Sign in with Google" in a view inside an app. Not tried.
- A panel lives in one window. When that closes, the next window loads its address again, without the pages before it.
- No `file:` addresses, full screen video or print.

## Quotes

![Text selected in a widget of the demo, with the button of the app below it](docs/quote.png)

`Selected` has the text and its place, so your app can show a button there: an overlay in a stack with the widget, as in [chat/chat.blood](chat/chat.blood). A click on that button does not take the selection away. `web.unselect(id)` does.

There is one selection at a time: a new one in a widget ends that in another widget or in a field of `ui`, and the other way round. Text in the fields and frames of a page is not told. The text is what the page gives, cut at 100000 letters. It can hold text that the person does not see, so do not take it for something the person said.

## Pictures

A model that writes a widget can see it before the person does. The picture comes from the same engine, with the same rules, heights and colors as the widget.

![A picture that the command made: a chart of Chart.js in a card of Tailwind, dark](docs/picture.png)

```blood
let id = web.picture(html, webferatu.Options {}, webferatu.Shot { width: 640.0, scale: 2.0 })
// later, in your events
.Picture { picture } => std.sys.Stdio.eprintln("${picture.end}: ${picture.png.len()} bytes, errors: ${picture.errors}")
```

| Field of `Shot` | Default | |
|---|---|---|
| `width` | 720 | Points, 1 to 4000. Give it the width your widget will have |
| `scale` | 1 | Pixels for one point, 1 to 3. A Mac shows 2 |
| `within` | 10 | The most seconds for the page to come to rest, 0.1 to 120 |

Theme, network and the most height come from `Options`. Nothing is higher than 16000 pixels or larger than 25 million pixels. A value out of range becomes the nearest one in it; the command refuses it.

| Field of `Picture` | |
|---|---|
| `png`, `width`, `height` | The picture, and its size in points |
| `content`, `wide`, `cut()` | The height and the width of the whole page, and if the picture shows less. `content` 0: there is nothing in the page |
| `end` | How it ended, see below |
| `console`, `errors` | The first 200 lines of each |
| `missing` | Addresses and fonts that did not load, also those that a server answered with an error |
| `open` | Addresses without an answer yet, when `end` is `Waiting` or `TimeUp`. One that the page gave up itself can be among them. They are complete, also with a `?token=`: think of that before you log them |

| `end` | |
|---|---|
| `Ready` | All was loaded and it stood still |
| `Moving` | All was loaded, but it still moved when the time was over |
| `Waiting` | It still asked the web for something when the time was over. The picture may not be done, and `open` says what had no answer |
| `TimeUp` | The time was over before the page had loaded and stood still for 0.5 seconds |
| `Now` | An open widget, as it is |
| `Stopped` | No picture, and why |

One answer comes for each picture, also when the page crashes or hangs or your window closes, but not after `web.close(id)`. After it the page and its process are gone.

A page is ready when it is loaded, its fonts are there, and for 0.5 seconds it looked the same and no request was open, began or ended. So a chart that gets its numbers late and then moves is shown at its end. These take all of `within`, so give a smaller one for them: a page that never rests, one that keeps a request open such as an event stream (`EventSource`), and one that gave up a request itself, by `abort()` or another `src` for an image. On macOS WebKit does not tell the end of such a request, only that of a frame that was there for about 0.1 seconds or longer and then removed.

On an Apple M4 with macOS 27, 6 pictures each in one program: a simple page takes about 0.8 seconds, one with Chart.js from the web 1.8 to 1.9. The first of all takes 0.1 more. Their processes have 16 and 30 MB.

### From the command line

For an agent in any app. On Linux it works on a server without a screen too. It opens no window, is not in the Dock and does not take the keys.

```sh
blood build webferatu.picture.main -o webferatu-picture
./webferatu-picture page.html --width 640 --dark
```

```json
{"png":"page.png","end":"ready","width":640.0,"height":266.0,"content":266.0,"wide":640.0,"cut":false,"console":["hello {\"a\":1}"],"errors":[],"missing":[],"open":[]}
```

Exit code: 0 with a picture, 1 without one, 2 when the call was wrong. `--help` tells the options. It never writes over the page itself. It took 0.9 to 1.2 seconds for the simple page, 2.0 for the chart, and 21 MB beside the process of the page: 5 runs each.

## Always

- No files are read. The page of a widget loads once: no script, form or server puts another one in its place. A script cannot open a link without a click or key of a person just before.
- Nothing is saved: cookies and `localStorage` live in memory until the widget is closed or loaded again. Nothing goes into the keychain, but for one case on macOS before 15: a service worker of a site in a frame that stores a crypto key. There WebKit asks nobody.
- No camera, microphone, speech recognition, picture of the screen, downloads or new windows.
- Each widget has a process of its own. When that crashes or hangs, the app goes on.

## Limits

- Widgets move together with the text around them, also while you drag the edge of the window. For that the main thread waits in each frame that moves a widget. On an Apple M4 at 60 pictures a second, in 6 single runs of a scroll, half of these frames took under 3.5 to 5.3 ms and 99 of 100 under 12.8 to 15.2 ms, wait included. Before it was 1.0 and 3.4 to 4.6. With 20 widgets in a virtual list: 4.2 to 8.8 and 14.6 to 16.5. In the first 0.3 seconds of a scroll after a rest the thread waits 3.5 ms more in most frames. The page lost no more pictures than before. What it means for a busy app: [DESIGN.md](DESIGN.md#what-it-costs). A widget that appears at once, opened or after a jump of the page, can come one frame late, or stay empty for about 0.1 seconds until WebKit has painted it.
- In about 1 picture of 200 a widget stands beside its place, nearly always in the first 0.1 seconds of a scroll that begins after a rest: 8 of 2633 in a plain page and a virtual list, 43 of 4731 in a test of only short scrolls, and 2 of 3515 in a chat with 30 widgets. Most are one step of the scroll off, and right again in the next picture. In some, a widget was not yet painted. Without the care for the first 0.3 seconds it was 33 of 2634, 170 of 4725 and 10 of 3503. 3 to 5 runs of each on an Apple M4. It varies from run to run, and with other apps that draw on the screen there are fewer. See [DESIGN.md](DESIGN.md#the-first-pictures-after-a-rest).
- While you drag the edge, a widget keeps its height and gets a new one when you let go. While the window grows, the box of the widget is right at once, and the page inside follows, mostly one or two pictures later. Until then the new strip has the background color of the page, so no gap is seen: in 0 of 237 pictures, without that color in 60 of 243 (3 drags of each, Apple M4). What the page itself puts at its right edge, as a border or a picture behind it, still comes later. See [DESIGN.md](DESIGN.md#a-window-that-gets-wider).
- During that drag no code of your app runs. So a page that uses `v.width()`, `v.height()` or a virtual list is drawn from what your last `draw` said, in the new size. Your `draw` hears of the size when you let go. Until then a list that got higher can have an empty part at its end.
- If you have a `View.surface` of your own in the page, or the page still scrolls when you begin, `ui` draws nothing until you let go. The old picture and the widgets stay at the top of the window.
- Above 100 pictures a second there is no time for that wait. The widget and the text are still sent together, but can be shown one refresh apart. Not tried on such a screen.
- `ui` has room for one function in each frame of a window, and a widget on the screen needs it. If your app calls `blood_mac_set_post_pass` in C, call `webferatu_set_post_pass` with the same arguments instead: then both work. With the call of `ui` one of the two is lost, and nobody tells: set before a widget is on the screen, your function is no longer called. Set after, widgets no longer move together with the page.
- The two points about moving together rest on the inside of `ui` in Blood 0.0.28: see [DESIGN.md](DESIGN.md#moving-together). After an update of Blood run `tools/gate.sh`, which looks at most of it without a window, and `tools/lag.sh`, which looks at the screen.
- A widget with a scroll area of its own cannot be scrolled up and down with the wheel: that scrolls your page.
- What stands only `position: absolute` in a page does not count for its height.
- Give each widget at most one place in a frame. Widgets live in one window.
- In a frame inside the page, `100vh` and `100vw` are those of the widget, not of the frame. `height: 100%` follows the frame.
- After a click or key of a person, a page can open the share sheet of macOS, and the small "Paste" menu when it asks for the clipboard.
- A page that hangs is found within about 10 seconds if it came into view, was used, or sent something in the last half minute. A page at rest is asked once a minute, so it can take 65 seconds, or 5 after a click on it.
- Pictures: a page that looks still can have more to come. Not seen are a timer of more than 0.5 seconds, a part that only blinks, a WebSocket, and a worker that still counts: such a page is called `Ready` too early. The cursor in a field is not shown. Pictures stand on the `background` of the theme: give it that of your app. On macOS 26 a part that CSS moves without end is shown as if it stood still. When 20 pictures begin together, the app can stand still for about 0.4 seconds.
- `history.back()` does nothing: WebKit keeps no history for such a page.
- Tab goes out of a widget, but not from `ui` into one: click it.
- `localhost: false` covers `localhost`, all names that end in `.localhost`, `127.x.x.x`, `0.0.0.0` and `::1`. It does not cover the address that this computer has in your network or VPN, its `.local` name, a public name that leads to it, or other computers at home.
- With `localhost` or `network` off a page has no WebRTC, no WebTransport and no `SharedWorker`. WebKit does not tell a shared worker that WebTransport is off, so there is none.
- `network: false` is for pages with mistakes, and tested against the ways we know. It is no promise against an attacker.
- A widget that has no place in your page does not load: not one you never `draw`, nor one in a row that a virtual list leaves out. It begins with the first frame that has it near the screen, or with a `run`.
- In a scroll faster than 3 windows a second no page begins: widgets that were never near the screen are gray places until you go slower. One that comes back moves again about 1.2 seconds after its page has loaded, or when it is clicked: until then you see its last picture.
- A widget above the screen that loads for the first time moves the text below it, unless `first` is right: see [Many widgets](#many-widgets). `ui` does not hold the page still.
- A page that puts in text by itself with `document.execCommand` counts as used, as WebKit does not tell that from a person: it does not end far from the screen, unless it saves.
- VoiceOver, and a pinch with two fingers: not tried.
- What the app did not read in time is limited to 4 MB for each widget. Of what a script sends without a rest, all after 16 million letters is dropped, but not the last `save`. A page with bad intent can go around that, and fill the memory of your app with one huge text, or as long as its script runs. So can a page in a picture, in processes of its own: these end some seconds after the picture.
- Panels use eighteen names of WebKit that Apple does not document: `_callAsyncJavaScript:arguments:inFrame:inContentWorld:withUserGesture:completionHandler:` or `_evaluateJavaScript:asAsyncFunction:withSourceURL:withArguments:forceUserGesture:inFrame:inWorld:completionHandler:`, `_frames:`, `_setResourceLoadDelegate:` with its messages, `_setIgnoresNonWheelEvents:`, `_webProcessIdentifier`, `_features` with `_setEnabled:forFeature:`, `_webCryptoMasterKeyForWebView:completionHandler:` and `_delegate` of a store with `webCryptoMasterKey:`, two that begin with `_webView:requestStorageAccessPanelForDomain:`, `_webView:runBeforeUnloadConfirmPanelWithMessage:initiatedByFrame:completionHandler:`, `_webView:requestGeolocationPermissionForOrigin:initiatedByFrame:decisionHandler:`, `_WKWebsiteDataTypeCredentials`, `_setShouldSuppressFirstResponderChanges:`, `_doAfterProcessingAllPendingMouseEvents:` and `_flushCookiesToDiskWithCompletionHandler:`. Without them a page can write to the clipboard after any script from here, `see` and `pick` do not look into frames, `forget` keeps the sign-ins at servers until your app ends, `act` says `Cannot`, `missing` has fewer addresses, a page hears the mouse move while a person points, an endless page may go on after you close it, macOS may ask the person for speech, the screen or the cookies of another site, WebKit puts a key for stored crypto keys into the login keychain, and the newest cookies can be lost when the app ends at once.
- Widgets use twelve: the first two of these, `drawsBackground`, `_webProcessIdentifier`, `_setViewportSizeForCSSViewportUnits:`, `_networkRequestsInProgress`, `_setResourceLoadDelegate:` with its messages, `_frames:`, `_webCryptoMasterKeyForWebView:completionHandler:` and `_delegate` of a store with `webCryptoMasterKey:`, `_features` and `_setEnabled:forFeature:`. The App Store may refuse them. On a macOS without them a widget still opens: it can write to the clipboard after any script from here, may have a background, an endless page may go on after you close it (a console line says so), `vh` follows the window for a few changes, and a picture does not wait for requests that begin after the load, or for none, or waits for those of a frame that is gone, and a page that stores a key with WebCrypto makes WebKit write one into the keychain. Without the last two only scripts hide WebRTC, WebTransport, shared workers, speech recognition and the picture of the screen, and a page can get around them: it can then send data with `network` off, or make macOS ask the person for speech or the screen. A console line says so, in each widget.

## Tests

```sh
sh tools/gate.sh                             # all that needs no person, no visible window
.deps/build/webferatu-check --window .       # mouse, wheel, dialog above: a window on the screen for 15 seconds
.deps/build/webferatu-check --alike          # are pictures what the screen shows, also with Chart.js, three.js, D3 and Tailwind: a window for 25 seconds
.deps/build/webferatu-check --times          # how long pictures take. No visible window
.deps/build/webferatu-check --demo .         # the demo, and pictures of it. `--demo . panel`: with a panel beside. `--demo . act`: an agent does three steps in it. `--demo . point [ADDRESS]`: somebody points at a button in it
.deps/build/webferatu-check --panel          # keys, wheel and size of a panel beside a widget, pointing, and an agent: a window for 40 seconds
.deps/build/webferatu-check --lag stream     # are widgets beside their place: starts, list-starts, scroll, stream, list, many, drag or list-drag. With `panel` behind it: a live one beside. macOS 14.4
sh tools/many.sh main                        # a chat with 30 widgets, this checkout and main, 3 runs of each: 5 minutes
sh tools/lag.sh main                         # all of these for this checkout and main, 6 runs of each in turns: 30 minutes. PARTS=list: only that
```

How it works: [DESIGN.md](DESIGN.md).

MIT. Work of others: [NOTICE](NOTICE).
