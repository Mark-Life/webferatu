# Webferatu: design

`ui` keeps an empty place in the page. A web view of the system stands there, between the drawing of `ui` and what `ui` draws on top, such as menus and dialogs.

## Parts

```
example, demo ──> chat ──> webferatu ──> ui, ui.app
                            widgets   the list, requests, events
                            fit       heights
                            place     whole pixels, the visible part
                            page      the document around the HTML
                            theme     CSS variables
                            loop      Runner.next with widgets in it
                            engine    THE SEAM
                            native/   WKWebView (macOS), nothing (Linux, Windows)
```

`Engine` is a service of eight functions: open, close, style, tell, run, place, unfocus, next. None waits. Only `Engine.System` and `native` know WebKit. Another engine is another layer of that service; an app picks one in its `provide`. The unit tests do that with an engine that only writes down what it is asked.

## One turn

```
draw and show the frame ──> place the widgets ──> wait for input, update ──> read notes ──> your events
```

- The places come from the frame just drawn, so `Widgets.next` places before it waits. After `Runner.next` it would be one input later.
- `open`, `restyle` and the rest only add to a list. The next `place` sends it. So they can be called in `update`, without an engine.
- A widget with a new height asks for a new frame.
- All places are rounded to whole pixels of the screen, as `ui` does with its own drawing.

## Height

A script in a world of its own watches the page with a `ResizeObserver`. Scripts of the page cannot reach it.

- A doctype is always added: without one, a page is as high as its frame.
- `min-height: 100vh` plus a margin would grow without end. When only our own change of the frame makes the page higher, by the same step, more than three times in a row, it is not followed.
- Until the first height is known, the page stands in a frame of 480 points, cut to the `first` option.

## Mouse and keys

- Up and down goes to the page of `ui`, sideways to the widget if it is wide.
- AppKit asks the views about a shortcut first, then the menu bar, then gives the key to the view. The widget says no to the first for a shortcut of the app, and at the last it notes the key. Blood posts it to its own window. **No event is ever sent a second time to the window or the app**: WebKit does that itself, and two of them would never end. The check counts the depth.
- Escape is always taken by the widget's view, before the page: a page cannot hold the keys.
- When something in `ui` gets the focus, the widget loses the keys.

## What a page can do

The page gets the address `http://webferatu.invalid/`. Nobody can own that name. Without an address, YouTube refuses to play (error 153), and `localStorage` throws. With `https`, WebKit stops requests to `http://localhost`.

The store is in memory, one for each widget. Only `http` and `https` frames may load another page, never the widget itself.

With `network: false` there are four guards, since each alone has holes:

| Guard | Stops |
|---|---|
| Content policy in the document | What the page asks for |
| Block list of WebKit | All loads, also of frames without that policy |
| A proxy where nobody listens | What still gets to the network, such as early connections |
| No WebRTC, no WebTransport | What none of the others see |

If the block list cannot be made, the page is not loaded: `Stopped { why: .Unguarded }`.

`localhost: false` uses a block list for the names and numbers of this computer, and the last guard.

## Broken pages

- Each web view has its own process. When that ends: `Stopped { why: .Crashed }`.
- After a load, a click, a key or a request the page is asked for an answer. None in 5 seconds: `Hung`. `Awake` when it comes later.
- WebKit leaves the process of an endless page running after its view is gone. We measured one processor busy 6 seconds after. So `close` ends the process.
- A page that sends without end: at most 1000 unread notes are kept, texts longer than 1 MB are dropped, with a console line.

## Tests

| | Needs | Covers |
|---|---|---|
| `webferatu/*_tests.blood` | nothing | Heights, places, theme, document, the list with a written engine |
| `check` | macOS | Heights, messages, refusals, network against a listener of its own, crash, hang, keys. No visible window |
| `check --window` | macOS, a free screen | Slider, wheel, link, corners, dialog, a video |
| `check --demo` | the same | The demo, with pictures |

The hidden check replaces three methods of AppKit in its own process, since AppKit gives keys only to a visible window in front. The path of a real key is in `check --window`.
