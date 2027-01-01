# Windows

The widgets run in WebView2, the browser part that Windows 11 has. Your code stays the same. Your app needs no file of Microsoft beside it: the one of the system is used. If `WebView2Loader.dll` stands beside your program, that is asked first.

![Three widgets in the demo on Windows, dark](windows.png)

## What works

| | Windows |
|---|---|
| HTML, `Fit` and the other heights, theme, messages, `run`, console | as on macOS |
| Mouse, keys, links, wheel, round corners, menus and dialogs of `ui` above | as on macOS |
| Files, other pages, camera, new windows | refused |
| `network`, `localhost` | as on macOS, with guards of Chromium |
| Crash, hang, `reload`, pages far from the screen end | as on macOS, but the place is gray until the page is back |
| Pictures: `picture`, `picture_of`, the command | `.Stopped { why: .NotSupported }` |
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
- There is one browser process for each of the three ways to reach the network, as the guards are in its command line. In `%LOCALAPPDATA%\webferatu` each has a folder that WebView2 wants. Each widget has a profile in memory of its own.

## Limits

- The widget and the picture of `ui` are sent one after the other. In a scroll a widget can stand beside its place for a moment. On a virtual machine without a graphics card: in 85 of 333 pictures of the screen, by at most 45 pixels (5 runs, 9 to 29 pictures in each, Windows Server 2025). Not tried on a real one.
- While you drag the edge of the window, the old picture stays until you let go.
- Our script runs in the same world as those of the page. A page with bad intent can send false heights and messages. It can do no more with that than in its own place.
- `location = ...` in a page does not leave the page. But WebView2 refuses it only after the request is out, so that server hears of it. With `network: false` nothing goes out.
- A page that is high by `100vh` can get a wrong height. Use `Fixed` for it.
- No context menu. Downloads, screen readers, touch, pen, input of Chinese or Japanese, other scales than 100 % and ARM: not tried.

## Test

```
webferatu-check FOLDER            all, in a window on the screen, with real mouse and keys. Its pictures go into FOLDER
webferatu-check FOLDER demo       pictures of the demo. Needs the web
webferatu-check FOLDER moves      one part: first, messages, heights, hand, moves, reach, network, localhost, breaks or missing
```
