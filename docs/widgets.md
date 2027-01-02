# Widgets

HTML between two texts of your page: all calls, options, events and limits. The start is in the [README](../README.md#quick-start), a whole example in [examples/stream](../examples/stream/main.blood). What a model should write: [prompt.md](prompt.md). What works on which system: [README](../README.md#state).

![examples/stream: a widget in the answer of a model, and what the model gets back](stream.png)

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
| `web.picture(html, options, shot)` | Takes a [picture](pictures.md) of HTML that is not on the screen |
| `web.show(picture)` | Opens a widget with the page and the options of a picture. It is as high as the picture at once |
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
| `theme` | `Theme.app()` | Colors, fonts and light or dark, as CSS variables with the names of shadcn/ui: `var(--primary)`. The default has the colors of `ui` and is light or dark as the `theme` of your window, also when that changes. Or `Theme.light()`, `Theme.dark()`, or `Theme.of(dark, colors)` with the `ui.Theme` of your app: these stay until `restyle`. `theme.set("radius", "4px")` changes or adds one |

| Event | |
|---|---|
| `Height` | The page is higher or lower now |
| `Link` | A person clicked a link. The widget stays: you open the address |
| `Message` | The page called `webferatu.send(value)`. A page can also send text that is not JSON: check it |
| `Console` | A line of the console, an error, or that texts were dropped because the page sent too many |
| `Answer` | What a script gave |
| `Stopped`, `Awake` | It crashed, hangs, could not be guarded, or this system has no engine. It answers again. See [Limits](#limits) for how soon a page that hangs is found |
| `Picture` | A [picture](pictures.md) that you asked for |
| `Dropped` | Its page has ended, as it is far from the screen. See [Many widgets](#many-widgets) |
| `Saved` | The page called `webferatu.save(value)`: store the JSON with your chat if you like |
| `Selected` | macOS only. The text that a person selected in it, and the box around it, from the top left of the widget. An empty text: it is gone. `site` tells whose it is, see [Quotes](#quotes) |

Height: `100vh` in a page is 480 points, or the height you fixed. It does not follow the content, so a page with `min-height: 100vh` is 480 points high, or higher if its content is. What still follows the window, such as `dvh` or a canvas that a script makes as high as the window, gets a few changes and then stays.

Keys: a shortcut of your app such as Command and K works while a widget has the keys. Copy, cut, paste, select all and undo stay in the widget. Escape gives the keys back. While an input method has a word open, Escape is for that. On macOS a script of the page cannot take the keys from your app: `focus()` only chooses a field inside the page, until the person clicks or tabs into the widget.

Tab, macOS only: it goes from `ui` into a widget or a panel, through its fields, and out to the next control of `ui`. Shift and Tab goes the same way back. Your app does nothing for it. After Escape, Tab goes past the widget. One without anything to focus is one stop. As in Safari, Tab stops at buttons of a page only when "Keyboard navigation" is on in the settings of macOS.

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

## Quotes

![Text selected in a widget of the demo, with the button of the app below it](quote.png)

`Selected` has the text and its place, so your app can show a button there: an overlay in a stack with the widget, as in [chat/chat.blood](../chat/chat.blood). A click on that button does not take the selection away. `web.unselect(id)` does.

There is one selection at a time: a new one in a widget ends that in another widget or in a field of `ui`, and the other way round. Text in a field and in a frame counts too. For a field the box is that of the field, for a frame in a frame that of the outer one.

| Selected in | `site` |
|---|---|
| the widget, its fields, its own frames (`srcdoc`) | empty |
| a frame of another site | that site, as `https://example.com` |
| a frame in a sandbox, or with a `data:` address | `null` |
| a password, also when its field shows it later; a card number or one-time code, by its `autocomplete` | nothing is told |
| text hidden by `-webkit-text-security` | in a field nothing, elsewhere only dots |
| a password that the page copies into another field | the text: nobody can know that it is one |

So show `site` when it is not empty: a stranger wrote that text. WebKit tells us the site, not the frame. Such a frame can select its own text while the person uses the widget, and that ends another selection.

The text is what the page gives, cut at 100000 letters. It can hold text that the person does not see, so do not take it for something the person said.

## Always

- No files are read. The page of a widget loads once: no script, form or server puts another one in its place. A script cannot open a link without a click or key of a person just before.
- Nothing is saved: cookies and `localStorage` live in memory until the widget is closed or loaded again. Nothing goes into the keychain, but for one case on macOS before 15: a service worker of a site in a frame that stores a crypto key. There WebKit asks nobody.
- No camera, microphone, speech recognition, picture of the screen, downloads or new windows.
- Each widget has a process of its own. When that crashes or hangs, the app goes on.

## Limits

- Widgets move together with the text around them, also while you drag the edge of the window. For that the main thread waits in each frame that moves a widget. On an Apple M4 at 60 pictures a second, in 6 single runs of a scroll, half of these frames took under 3.5 to 5.3 ms and 99 of 100 under 12.8 to 15.2 ms, wait included. Before it was 1.0 and 3.4 to 4.6. With 20 widgets in a virtual list: 4.2 to 8.8 and 14.6 to 16.5. In the first 0.3 seconds of a scroll after a rest the thread waits 3.5 ms more in most frames. The page lost no more pictures than before. What it means for a busy app: [DESIGN.md](../DESIGN.md#what-it-costs). A widget that appears at once, opened or after a jump of the page, can come one frame late, or stay empty for about 0.1 seconds until WebKit has painted it.
- In about 1 picture of 200 a widget stands beside its place, nearly always in the first 0.1 seconds of a scroll that begins after a rest: 8 of 2633 in a plain page and a virtual list, 43 of 4731 in a test of only short scrolls, and 2 of 3515 in a chat with 30 widgets. Most are one step of the scroll off, and right again in the next picture. In some, a widget was not yet painted. Without the care for the first 0.3 seconds it was 33 of 2634, 170 of 4725 and 10 of 3503. 3 to 5 runs of each on an Apple M4. It varies from run to run, and with other apps that draw on the screen there are fewer. See [DESIGN.md](../DESIGN.md#the-first-pictures-after-a-rest).
- While you drag the edge, a widget keeps its height and gets a new one when you let go. While the window grows, the box of the widget is right at once, and the page inside follows, mostly one or two pictures later. Until then the new strip has the background color of the page, so no gap is seen: in 0 of 237 pictures, without that color in 60 of 243 (3 drags of each, Apple M4). What the page itself puts at its right edge, as a border or a picture behind it, still comes later. See [DESIGN.md](../DESIGN.md#a-window-that-gets-wider).
- During that drag no code of your app runs. So a page that uses `v.width()`, `v.height()` or a virtual list is drawn from what your last `draw` said, in the new size. Your `draw` hears of the size when you let go. Until then a list that got higher can have an empty part at its end.
- If you have a `View.surface` of your own in the page, or the page still scrolls when you begin, `ui` draws nothing until you let go. The old picture and the widgets stay at the top of the window.
- Above 100 pictures a second there is no time for that wait. The widget and the text are still sent together, but can be shown one refresh apart. Not tried on such a screen.
- `ui` has room for one function in each frame of a window, and a widget on the screen needs it. If your app calls `blood_mac_set_post_pass` in C, call `webferatu_set_post_pass` with the same arguments instead: then both work. With the call of `ui` one of the two is lost, and nobody tells: set before a widget is on the screen, your function is no longer called. Set after, widgets no longer move together with the page.
- The two points about moving together rest on the inside of `ui` in Blood 0.0.28: see [DESIGN.md](../DESIGN.md#moving-together). After an update of Blood run `tools/gate.sh`, which looks at most of it without a window, and `tools/lag.sh`, which looks at the screen.
- A widget with a scroll area of its own cannot be scrolled up and down with the wheel: that scrolls your page.
- What stands only `position: absolute` in a page does not count for its height.
- Give each widget at most one place in a frame. Widgets live in one window.
- In a frame inside the page, `100vh` and `100vw` are those of the widget, not of the frame. `height: 100%` follows the frame.
- After a click or key of a person, a page can open the share sheet of macOS, and the small "Paste" menu when it asks for the clipboard.
- A page that hangs is found within about 10 seconds if it came into view, was used, or sent something in the last half minute. A page at rest is asked once a minute, so it can take 65 seconds, or 5 after a click on it.
- `history.back()` does nothing: WebKit keeps no history for such a page.
- On macOS with a Cyrillic keyboard layout, a shortcut of your app with Command does not work while `ui` has the keys: `ui` 0.0.28 takes K for `л`. While a widget has them, it works.
- Tab reaches only what is on the screen, as in all of `ui`: a widget far down comes after a scroll. `ui` does not scroll to the field that Tab goes to in a tall widget. A letter that comes in the same instant as the Tab before it, as from a program, is lost.
- `localhost: false` covers `localhost`, all names that end in `.localhost`, `127.x.x.x`, `0.0.0.0` and `::1`. It does not cover the address that this computer has in your network or VPN, its `.local` name, a public name that leads to it, or other computers at home.
- With `localhost` or `network` off a page has no WebRTC, no WebTransport and no `SharedWorker`. WebKit does not tell a shared worker that WebTransport is off, so there is none.
- `network: false` is for pages with mistakes, and tested against the ways we know. It is no promise against an attacker.
- A widget that has no place in your page does not load: not one you never `draw`, nor one in a row that a virtual list leaves out. It begins with the first frame that has it near the screen, or with a `run`.
- In a scroll faster than 3 windows a second no page begins: widgets that were never near the screen are gray places until you go slower. One that comes back moves again about 1.2 seconds after its page has loaded, or when it is clicked: until then you see its last picture.
- A widget above the screen that loads for the first time moves the text below it, unless `first` is right: see [Many widgets](#many-widgets). `ui` does not hold the page still.
- A page that puts in text by itself with `document.execCommand` counts as used, as WebKit does not tell that from a person: it does not end far from the screen, unless it saves.
- A screen reader finds the page of a widget and of a panel between the words of `ui`, with the names of buttons and fields: a program reads that in our check. VoiceOver itself is not tried, nor is a pinch with two fingers.
- Accents and Japanese in steps are checked with a program in place of the input method, in a widget. With a real one, on the last picture of a widget, and in a panel: not tried.
- What the app did not read in time is limited to 4 MB for each widget. Of what a script sends without a rest, all after 16 million letters is dropped, but not the last `save`. A page with bad intent can go around that, and fill the memory of your app with one huge text, or as long as its script runs. So can a page in a picture, in processes of its own: these end some seconds after the picture.
- Widgets use thirteen names of WebKit that Apple does not document: `_callAsyncJavaScript:arguments:inFrame:inContentWorld:withUserGesture:completionHandler:` or `_evaluateJavaScript:asAsyncFunction:withSourceURL:withArguments:forceUserGesture:inFrame:inWorld:completionHandler:`, `drawsBackground`, `_webProcessIdentifier`, `_setShouldSuppressFirstResponderChanges:`, `_setViewportSizeForCSSViewportUnits:`, `_networkRequestsInProgress`, `_setResourceLoadDelegate:` with its messages, `_frames:`, `_webCryptoMasterKeyForWebView:completionHandler:` and `_delegate` of a store with `webCryptoMasterKey:`, `_features` and `_setEnabled:forFeature:`. The App Store may refuse them. On a macOS without them a widget still opens: it can write to the clipboard after any script from here, a script can take the keys from your app, may have a background, an endless page may go on after you close it (a console line says so), `vh` follows the window for a few changes, and a picture does not wait for requests that begin after the load, or for none, or waits for those of a frame that is gone, and a page that stores a key with WebCrypto makes WebKit write one into the keychain. Without the last two only scripts hide WebRTC, WebTransport, shared workers, speech recognition and the picture of the screen, and a page can get around them: it can then send data with `network` off, or make macOS ask the person for speech or the screen. A console line says so, in each widget.
