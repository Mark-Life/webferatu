# Webferatu: design

`ui` keeps an empty place in the page. A web view of the system stands there, between the drawing of `ui` and what `ui` draws on top, such as menus and dialogs.

## Parts

```
example, demo ──> chat ──> webferatu ──> ui, ui.app
picture (the command) ───>  widgets   the list, requests, events
                            panel     browser pages: where they go, what they tell
                            picture   widgets that nobody sees
                            fit       heights
                            far       which pages run
                            select    one selection
                            place     whole pixels, the visible part
                            page      the document around the HTML
                            theme     CSS variables
                            loop      Runner.next with widgets in it
                            engine    THE SEAM
                            native/   WKWebView (macOS)
                            native/win  WebView2 (Windows): see docs/windows.md
                            native/linux  WebKitGTK (Linux): see docs/linux.md
                            ears      Linux: what is for a widget and not for `ui`
```

`Engine` is a service of twenty-two functions: open, close, drop, stay, unselect, style, tell, run, picture, place, covers, ground, settle, waits, unfocus, enter, next, browse, ask, forget, hear, and wait. Only the last one waits, for a program without a window of `ui`. Only `Engine.System` and `native` know WebKit. Another engine is another layer of that service; an app picks one in its `provide`. The unit tests do that with an engine that only writes down what it is asked.

## One turn

```
draw the frame ──> place the widgets ──> show both ──> wait for input, update ──> read notes ──> your events
```

- The places come from the frame just drawn, so `Widgets.next` places before it waits. After `Runner.next` it would be one input later.
- When the window closes, the widgets wait. In the next window they are loaded again.
- `open`, `restyle` and the rest only add to a list. The next `place` sends it. So they can be called in `update`, without an engine.
- A widget with a new height asks for a new frame.
- All places are rounded to whole pixels of the screen, as `ui` does with its own drawing.

## Moving together

macOS takes a moved view later than a new picture of `ui`. So without care the widget is one refresh ahead of the text. Five things stop that, all in `native/frame.m` and `loop.blood`:

```
refresh                                                      refresh
|---- macOS can look between the two -----|---- safe --------|
0 ms                                      11 ms              16.7 ms
   input, draw, place ... wait ...........^ show both
```

1. **One hand-over.** `ui` calls one function of ours inside each frame. It opens a transaction, which keeps the new picture back until the widgets have moved.
2. **At a safe time.** The transaction ends after two thirds of a refresh, by the clock of the screen the window is on. Not twice in one refresh, or a picture would be lost. Nothing waits when no widget moved.
3. **All frames on one road.** `ui` sends a frame in our transaction only when a surface moved. One with only new text takes a faster road and can overtake the one before: then the page jumps back for one picture. So `place` makes `ui` forget where the surfaces were, and it takes each frame for one that moved them.
4. **While the edge is dragged** `ui` draws inside its wait for input, where no code of an app runs, and only a page without a surface that does not read the size of the window. A virtual list reads it. So `leave` takes our places out of the page before the wait and says that nobody reads the size. `back` puts both in again, and asks for a new `draw` if the size is another. In between, the places come from the accessibility tree, which `ui` renews before each of these frames.
5. **After a rest** the widgets go 3.5 ms after the text, for the first 0.3 seconds of a scroll: see below. Not when the frame was late already: with the work of many widgets the second part would come too late too.

WebKit needs up to 0.1 seconds to paint a view that was hidden. So a widget within one height of the window is not hidden, only cut to nothing: then it has its picture when a fast scroll brings it in.

Where `ui` still draws nothing in a drag, its old picture stays at the top of the window. AppKit keeps the widgets there too, until the first frame gives them an exact place.

![The corner of the window is held while it is dragged: without `leave` and `back`, and with them](docs/drag.png)

Measured on an Apple M4 at 60 pictures a second: the picture and the view part when the transaction ends 0.5 to 6 ms after a refresh. When a refresh of macOS itself is late, that time grows to more than 8 ms. We saw this mostly at the first frames of a scroll and where new parts of a widget appear. That was a part of the errors in the first 100 ms: 8 ms were not enough, 10 and 12 were better. To wait until the graphics processor is done did not cure it.

Above 100 pictures a second a refresh is as short as the unsafe part, so a wait would only cost pictures. There the first point stays and the second is left out. An error lasts half as long there. Not tried.

