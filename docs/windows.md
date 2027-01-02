# Windows

The widgets run in WebView2, the browser part that Windows 11 has. Your code stays the same. Your app needs no file of Microsoft beside it: the one of the system is used. If `WebView2Loader.dll` stands beside your program, that is asked first.

![Three widgets in the demo on Windows, dark](windows.png)

## What works

| | Windows |
|---|---|
| HTML, `Fit` and the other heights, theme, messages, `run`, console | as on macOS |
| Mouse, keys, links, wheel, round corners, menus and dialogs of `ui` above | as on macOS |
| Files, other pages, camera, new windows, downloads | refused |
| Print, passkeys, a field or function to choose a file | nothing opens |
| `network`, `localhost` | as on macOS, with guards of Chromium |
| Crash, hang, `reload`, pages far from the screen end | as on macOS, but the place is gray until the page is back |
| Pictures: `picture`, `picture_of`, the command | as on macOS, see [below](#pictures) |
| Panels | `.Stopped { why: .NotSupported }` |
| The text that a person selected, as an event | never comes |

Without WebView2, or when `ui` cannot draw with DirectComposition, a widget says `NotSupported`.

## How

```
what you see
   ^
   |   picture of ui      text, menus, dialogs, and a clear hole for each widget
   |   widgets            WebView2, in the lower of the two picture trees of the window
```

- A window can have two picture trees. `ui` takes the upper one. So the widgets go into the lower one, and the hole is `Style.vibrancy`, which `ui` cuts with round corners and in a scroll area. What `ui` draws later lies above by itself.
- A page below cannot see what your app paints behind it. So the nearest solid `bg` around the widget becomes the background of the page. A gradient or a picture behind a widget is not seen through it.
- Widgets are only pictures there. So the window of Blood hears the mouse, and the engine gives it to the page, except where a layer of `ui` lies above.
- There is one browser process for each of the three ways to reach the network, as the guards are in its command line, and for pictures apart from widgets. In `%LOCALAPPDATA%\webferatu` each has a folder that WebView2 wants. Each widget has a profile in memory of its own.

## Pictures

![A picture that the command made on Windows: a chart of Chart.js in a card of Tailwind, dark](windows-picture.png)

- A page for a picture is in a window that is never opened and stands far off the screen. It has the same guards as a widget, and it needs no window of your app.
- What the page asks the web for comes from the developer tools of Chromium, also for frames and workers. They tell when a page gives up a request itself. So such a page is ready early here, while on macOS it takes all of `within`.
- `within` counts from the moment when the page begins to load. The first start of WebView2 comes before that and can take many seconds. If it takes more than 60, the answer is `Stopped`.
- After the page has answered, the picture itself may take 15 seconds, as a large one is slow without a graphics card. An endless script still ends 2 seconds after `within`.
- `picture_of` shows the widget on the color that your app has behind it.
- An answer that the page does not read, as in `fetch(u).then(r => r.ok)`, or a long sound has no end for Chromium. It counts as over when nothing more came for 1 second, or 3 if its length is not known.
- A page that logs or asks the web without a pause for 2 seconds is ended: the answer is `Stopped`, with `Hung`, and the page says "the page talks without end" in `errors`. Its browser ends too, as it would keep the next page waiting. Another picture that your app takes at that moment can answer `Crashed`. Widgets feel nothing: pictures have a browser of their own.
- If a browser gives no page in 10 seconds, another one is asked.
- Without a desktop, as in a service of Windows, the answer is `NotSupported`.
- Not waited for: what comes by a `SharedWorker` or a WebSocket. Such a page can be `Ready` before its data is there.
- The command on a virtual machine without a graphics card: 1.3 to 1.6 seconds for a simple page in 30 calls, 2.3 to 2.8 for the chart above in 3.

## The browser

- It is started with `--disable-background-networking --disable-component-update`: it loads no parts or lists of its own. With that on, 7 of 30 starts took 5 seconds more, without it 0 of 30.
- Each running program has its own, and ends it when the program ends. That of a program that was killed ends by itself, or when your program next needs its folder.
- Windows is set to look for the proxy of a company by itself, and Chromium does so again for each page. Until that ends, nothing that the page asks for comes: with 12 pages at once it took up to 26 seconds on a virtual machine. So your program looks once. If there is no proxy to find and none is set, the browser starts with `--no-proxy-server`. Else Chromium does it as always. When the network changes, or somebody sets a proxy in Windows, the next page gets a new browser. A page that is open stays as it is: if it was started without a proxy, it does not use the new one. `reload` it then. A proxy that a company only announces later, in the same network, is found at the next start of your program.
- It ends with its last page. In an app it stays 10 seconds longer, so the next widget does not wait for a new one.
- WebView2 leaves a folder of about 1 MB for each page. The next start of your program removes those of programs that no longer run, also of one that was killed. While an app runs, it removes them now and then.

## Limits

- The widget and the picture of `ui` are sent one after the other, and nothing ties the two. So in a scroll a widget can stand beside its place for a moment. On a virtual machine without a graphics card: in about 1 of 4 pictures of the screen, by at most 46 pixels. Not tried on a real one. Two cures were tried there, 3 runs each. To wait for the screen first (`DwmFlush`): 5 of 203 pictures, but each frame takes 47 ms in place of 32. To send just before the screen refreshes: 36 of 193 against 66 of 248 without, too little to keep.
- While you drag the edge of the window, the old picture stays until you let go.
- Our script runs in the same world as those of the page. A page with bad intent can send false heights and messages, and look ready for its picture too early. It can do no more with that than in its own place.
- `location = ...` and `reload()` in a page are stopped before a request goes out. A page with bad intent can get around that. Then it still does not leave, but the server hears of it, as with `fetch`. With `network: false` nothing goes out.
- A page that is high by `100vh` can get a wrong height. Use `Fixed` for it.
- A page that sends without end: your app keeps only the last height, the answers that it waits for, and 4 MB of the rest. But WebView2 has a queue of its own before that: with a million messages the app went from 100 to 493 MB for a moment.
- The engine asks the installed runtime for WebView2 directly. That function is not in the documents of Microsoft, and an update could change it. Put `WebView2Loader.dll` beside your program to go the documented way.
- If more than 256 widgets wait for the first start of WebView2, the others stay empty.
- No context menu. Screen readers, touch, pen, input of Chinese or Japanese, other scales than 100 % and ARM: not tried.

## Test

```
webferatu-check FOLDER            all, in a window on the screen, with real mouse and keys. Its pictures go into FOLDER
webferatu-check FOLDER demo       pictures of the demo. Needs the web
webferatu-check FOLDER moves      one part: first, messages, heights, hand, asks, moves, reach, network, localhost, breaks, pictures or missing
```
