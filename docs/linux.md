# Linux

The widgets and the panels run in WebKitGTK 4.1, which most systems have or can install. Your code stays the same. It works on X11 and on Wayland.

![Widgets in the demo on Linux, dark](linux.png)

## What the computer needs

| | Package on Debian and Ubuntu | Without it |
|---|---|---|
| WebKitGTK 4.1, version 2.42 or later | `libwebkit2gtk-4.1-0` | Each widget says `NotSupported`, and a line in its console tells why |
| The codecs of GStreamer | `gstreamer1.0-plugins-good` and its like | Some video and sound does not play, and a page gets no camera |
| `/usr/bin/bwrap` | `bubblewrap` | Widgets and panels work, but without the sandbox of WebKit: see [Security](#security) |

To build your app you need nothing more than `ui` needs: no headers of GTK or WebKit. But `ui` needs headers of its own, on Debian and Ubuntu `libwayland-dev libxcb1-dev libxkbcommon-dev libfreetype-dev libharfbuzz-dev libfontconfig-dev libdbus-1-dev`. Without them the build is fine, but no window opens, and the program prints the same line without end.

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
| Pictures: `picture`, `picture_of`, the command | as on macOS, also on a server without a screen: see [Pictures](#pictures) |
| Video and sound | As on macOS: in a panel sound plays only after a click |
| Panels: pages, `go`, `zoom`, stores, `forget`, all questions, downloads, new windows | as on macOS, but for [these](#panels) |
| `see`, `pick`, `act`, `hands`, `allow` and `find` on a panel | as on macOS, but for [these](#an-agent-in-a-panel) |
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

## Pictures

![A picture that the command made on Linux, without a screen: a chart of Chart.js in a card of Tailwind, dark](linux-picture.png)

- **No screen is needed.** GTK does not start without one, so the helper brings a small one that exists only in its memory. An agent on a server needs no `Xvfb`. Where a screen is there, it is used: then a picture has the same letters as the widgets on it. No window is ever opened.
- A page for a picture has the same guards as a widget, in a helper of its own: one for light pages, one for dark ones.
- Ready is the same as on macOS: see [pictures.md](pictures.md). But here WebKit tells the end of each request, also of one that the page gave up. So such a page does not take all of `within`.
- A page that talks, asks the web or counts without end does not take away `within`. The answer comes about 2 seconds after it. A picture of a very large page can take up to 15 seconds more, and a page that does not even start is given up after 60.
- `picture_of` shows the widget on the `background` of its theme. One that lost its page far from the screen gets it again for that.
- A page for a picture cannot touch the clipboard. A widget can copy only within 5 seconds after a click or a key in a widget of that window: a script or a picture of the app gives it no way.
- Large pictures take memory while they are made: five at once of 4000 x 6200 points, the most there is, took 1.5 GB in the helper.
- What a guard stops is not always in `missing`: an image is, a `fetch` is not. The script gets its `TypeError`.
- The first picture needs a folder that it can write to, `$XDG_CACHE_HOME` or `~/.cache`. Without one it ends with `Unguarded`, and `errors` says so.

| One call of the command, 5 each, without a screen | Seconds | MB, all processes |
|---|---|---|
| A simple page | 1.3 to 1.4 | 292 to 304 |
| A chart with Chart.js from the web | 2.4 to 2.6 | 350 to 360 |

Same computer as in [Numbers](#numbers). About 0.5 seconds of it are the time that a page must stand still.

## Panels

![The demo on Linux with a panel beside the chat: a shop page with six teas](linux-panel.png)

All panels of your app run in one helper process of their own, apart from those of the widgets. So nothing that guards a widget holds in it, and the two share no data and no process.

- **Stores.** A named store is a folder on disk: `$XDG_DATA_HOME/webferatu/PROGRAM/panels/NAME`, or below `~/.local/share`. `PROGRAM` is the name of the file when your app started, so an update may replace it. Only the user can read it. Cookies lie there without a cipher, as the system has no place for a key that is always there. `.Memory` writes nothing.
- Two running programs whose files have the same name share their stores. Give each its own name for the store, if that is not what you want.
- A sign-in box of a server and cookies without an end date are kept as long as the helper runs: until your app ends when a named store was used, else 10 seconds after the last panel has closed.
- **No answer is a no.** Nothing of GTK or the system ever asks the person: no file window, no print, no notification.

What differs from macOS:

| | Linux |
|---|---|
| Dialogs of a frame | `alert`, `confirm` and `prompt` of a frame of another site, or in a sandbox without `allow-same-origin`, get a no at once, and the console says so. WebKit does not tell which frame asks, and the question would name the page |
| Who asks for a file, a camera, the place | The question names the page, also when a frame in it asks. A download of `blob:` names the frame that made it. For camera and place the page must have allowed that frame |
| A page of `about:blank` or `data:` | Gets a no to all it asks, as nobody can say whose it is. Also a new window in which its opener only writes, as an ad can open one: there `alert`, `confirm`, `prompt`, a file, the camera and the place get a no. A page with an address of its own asks as usual |
| `Files` with `folders` | Never: a page that wants a folder is asked about as one that wants files |
| A yes to the camera or the place | Holds until the page is left, as WebKit remembers it |
| A yes to a bad certificate | For that computer, in that store, until the helper ends. An image or script from another computer with a bad one just fails. After a no, WebKit sometimes cuts off the next try by itself: then we try again, at most 5 times |
| Letters of a name or password outside ASCII, in a sign-in box | Sent as Latin 1, not as UTF-8. Some servers refuse them |
| Name of a download | A page that is saved gets the ending `.html`. A sign that turns letters around becomes `_`. When the server names another kind than the ending says, newer versions of WebKit change the ending |
| A file from the web | Has no mark that says so, as the system knows none |
| Light or dark | That of the system, one for all panels |
| Menu of the right button, drag and drop in a page | None for the person, but for what the page itself makes of the mouse |
| Console of a page that has opened another | A line of a frame can be told for the other one of the two |
| The helper ends | Each panel says `Stopped`, and a download `Failed`. `Reload` loads the page where the person was. What was before it in `Back` is gone |
| The process that loads from the web ends | A download is `Failed`, or its question is over: `Settled`. Pages load again |
| A page hangs | Shortcuts go to your app only after `Stopped { why: .Hung }`, up to 9 seconds later |
| The helper stands still | The app goes on. After 25 seconds it is ended, and each panel says `Stopped` |

Not tried: a real camera (the check has one that WebKit makes up), a place after a yes, passkeys, "Sign in with Google".

## An agent in a panel

![An agent has used a page in the demo on Linux: its pointer stands at the last of three steps, a choice](linux-agent.png)

All of [agent.md](agent.md) holds here too. What differs from macOS:

| | Linux |
|---|---|
| Keys of `Key` | `Command` and `Control` are both Control, `Option` is Alt. `Home` and `End` move the cursor in a field |
| Copy, cut and paste by `Key` | `Cannot`, also for `Shift+Delete` |
| `RightClick` on something without a menu of its own | `Cannot`, as on macOS. The person gets no menu there either |
| `Drag` of what the browser itself drags | The page gets all its events from here, `dragstart` too, so `isTrusted` is false. The person cannot drag such things |
| `Choose` in a frame | The page in the frame does not take it for a click |
| `source` of `pick` | Only in the page itself and in frames of its own site |
| The frame and the pointer of the agent | Are drawn by the helper above the picture of the page. They are not in the `png` of `see` |
| `NotReady` for a page that hangs | As on macOS. That it hangs, `Stopped` says up to 9 seconds later |

How: a script of ours waits in each frame, in a world that no page can reach. The helper gives it one question at a time. The mouse and the keys of the agent go straight to the page as events of GTK, so those of the person stay where they are.

## Security

- **For panels the sandbox matters most**, as they show pages of others with the sign-ins of the person. With `bwrap`, the process of a page sees neither the documents of the user nor the cookies. But on X11 it has a way to the screen, as each program there has: one that breaks WebKit could look at other windows. Wayland does not let it. Without it a panel opens all the same, with the line below in its console. A page that breaks WebKit itself can then read all that the user can, the stores too. An app that does not want that looks for `/usr/bin/bwrap` first.

- **Without `bwrap` there is no sandbox.** Widgets go on, and the console of the first one gets this line: `webferatu: this system has no bwrap that works, so pages run without the sandbox of WebKit`. For panels it says `pages of the web`. A page still cannot read files or leave its place. But one that breaks WebKit itself can then do all that the user can. Some systems forbid such sandboxes even when `bwrap` is installed: this is tried once, and the same line comes.
- The helper gets only the part of your app's environment that GTK, WebKit and the drivers need: the screen, `HOME`, `PATH`, language, fonts, proxy and the like. So an API key there does not reach the pages. An address of a proxy with a password in it does.
- `localhost: false` also covers the names that `/etc/hosts` gives to this computer, such as `ip6-localhost`, `localhost.localdomain`, and its own name.
- The widgets of a window share their network processes: WebKit starts two, with any number of widgets. What a page stores is its own, in memory only.
- A page that talks faster than it can be read has to wait. After about 16 million letters that the helper has not read yet, more words to the console or the app are lost until it has. Of what it saves only the newest counts, so that may come late, but it comes, unless the helper ends first.
- A page can go around that and speak to the door of our script itself. It is ended when more than 1 GB of talk lies unread in the helper, pictures not counted: `Stopped { why: .Crashed }`, and an error in its console. When many do that, they are ended one after the other, and for a second or two the helper can need 2 to 3 GB. If nothing of such a page is read at all, we cannot tell which one it is. Then, above 3 GB and the room for pictures, the helper ends, and all widgets of the window are told `Crashed`. A page that says much, but not more than can be read, goes on beside it.
- A helper that stands still for 25 seconds is ended too, and its widgets are told `Crashed`, with a line that says why. With `WEBFERATU_LOUD` in the environment it is left alone, for a debugger.

## Numbers

AMD EPYC 9645, no graphics card: `ui` and WebKit draw with the processor (lavapipe, llvmpipe), in a window of 1200 x 800 on Xvfb. Debian 13, WebKitGTK 2.54.3. 2 or 3 runs of 8 seconds, other work on the machine. 100 % is one core.

| | Processor | New pictures in a second |
|---|---|---|
| 1 widget at rest | 0.2 to 0.6 % | |
| 10 widgets at rest | 1.5 to 2 % | |
| 1 that moves, 300 x 150 | 90 to 104 % | 58 to 60 |
| 1 that moves, 1100 x 700 | 227 to 298 % | 44 to 55 |
| 1 that moves, just out of sight | 1 % | |

Where it goes, for the small one that moves:

| | Of one core |
|---|---|
| `ui` draws the whole window again, in software | 46 to 50 % |
| WebKit puts the page together, in software | about 24 % |
| `ui`, its own thread | 14 to 15 % |
| The helper copies the picture | 7 to 9 % |
| The picture goes to the screen | 6 to 8 % |

`ui` alone, with one text that changes as often, takes 72 %. So the widget is not what costs most. A graphics card would take over the first two lines: about 30 % would stay. That is a calculation, not a measurement.

| From a move of the mouse to the new color on the screen, 80 moves in each run | Middle | 9 of 10 are under |
|---|---|---|
| A button of `ui` | 5 to 6 ms | 12 to 17 ms |
| A box in a widget | 21 to 27 ms | 28 to 42 ms |

A long page of text that scrolls in a panel, 60 steps of the wheel in a second, 3 runs of 8 seconds, 2 for the whole window:

| | Processor | New pictures in a second | From the wheel to the new picture, middle |
|---|---|---|---|
| A panel over half the window, a chat beside it | 231 to 255 % | 47 to 54 | 28 ms |
| A panel over the whole window | 328 to 339 % | 47 to 52 | 28 to 40 ms |
| The browser of WebKitGTK itself (`MiniBrowser`), 1024 x 768 | 174 to 192 % | 52 to 54 | 27 to 28 ms |
| The half panel at rest | 0 to 1 % | | |

So it can be used without a graphics card: it scrolls about as well as that browser does here, for about 65 % of a core more. Most of that is `ui`, which draws the window in software.

Memory, shared parts counted once:

| | MB |
|---|---|
| The helper | 62 to 92 |
| The network processes, for all widgets | 46 to 60 |
| The process of a page | 83 to 145 |
| One panel with that long page: app, helper, network and page | 385 to 413 |
| 10 pages with text, with the network process | 889 to 934 |

Each page is a process of its own, as on macOS, so a broken one does not touch the others. On macOS such a process takes about 20 MB. Only the pages near the screen run, and no more than 10 when those near the screen are fewer: `web.keep_loaded(4)` ends the far ones sooner.

## Limits

- Chinese, Japanese and other input methods do not work in a widget, nor does dropping something on it.
- A wheel that goes sideways is not heard, as `ui` does not pass it on. Shift and the wheel scrolls sideways.
- `ui` does not say when a key comes up. So for a page each key comes up at once: a game that waits for a held key does not work.
- No list for `<datalist>` and no calendar for a date field. The value can be typed.
- Light or dark, as a page asks for it with `prefers-color-scheme`, is one for all widgets of a window.
- A widget is at most 32000 pixels high.
- `devicePixelRatio` is always 1. Text and shapes are sharp at other scales, a `srcset` image takes the small file.
- While a window waits, it wakes up 10 times a second.
- A real graphics card, touch, pen and screen readers: not tried. Wayland: tried by hand in weston only, with mouse, keys, copy and paste.

## License

WebKitGTK and GTK are under the LGPL 2.1 or later (parts of WebKit under BSD). They are loaded while the program runs, and none of their files is here or in your program. So your own license stays free. If you ship these libraries with your app, you must add their license and source, the person must be able to put in another version, and your terms may not forbid to take the app apart for that. WebKitGTK brings more libraries, such as GStreamer, ICU and libsoup: each has a license of its own. This is no legal advice.

## Test

```
webferatu-check FOLDER            all, in a window of an X server, with real mouse and keys. Its pictures go into FOLDER
webferatu-check FOLDER moves      one part: first, messages, heights, hand, system, moves, files, network, localhost, breaks, spellings, ends, clicks, copies, unseen, heavy, secrets, apart, still, pictures, floods, busy, panels, astray, stores, questions, panel-keys, beside, harm, tricks, replaced, clipboard, point, aim, act, hands, rows, drags or leftovers
webferatu-check FOLDER demo-panel pictures of the demo with a panel
```

`tools/linux.sh PROGRAM` runs all the parts with `xvfb-run`, without a screen and without a window manager (`openbox` swallows some quick clicks). The gate on GitHub does so too. `tools/picture.sh PROGRAM` tries the command, without any screen. All of it passed on Debian 13 (WebKitGTK 2.54.3) and on Ubuntu 26.04 (2.52.6).