Without a widget on the screen or within one height of the window around it, the function is taken out of the window and the clock stands still. The clock also stops 1 second after the last move.

This depends on the inside of `ui` 0.0.28, not only on what it promises:

| What | Without it |
|---|---|
| `blood_mac_set_post_pass` runs in each frame, before the picture is shown | Widgets move one frame apart, as with a plain `Runner.next` |
| `core.last_surfaces` decides which road a frame takes | The page can jump back for one picture while text streams |
| The lists of surfaces in the scene can be emptied and filled again | It does not compile, or the page is not drawn during a drag |
| `reads_viewport` in the view only stops the drawing during a drag | The same, for a page with a list or `v.width()` |
| The accessibility tree is new before a frame of a drag | Widgets stand wrong until the edge is let go |
| `Widgets.next` follows `Runner.next` step by step | It does not compile |

The part `frames` of the hidden check looks at the first five in each gate: the order inside a frame, that list, and an imitated drag. It cannot see whether a visible window takes the road that the list asks for: `ui` sends a hidden window always the slow way. Only `check --lag stream` sees that.

With a loop of your own: `place` right after the frame, `leave` before the wait for input, `back` after it, then `read`.

### The first pictures after a rest

Nearly all errors that are left come in the first 0.1 seconds of a scroll. The cause is not in our thread, in `ui` or in the web pages: in the frames we looked at, the drawing was done and the transaction ended on time. It is the window server of macOS. After a rest it makes two errors:

| Error | What we saw | What helps |
|---|---|---|
| It comes late | It puts a picture together 11 to 18 ms after a refresh, not 4 to 10. That can be just after our transaction. Then it takes the new place of the widget, but still the old text | The widgets in a second transaction, 3.5 ms after the text |
| It leaves out a refresh | Two of our frames wait. It takes the newest place of the widget, but the older text | Nothing we tried |

To see how long the first one is possible, we ended transactions at any time of a refresh, in a steady scroll. Widgets were beside their place in 51 of 54 pictures that were put together 2.5 to 5.5 ms after the end, and in none of 478 from 7.5 ms on. With the widgets 3 or 4 ms later the same test had 3 to 11 such pictures in a run, not 43 to 53.

`tools/lag.sh` on an Apple M4, macOS 27.0.1, 60 pictures a second, in turns, 3 runs of `scroll` and `list`, 5 of the others:

| Widgets beside their place | All in one transaction | Widgets 3.5 ms later after a rest |
|---|---|---|
| Short scrolls, plain page (`starts`) | 88 of 2359 | 36 of 2354 |
| Short scrolls, virtual list (`list-starts`) | 82 of 2366 | 7 of 2377 |
| `scroll` | 18 of 1299 | 3 of 1301 |
| `list` | 15 of 1335 | 5 of 1332 |
| A chat with 30 widgets (`many`) | 10 of 3503 | 2 of 3515 |
| - steps of the scroll never shown | 2 of 2080 | 7 of 2080 |
| From the first step of the wheel to its picture, plain page and list | 24.5 and 27.1 ms | 24.7 and 25.5 ms |

Tried without use, 4 runs each: an activity that asks for low latency (68 of 1877, without it 73 of 1865) and a higher priority for the thread, which has the highest already (68 of 1875). A longer wait before the one transaction helped by half (41 of 1875). Fewer pictures in the queue of the Metal layer, or that layer without `displaySyncEnabled`, did not change the second error.

Other apps that draw on the screen keep the window server awake and hide all this. So `check --lag` puts a plain window of its own over them.

### A window that gets wider

WebKit draws a page in a process of its own. In a drag our frame gives it the new width, and its picture comes back about 5 ms later at best. It gives one picture in each refresh. When a page misses one, each later picture can show the width before, until something breaks the row: we saw up to 13 in a row. While the window shrinks nobody sees that, as the box cuts the page. While it grows, a strip at the right is empty.

So for the time of a drag the box gets the color of `html` or `body`, if that color hides what is behind it. A page without one shows the page of `ui` there, as it does everywhere. The box itself moves with the text.

![A widget while the window gets wider, in a red edge of 8 points drawn by `ui`: without the color the edge looks 17 points wide, and with it 8](docs/wide.png)

Tried, to have the page itself in time, 2 to 5 drags of each, 11 of the first, on an Apple M4:

