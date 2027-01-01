# Linux

The widgets run in WebKitGTK 4.1, which most systems have or can install. Your code stays the same. It works on X11 and on Wayland.

![Widgets in the demo on Linux, dark](linux.png)

## What the computer needs

| | Package on Debian and Ubuntu | Without it |
|---|---|---|
| WebKitGTK 4.1 | `libwebkit2gtk-4.1-0` | Each widget says `NotSupported`, and a line in its console tells why |
| `bwrap` | `bubblewrap` | Widgets work, but without the sandbox of WebKit. A line in the console of the first one says so. The same where the system forbids such sandboxes |

To build your app you need nothing more than `ui` needs: no headers of GTK or WebKit.

## What works

| | Linux |
|---|---|
| HTML, `Fit` and the other heights, theme, messages, `run`, console | as on macOS |
| Mouse, keys, links, wheel, round corners, menus and dialogs of `ui` above, copy and paste | as on macOS |
| The list of a `<select>` | drawn inside the page |
| Files, other pages, camera, new windows, downloads, questions like `alert` | refused |
| Print, a field to choose a file or a color | nothing opens, and for the two fields the console says so |
| `network`, `localhost` | as on macOS |
| Crash, hang, `reload`, pages far from the screen end | as on macOS |
| Pictures: `picture`, `picture_of`, the command | `.Stopped { why: .NotSupported }` |
| Panels | `.Stopped { why: .NotSupported }` |
| The text that a person selected, as an event | never comes |

## How

```
your app                                     helper: your program, started a second time
  ui draws the page                            WebKitGTK draws each widget into memory
    a widget is an image in it  <── pixels ──    no window of it is ever on the screen
  ui hears mouse and keys       ── events ──>  the page gets them as from GTK
```

- A widget is an image in the page of `ui`. So it cannot stand beside its place in a scroll, and all that `ui` draws later lies above it.
- The helper is your own program again. It stops before your `main` and ends with the last widget. So your app itself never loads GTK, and a crash there does not reach it.
- `ui` has no door for an input that is not for it. So on Linux `Widgets.next` reads the input of the window first, keeps what is for a widget, and gives the rest to `ui` in the same order.

## Numbers

AMD EPYC 9645, no graphics card: `ui` and WebKit draw with the processor (lavapipe, llvmpipe), in a window of 1200 x 800 on Xvfb. Debian 13, WebKitGTK 2.54.3. 2 or 3 runs of 8 seconds, other work on the machine. 100 % is one core.

| | Processor | New pictures in a second |
|---|---|---|
| No widget, at rest | 0.0 % | |
| 1 widget at rest | 0.6 % | |
| 10 widgets at rest | 1.6 to 2.0 % | |
| `ui` alone, drawing all the time | 23 to 24 % | |
| 1 that moves, 300 x 150 | 93 to 102 %: app 58 to 65, helper 9, page 26 to 28 | 59 |
| 1 that moves, 1100 x 700 | 277 to 335 %: app 151 to 179, helper 14 to 16, page 112 to 140 | 50 to 57 |
| 10 that move, 300 x 150 (1 run) | 501 % | 53 |

| From a move of the mouse to the new color on the screen, 80 moves, 3 runs | Middle | 9 of 10 are under |
|---|---|---|
| A button of `ui` | 5 ms | 12 to 17 ms |
| A box in a widget | 21 to 23 ms | 28 to 42 ms |

Memory: the helper takes about 70 MB once, and each page 110 to 180 MB. Ten pages took about 1.2 GB. That is much more than on macOS.

## Limits

- Chinese, Japanese and other input methods do not work in a widget, nor does dropping something on it.
- A wheel that goes sideways is not heard, as `ui` does not pass it on. Shift and the wheel scrolls sideways.
- `ui` does not say when a key comes up. So for a page each key comes up at once: a game that waits for a held key does not work.
- No list for `<datalist>` and no calendar for a date field. The value can be typed.
- Light or dark, as a page asks for it with `prefers-color-scheme`, is one for all widgets of a window.
- A widget is at most 32000 pixels high.
- `devicePixelRatio` is always 1. Text and shapes are sharp at other scales, a `srcset` image takes the small file.
- While a window waits, it wakes up 10 times a second.
- An event that arrives in the instant between our look and that of `ui` goes to `ui`. In the check, a program that sent a move and a click in the same instant lost a click that way once. It is fixed for that case.
- A real graphics card, touch, pen and screen readers: not tried. Wayland: tried by hand in weston only, with mouse, keys, copy and paste.

## License

WebKitGTK and GTK are under the LGPL 2.1 or later (parts of WebKit under BSD). They are loaded while the program runs, and none of their files is here or in your program. So your own license stays free. If you ship these libraries with your app, you must add their license and source, and the person must be able to put in another version.

## Test

```
webferatu-check FOLDER            all, in a window of an X server, with real mouse and keys. Its pictures go into FOLDER
webferatu-check FOLDER moves      one part: first, messages, heights, hand, system, moves, files, network, localhost, breaks or missing
```

`xvfb-run` and a window manager such as `openbox` are enough, a screen is not needed. All of it passed on Debian 13 (WebKitGTK 2.54.3) and twice on Ubuntu 26.04 (2.52.6).
