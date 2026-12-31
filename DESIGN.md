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
- When the window closes, the widgets wait. In the next window they are loaded again.
- `open`, `restyle` and the rest only add to a list. The next `place` sends it. So they can be called in `update`, without an engine.
- A widget with a new height asks for a new frame.
- All places are rounded to whole pixels of the screen, as `ui` does with its own drawing.

## Height

A script in a world of its own watches the page with a `ResizeObserver`. Scripts of the page cannot reach it.

The height of the page is the height of our frame, and the frame is the window of the page. So a page that measures itself by its window would chase itself. Two things stop that:

- `vh` does not follow the frame. It is always 480 points, or the fixed height.
- What else follows the window (`dvh`, `height: 100%`, media queries) changes in the same turn as the `resize` event, so the script can tell it from a change of the page itself. A script that waits a moment after `resize`, as many do for a canvas, is known by its size: each time as much larger than the window as before. It passes on three such changes in a row at once and two more after a rest of 0.4 seconds. If the page would be cut, one more. Then it waits for a change of the page itself.

A page that grows without end by itself is followed up to the maximum. So is one that answers `resize` later than 1.5 seconds, or each time with another amount.

A doctype is always added: without one, a page is as high as its frame. Until the first height is known, the frame is 480 points, cut to the `first` option. A height of 0 does not count: pages have it while their scripts load, and 3D libraries then ask for the height of the window.

A widget off the screen has its width too, so it has its height before it is seen.

## Mouse and keys

- Up and down goes to the page of `ui`, sideways to the widget if it is wide.
- AppKit asks the views about a shortcut first, then the menu bar, then gives the key to the view. The widget says no to the first for a shortcut of the app, and at the last it notes the key. Blood posts it to its own window. **No event is ever sent a second time to the window or the app**: WebKit does that itself, and two of them would never end. The check counts the depth.
- Escape is always taken by the widget's view, before the page: a page cannot hold the keys.
- When something in `ui` gets the focus, the widget loses the keys.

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

For speech recognition and a picture of the screen macOS would ask the person, before any delegate of ours could say no. So a script takes both away at the start of the page and of each frame. Camera and microphone are refused by the delegate.

The store is in memory, one for each widget. Only `http` and `https` frames may load another page, never the widget itself.

With `network: false` there are four guards. The check proves that nothing comes through all four, not that each one is needed:

| Guard | Stops |
|---|---|
| Content policy in the document | What the page asks for |
| Block list of WebKit | All loads, also of frames without that policy |
| A proxy where nobody listens | What still gets to the network, such as early connections |
| No WebRTC, no WebTransport | What none of the others see |

If a block list cannot be made, the page is not loaded: `Stopped { why: .Unguarded }`.

`localhost: false` uses a block list for the names and numbers of this computer, and the last guard.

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
| `check` | macOS | Heights, `vh`, messages, refusals, network against a listener of its own, crash, hang, memory, keys. No visible window |
| `check --window` | macOS, a free screen | Slider, wheel, link, dialog, a video. Round corners: only in its pictures, for a person to look at |
| `check --demo` | the same | The demo, with pictures |

Each refusal on the network and of files has a control: the same thing works in a plain web view, or with the option on. Speech has one too: there the question to the person is caught and counted. For a new window, another page, a second answer of a server, the camera and the screen, the check reads the refusal itself. The hidden check replaces three methods of AppKit in its own process, since AppKit gives keys only to a visible window in front. The keys part has a clipboard of its own: that of the person is never read or written. The path of a real key is in `check --window`.