| Trial | Pictures with a gap while it grows |
|---|---|
| Nothing | 4 to 46 % |
| Each frame at the same time of a refresh, by a wait in the frame | 10 to 21 %. The answer of the page waits for the same thread |
| The same by a turn of the loop in `windowWillResize:toSize:` | 0 to 2 %, but the window changes its size only in about every second refresh |
| The same by a turn of the loop between two frames | 22 to 28 %. The size changes in each refresh, but a page that is late stays late |

### What it costs

The main thread waits only in a frame that moves a widget. An app that needs time itself, measured by the review of this change, before its last fixes, with 216 frames of a scroll, one run each, on an Apple M4 at 60 pictures a second. Before / after, in ms:

| The app needs for a frame | Frame, half under | 99 of 100 under | From the wheel to the screen, half under | 95 of 100 under |
|---|---|---|---|---|
| 0 | 0.9 / 4.3 | 2.3 / 12.5 | 16.8 / 16.6 | 23.4 / 23.7 |
| 5 | 5.3 / 8.7 | 6.9 / 16.7 | 19.1 / 20.8 | 28.0 / 29.4 |
| 8 | 8.2 / 12.8 | 9.9 / 19.8 | 23.2 / 24.6 | 30.5 / 32.4 |
| 12 | 12.2 / 16.6 | 13.7 / 23.6 | 24.3 / 30.3 | 33.5 / 36.8 |
| 0, with 240 wheel events a second | 5.6 / 16.3 | 16.2 / 16.8 | 30.1 / 37.0 | 38.0 / 44.3 |

There were 60 pictures a second in all of them. With 240 events a second the main thread sleeps almost all the time: 3.6 of 4 seconds. The hand feels that as 7 ms.

## Height

A script in a world of its own watches the page with a `ResizeObserver`. Scripts of the page cannot reach it.

The height of the page is the height of our frame, and the frame is the window of the page. So a page that measures itself by its window would chase itself. Two things stop that:

- `vh` does not follow the frame. It is always 480 points, or the fixed height.
- What else follows the window (`dvh`, `height: 100%`, media queries) changes in the same turn as the `resize` event, so the script can tell it from a change of the page itself. A script that waits a moment after `resize`, as many do for a canvas, is known by its size: each time as much larger than the window as before. It passes on three such changes in a row at once and two more after a rest of 0.4 seconds. If the page would be cut, one more. Then it waits for a change of the page itself.

A page that grows without end by itself is followed up to the maximum. So is one that answers `resize` later than 1.5 seconds, or each time with another amount.

A doctype is always added: without one, a page is as high as its frame. Until the first height is known, the frame is 480 points, cut to the `first` option. A height of 0 does not count: pages have it while their scripts load, and 3D libraries then ask for the height of the window.

A widget off the screen has its width too, so it has its height before it is seen.

## Far widgets

After each frame `far.blood` knows how far each widget is from the window, in heights of it. Two rules keep what was done:

1. That a page begins or ends is a state of its widget, not a request in the list. All closes are sent before a new page begins, so a close cannot hit the next page.
2. The engine answers each `drop` once: `Dropped` or `Stays`, or `Stopped` when the page crashes just then. Until the page is really gone, any use calls the drop off: by a person in the engine, by the app or a return to the screen in Blood. What the app asks in between waits for that answer.

```
Waits ──> Live ──> Goes ──> Leaves ──> Gone ──> Live
           ^        |         |  \
           |<─ use ─┘         |   └─ use ─> Returns ──> Live, or Gone and at once a new page
           └───── Stays ──────┘
```

`states_tests.blood` tries each call and each input, and all pairs of them, in each of these states. The part `states` of the check does each once with real pages.

| Decision | Why |
|---|---|
| A window counts as at most 700 points high | Who scrolls in a higher one is not faster. At 1300 points 25 of 30 widgets of a chat would run, now 16 |
| A page begins at 1.5 windows, ends from 2.5 | 1.5 windows give it about half a second in a quick scroll. The space between keeps one at the edge from going on and off |
| Who was near longest ago ends first | Works in a virtual list too, where a widget that is not drawn has no distance |
| 10 pages | In a window 700 points high, 8 stand near it already. Fewer would change nothing, more only cost memory |
| All pages from one `WKProcessPool` | Apple calls it deprecated and without effect, but each pool reads the list of all fonts before its first process: see below |
| One page for each turn, none faster than 3 windows a second | A page needs 2 to 12 ms of the main thread, a frame has 16.7. In a faster scroll it would come too late |
| One with its last picture waits until 0.3 windows a second | Nobody misses it. With one limit for all, a hard throw showed a widget beside its place in 1 to 4 of 290 pictures, and 99 of 100 frames took under 7.7 ms, not 3.2 |
| None in the first 0.1 seconds of a scroll | After a rest the speed is not known yet, and a page that began in the first frame put the widgets one step ahead of the text: seen in single frames of a virtual list. Most of the errors there have [another cause](#the-first-pictures-after-a-rest) |
| The gray place is drawn by `ui`, not by a view | It moves with the text, and it is there before there is a view. The page tells its first height: then it goes |
| What moved is shown before a page begins | Else the widgets and the text are shown one frame apart |
| Used pages stay, unless they save, and the last `save` worked | The app cannot know what a page holds. To keep the whole process would be right, but WebKit cannot store one. To guess, as by copying the fields, would lose the rest without a word |

Where the start of a page went, in milliseconds of the main thread. A small program of its own, Apple M4, macOS 27.0.1, 5 pages after the first:

| | A pool for each page | One pool | One pool, and a page made ahead |
|---|---|---|---|
| Configuration and scripts | 0.1 to 0.2 | 0.1 to 0.2 | 0.1 to 0.2 |
| `WKWebView` | 8 to 9 | 7 to 8 | 2 to 8, ahead |
| Put into the window | 0.4 to 0.9 | 0.2 to 0.5 | 1.1 to 1.7 |
| Load, and with it the process | 30 to 35 | 2 to 5 | 2 to 9 ahead, then 0.2 to 0.6 |
| Loaded after | 55 to 60 | 46 to 62 | 7 to 11 |

Of the first load, 54 of 69 samples stood in `WebProcessPool::registerUserInstalledFonts`. In a scroll through the chat of `tools/many.sh` a page then took about 2 ms in all, and up to 12 when several begin one after the other. So no page is made ahead: it would save 50 ms until a page is there, for one or two empty processes and a second life of each view, which the guards would have to cover too.

The last picture is that of `picture_of`, but with its clear parts. It is kept as a PNG, and unpacked only within one window of the screen. A snapshot that takes longer than 2 seconds is given up: then the page ends without one.

The new page stands under the picture until it was loaded for 1.2 seconds and asked the web for nothing in that time, at most 3 seconds after it was there. The page is clear until then: two pictures over each other would show double. That is time for a chart to grow in. To compare pictures, as below, would be exact, but WebKit would draw each new page ten times a second more, and that while the person scrolls. A new height is told only then. A click or a key ends it as soon as the page is there.

What a person does on the picture waits in `native/hold.m`: clicks with their place in the widget, as that may move, and keys. The page gets them one by one, each after it has answered: WebKit sends a mouse event only when the page is done with the one before, but a key at once. It cannot take the keys back from where the person is by then. Shortcuts of the app, Escape and its own fields never wait. All of it is dropped after 5 seconds or 200 events, and when the page hangs, crashes or closes: half a word would be worse than none.

WebKit takes the selection away when another view gets the keys, also for a click on the button that wants to quote it. So our script puts it back when it went together with the keys. A script can select too. Such a selection counts only within a second after a person did something in that widget, in a busy page after its next answer: else a page could take the selection away somewhere else.

The script runs in each frame, in a world of its own, so a page cannot call the part that tells. WebKit says from which site a message comes, and the app hears that as `site`. The place of the frame is asked from the page around it, as a frame of another site does not know it.

## Pictures

A picture is a widget like the others, with the same document, guards and rule for its height. Only its window is another: it is never opened, so macOS shows nothing and no app loses the keys. WebKit stops animations in such a window and paints its controls grey. So ours says that it is on the screen and in use. It is closed after the picture.

These widgets have a queue of their own, so they never touch the frames of the window or the places of its widgets. The queue stays when the window closes, so their pictures come also then.

```
loaded, fonts there ──> a small picture every 0.1 s ──> 0.5 s the same, and no request in that time ──> Ready
the time is over ──┬── a request is open, or was just now ───────────────────────────────────> Waiting
                   ├── it looked different just now ─────────────────────────────────────────> Moving
                   └── still loading, or too new to tell ────────────────────────────────────> TimeUp
then the real picture ── none within 2 s ────────────────────────────────────────────────────> Stopped, Hung
```

Only a page that is at rest is taken early. All others get the time that the app gives: a page that says "Loading" looks still too. Each request that begins or ends starts the 0.5 seconds again: many pages ask twice, or draw some time after the answer.

Two parts of WebKit tell of requests, both undocumented. `_networkRequestsInProgress` knows them only until the page has loaded. The resource load delegate knows the later ones too, also those of workers, with their addresses and the errors of servers. Neither sees a WebSocket. The delegate never hears the end of a request that the page gave up, so such a page takes the whole time: that costs time, not truth. Only when the frame of the request is gone do we see it, by `_frames:`.

The window says that it is in use, so a cursor would blink in a field and the page would never rest. A style that no style of the page can beat hides it.

Between two looks the page gets two frames, and at least 4 looks must be the same. Without that, a busy machine takes a page that had no time to move for one at rest.

Windows follows the same steps in `native/win/picture.c`. There the developer tools of Chromium tell of the requests, and take the picture. Linux does in `native/linux/shot.c`, in a helper process: WebKitGTK tells of each request, and `screen.c` stands in for a screen where there is none.

We look at the picture, not at the scripts: a canvas, WebGL and CSS move in different ways, but all of them change what is seen. Only animations of CSS are asked for as well: macOS 26 does not show them in such a small picture. Another way is to wait for two frames after the load. That shows a chart in the middle of its first movement.

The web view has no background, so the picture is painted on the color `background` of the theme. Our script world turns that color into numbers, as it can be any CSS.

**The text of an error.** JavaScriptCore, the engine of WebKit on macOS and Linux, has a short way for a script that is only calls and values, such as `draw([1, 2])`: it was made for JSONP. An error there has no place in a file. So WebKit takes it for one of another site, and says only `Script error.` Our script sees each inline script before it runs, and puts the comment `/**/` before one that could go the short way. Then the error has its text and its line. A comment at the start changes nothing else: an unfinished script keeps its error, and the rest of a script that has only half arrived still lands behind it. When the page is read, the comments are taken out again. A page with a `Content-Security-Policy` of its own is left alone, as it may allow only the exact text. Chromium has no such short way, so on Windows nothing is added.

A page can name missing addresses without end, so only 200 are kept, each cut to 2000 letters. Without that limit, 1500 texts of 0.5 MB filled the app with 800 MB. It was no leak: after the close nothing of ours was left, but the memory functions of macOS kept the freed pages.

When the program is killed, macOS ends the process of its page, also one with an endless script: within 1 second in 6 runs.

## Mouse and keys

- Up and down goes to the page of `ui`, sideways to the widget if it is wide.
- AppKit asks the views about a shortcut first, then the menu bar, then gives the key to the view. The widget says no to the first for a shortcut of the app, and at the last it notes the key. Blood posts it to its own window. **No event is ever sent a second time to the window or the app**: WebKit does that itself, and two of them would never end. The check counts the depth.
- Escape is always taken by the widget's view, before the page: a page cannot hold the keys. Only while an input method has a word open, Escape is for that: one for each step of the word. The page can end the word itself and nobody tells us, so the next Escape is ours again.
- A script that calls `focus()` makes WebKit take the keys of the window. `_setShouldSuppressFirstResponderChanges:` stops that, as in a panel. It is off only while the page has the keys.
- When something in `ui` gets the focus, the widget loses the keys.
- **Tab.** `ui` goes round its own controls and knows nothing of a page. A node that handles input is such a control, and it may leave all input to `ui`. So the place of a page is two of them, one above the other: its start and its end (`stops.blood`).

  ```
  Tab ->          button   [ start   first field ... last field   end ]   button
  <- Shift+Tab
  ```

  When the focus of `ui` comes to the start, the page gets the keys at its first field. At the end, at its last. When WebKit leaves the page, the focus of `ui` goes to that end and we post one more Tab. So `ui` finds the next control itself, and a shortcut of the app for Tab still works.

**A screen reader.** `ui` overrides the children of its view for the accessibility tree, and its element for a place has none. macOS puts the page behind all words of `ui`. `access.m` adds the page to the element at its place: for that it replaces one method of the class `UiA11yElement` of `ui` while the program runs. If a later `ui` has no such class, all is as macOS does it. `tools/tree.sh` reads the tree from another program.

## What a page can do

The page gets the address `http://webferatu.localhost/`:

| Address | YouTube plays | `localStorage` | Secure context, so `crypto.randomUUID` | Calls to `http://localhost` |
|---|---|---|---|---|
| none | no | no | no | yes |
| `http://` and an unknown name | yes | yes | no | yes |
| `https://` | yes | yes | yes | no |
| `http://webferatu.localhost/` | yes | yes | yes | yes |

A block list of WebKit keeps the page from all servers under that name. Otherwise one on port 80 of this computer would count as the page's own site.

The page loads once. A request for another page is refused before it is sent. If one got through, its answer would be refused: the second answer for the whole page never replaces it. A jump to `#part` loads nothing and is allowed.

For speech recognition and a picture of the screen macOS would ask the person, before any delegate of ours could say no. So both are turned off in WebKit, by names that Apple does not document: `_features` and `_setEnabled:forFeature:`. A script takes them away too, at the start of the page and of each frame, for a WebKit without these names. Alone it is a weak guard: a new frame that still loads has an empty document where no script has run, and the page can take the object from there. When WebKit does not know a name, each widget says so in one console line. Camera and microphone are refused by the delegate.

The store is in memory, one for each widget. Only `http` and `https` frames may load another page, never the widget itself.

With `network: false` there are four guards. The check proves that nothing comes through all four, not that each one is needed:

| Guard | Stops |
|---|---|
| Content policy in the document | What the page asks for |
| Block list of WebKit | All loads, also of frames without that policy |
| A proxy where nobody listens | What still gets to the network, such as early connections |
| No WebRTC, no WebTransport, no shared workers | What none of the others see. Turned off in WebKit in the same way, with a script as the weak second guard. A shared worker would still have WebTransport: WebKit does not pass the setting on to it |

If a block list cannot be made, the page is not loaded: `Stopped { why: .Unguarded }`.

`localhost: false` uses a block list for the names and numbers of this computer, and the last guard.

## Panels

A panel has its own list in `Widgets`, its own state in `panel.blood`, and its own view in `native/panel.m`.

```
WFPlace   place.m   where it stands, who has the keys, does it still answer, one script
  WFSlot    widget.m, page.m, guard.m, far.m, hold.m, select.m     widget
  WFPanel   panel.m, eyes.m, point.m, ask.m, act.m                  panel
```

| Shared on purpose | Not shared |
|---|---|
| Place, round corners, the moving together, the queue of notes, the watch for pages that hang, `run` | Configuration, store, pool of processes, guards, rules for links, height, last picture |
| `wf_leave_out`: speech and the picture of the screen are off in both, as macOS would ask the person | Keys: a widget gives shortcuts to the app first, a panel last |

- **A page that fails** is not in the list of pages that WebKit keeps, and WebKit still shows the one before. That would stand under an address that is not its own. So we hide it, keep the address for `Reload`, and `Back` shows it again without a load, or loads it when its process has ended. Until the app asks for something, the hidden page may not go anywhere.
- **The address** is that of the page that is there. WebKit already names the one that is coming, so a page could stand under the name of another site. Only an address that the app asked for is told before its page comes.
- **Keys.** WebKit sends a key that the page left to the app once more, as the same object. So the second time we know it: a shortcut is told to Blood, Escape gives the keys back. Nothing of ours sends an event again.
- **New windows.** WebKit wants a view with the configuration that it gives, or the two pages could not talk, and it wants it at once. So the engine makes the panel and tells of it, with a number of its own, from `0x4000_0000` on. One window for each click.
- **The end.** Pages that opened each other can share a process. So a panel is asked for an answer once more when it is closed, and its process is ended only if none comes in 2 seconds and no other page lives there. A page that hangs is ended before it is sent somewhere else.
- **The store** is `WKWebsiteDataStore` with an identifier made from its name. After each load the cookies are written to disk, as a program that ends at once would lose the newest.
- **Crypto keys** that a page stores are locked with a secret of the app. WebKit would put one into the login keychain of the person. Ours is made from the name of the store. It is not secret, and nothing is lost by that: who can read the store on disk has the cookies too, and could read a file with a secret beside it. A page asks its delegate for it, a service worker asks the delegate of the store, from macOS 15 on.
- **Near.** A panel that is drawn counts as near, so it moves together with the page of `ui`, and with the edge of the window.

### See and point

- **Words.** One script walks over the page, in a world of its own: the page cannot find it or change what it calls. It takes each function from its prototype, as a field called `children` hides that of its form. WebKit tells which frames there are (`_frames:`), and each is asked by itself, so no message goes through a page. When a page and WebKit do not count the same number of frames, we stay outside.
- **Names** count on for the whole life of the panel. So a name of an old page fits nothing on a new one.
- **Words of a page stand in quotes**, without line ends, so a text cannot look like a button.
- **Pointing.** A view of ours stands above the page, takes the mouse and draws the frame. WebKit still hears the mouse through areas of its own, so for that time the page is told to hear only the wheel. Blood reads its keys before AppKit hands them out, so this view has them for that time. When the page has the keys it keeps them, and Escape is heard before the page gets it. After a pick the view stays, without its frame, until no second click can follow.
- **Source.** React keeps its notes in the world of the page, so only this script runs there. It gets the place of the element as a list of numbers. React 19 has only a stack: the first call outside of `node_modules` made the element, and the source map in that module gives the line in the file. An app in one file has React in it too, so the file is looked at after the source map.

### Questions and files

```
page asks ──> WebKit waits ──> Asks, with a number ──> dialog of the app ──> reply ──> WebKit goes on
                    └── 5 minutes, or the page or the panel is gone: no, and Settled ──┘
```

- **One answer.** WebKit ends the program when one of its questions gets none or two. So each waits in one list under its number, and leaves the list before it is answered.
- **The app sends the page away** while a dialog stands: that is a no, and until the page is gone each further dialog is one too. A jump inside the page, or an address that turns out to be a file, ends that: the page stays. Else a page that asks without end could not be left.
- **Waiting is not hanging.** A page in a dialog answers nobody, nor do the pages that share its process. So they are not told as `Hung` for that time.
- **A person stays on a page** that is not saved: WebKit then says for ever that it loads the other one. So we keep the address and `loading` of the page that is there.
- **Sign-ins and certificates.** A page with many parts asks for each of them. The app hears one question, and all parts get its answer. A certificate that is accepted is known by its bytes, its host and its store.
- **Camera and place.** macOS ends a program that asks without a text for it. So after a yes we look for the text first.
- **Downloads.** WebKit writes the file under a hidden name of our own beside the path of the app, and marks it as one from the web. When it is whole, we make an empty file at the path, which fails when anything stands there, and move ours over it. So what we write over or remove is always ours. WebKit can make its file after a stop: so a stop waits until the file is there.

### An agent acts

```
act ──> queue ──> find the name ──> bring into view ──> show the pointer ──> ask the person ──> move the mouse ──> look again ──> event or script ──> page rests ──> Did
```

- **Events go straight into the web view,** past the window: `mouseDown:`, `mouseUp:`, `keyDown:` of WebKit, not `sendEvent:`. So the pointer of macOS does not move, and the page gets trusted events. A newer WebKit hears a moved mouse only as the owner of its tracking area, so that owner gets it.
- **The mouse of the person** still moves over the page. A page drops where it last heard of the mouse, so one such move could drop on the wrong thing. While the agent holds the button, `_setIgnoresNonWheelEvents:` is on, and off only for each event of the agent. A press of the person comes to our view before WebKit, and ends the drag.
- **The keys stay with the person.** A click into a field makes WebKit take the keys of the window. In a test each letter of the person then went into the page. `_setShouldSuppressFirstResponderChanges:` stops that. It is on in each panel from the start, also in a window that a page opens, and off only while the page has the keys: a click or Tab of the person gives them.
- **Text** goes in with `execCommand('insertText')`, which the page sees as typed. Spell checking is off for that moment: else macOS makes other quotes of it.
- **Keys** have no window in them: WebKit sends one that the page does not use to the app again, and there it must not reach the field of the person.
- **A name** is one element. Each look that the agent reads has a number, and beside the element stands what it said in which look: its own words, those of its row, list item, or the smallest card around it with text of its own, and where it leads. Words that a field shows until somebody writes do not count. An act carries the number of the last look that the app had heard of when it asked. So a later look does not change what a waiting act is for.
- **No menu, no window of macOS.** A menu stops the whole app. So an act looks at the element, at the field of its `<label>`, and before a key at what has the focus. For what scripts of the page do, listeners in our own world stop the event, and `showPicker` and `share` say no while the agent acts. Should a menu begin all the same, it is closed at once.
- **One limit.** WebKit does not always answer a script, as for a frame of a page that is gone. So the act as a whole has 20 seconds, not each step: then it is `Done` if the page had the press, else `NotReady`.
- **Done or not.** As soon as the page gets the press, a note says so (`PRESSED`). When the person, `Off`, a hang or a crash ends the acts, this one is `Done` and all others are not.
- **The place** is looked for before and after the pointer has moved, and once more when the page has felt the mouse, and what stands there must be the element or something in it. In a frame the same is asked in each page around it.
- **The end.** WebKit says when the click is handled. Then the page gets until it asks the web for nothing for 0.3 seconds, at most 3. A link that was allowed but has not begun to load counts as a load: WebKit tells nothing in between, and on a slow machine that is long. A jump inside the page, a download and a page that stays do not.

## Broken pages

- Each web view has its own process. When that ends: `Stopped { why: .Crashed }`.
- Each page is asked for an answer at once after a load, a click, a key or a request, and when it comes into view. Then every 5 seconds, and once a minute when nothing came from it for 30 seconds. None in 5 seconds: `Hung`. `Awake` when it comes later. At rest, 60 seconds on an Apple M4, app and WebKit together: 0.1 % of a core with no widget, 0.2 % with 3, 0.3 % with 10.
- WebKit leaves the process of an endless page running after its view is gone. We measured one processor busy 6 seconds after. So `close` ends the process.
- A page that sends without end: at most 1000 texts and 4 MB wait for the app. The rest is dropped, and one console line says so. A text longer than 1 MB is dropped too.
- Blood has no autorelease pool around its calls, so each C function has one. Without them no closed widget left the memory.

## Tests

| | Needs | Covers |
|---|---|---|
| `webferatu/*_tests.blood` | nothing | Heights, places, theme, document, the list with a written engine |
| `check` | macOS | What we need from the inside of `ui`, widgets far from the screen, selected text, heights, `vh`, messages, refusals, network against a listener of its own, crash, hang, memory, keys, panels against a site of its own and with stores of its own, also in a second start of the program, questions of a page, files and downloads in a folder of its own, what an agent sees of a page and a person pointing at it, an agent acting in it while a person types beside it, pictures: when they are taken, what they tell, that nothing stays, that controls are not grey. No visible window |
| `tools/tree.sh` | macOS of GitHub | What a screen reader finds: the order of Blood, widget and panel, and the names |
| `tools/picture.sh` | each system | The command: what it writes, its exit codes, that it never writes over the page, and an endless page. On macOS that it is no app in the Dock, on the others pages that talk without end, and on Linux all of it without a screen |
| `check FOLDER` | Windows, a free screen | Widgets and panels there, with real input and pictures of the screen: see docs/windows.md |
| `check FOLDER` | Linux, an X server | The same there: see docs/linux.md |
| `check --window` | macOS, a free screen | Slider, wheel, link, dialog, a video. Round corners: only in its pictures, for a person to look at |
| `check --alike` | the same, the web | The picture of a page against the screen with the same page open, pixel by pixel: light, dark, Chart.js, three.js, D3, Tailwind. No color may differ by more than 64 of 255. A page with one other digit must fail. The gate does not run this: run it after a change of `picture.m` |
| `check --panel` | the same | Keys as AppKit gives them, wheel, click, a drag of the corner, a dark window, for a panel beside a widget. Then pointing, with Escape, and an agent that acts while a person types |
| `check --demo` | the same | The demo, with pictures |
| `check --lag` | the same, macOS 14.4 | Records each refresh of its own window: a chat with 30 widgets (`many`), a scroll, a scroll while text streams, a virtual list of 80 rows with 20 widgets, and a drag of the corner with a plain page and with that list. The page and the widget show the same ruler: their distance is read from the picture, in a drag also all four edges. `late` after the part shows that it would see an error: each widget then moves one frame late. With `panel` a live one stands at the right, and a drag also reads its left edge |

Each refusal on the network and of files has a control: the same thing works in a plain web view, or with the option on. Speech has one too: there the question to the person is caught and counted. For a new window, another page, a second answer of a server, the camera and the screen, the check reads the refusal itself. The hidden check replaces three methods of AppKit in its own process, since AppKit gives keys only to a visible window in front. Each part that copies has a clipboard of its own: that of the person is never read or written. The path of a real key is in `check --window`.
