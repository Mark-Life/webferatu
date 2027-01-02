# Windows

The widgets and the panels run in WebView2, the browser part that Windows 11 has. Your code stays the same. Your app needs no file of Microsoft beside it: the one of the system is used. If `WebView2Loader.dll` stands beside your program, that is asked first.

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
| Panels: pages, `go`, `zoom`, stores, `forget`, all questions, downloads | as on macOS, but for [these](#panels) |
| `see`, `pick` and `find` on a panel | as on macOS, see [below](#see-pick-and-find) |
| `act`, `hands` and `allow` on a panel | as on macOS, see [below](#an-agent-acts) |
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
- There is one browser process for each of the three ways to reach the network, as the guards are in its command line, for pictures apart from widgets, and one for all panels. In `%LOCALAPPDATA%\webferatu` each has a folder that WebView2 wants. Each widget has a profile in memory of its own.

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
- Each running program has its own, except for panels, and ends it when the program ends. That of a program that was killed ends by itself, or when your program next needs its folder.
- Windows is set to look for the proxy of a company by itself, and Chromium does so again for each page. Until that ends, nothing that the page asks for comes: with 12 pages at once it took up to 26 seconds on a virtual machine. So your program looks once. If there is no proxy to find and none is set, the browser starts with `--no-proxy-server`. Else Chromium does it as always. When the network changes, or somebody sets a proxy in Windows, the next page gets a new browser. A page that is open stays as it is: if it was started without a proxy, it does not use the new one. `reload` it then. A proxy that a company only announces later, in the same network, is found at the next start of your program.
- It ends with its last page. In an app, for widgets, it stays 10 seconds longer, so the next widget does not wait for a new one.
- WebView2 leaves a folder of about 1 MB for each page. The next start of your program removes those of programs that no longer run, also of one that was killed. While an app runs, it removes them now and then.

## Panels

![The demo on Windows with a panel beside the chat: a shop page with six teas](windows-panel.png)

A panel has a browser process and a folder of its own, so nothing that guards a widget holds in it, and the two share no data. Each store is a profile of WebView2 there, with a name made from that of the store. `.Memory` is a private profile.

What differs from macOS:

| | Windows |
|---|---|
| Name of the browser | That of Edge. With `browser` yours stands in its place, after that of Chrome |
| An address that fails | It stays in the list of pages, and what was forward of it is gone. `Back` loads the page before it again |
| `Back` | Skips places that a page made without a click or a key of the person |
| `run` while the page leaves for another site | Waits until that site answers |
| A panel that opens right after the last one of its store has closed | Waits until the browser has let go of the cookies: 0.03 seconds mostly, 2 at most. Without that it sometimes had none |
| `forget` | Empties the store. Its folder stays |
| Camera, microphone, place | After your yes nothing of ours asks the person again. What the settings of Windows do then is not tried |
| Name of a download | A sign that turns letters around becomes `_`, and the ending is that of the server |
| A download that breaks off | `Failed`. Chromium would begin again by itself, without end |
| A camera in a frame | The question names the page around the frame. That page must have allowed it |
| The browser process ends | Each panel says `Stopped`, and a download `Failed`. `Reload` loads the page where the person was. What was before it in `Back` is gone |
| The browser process stands still | The app goes on. If it stops in the middle of a call, the app waits 5 seconds, then that browser is ended. What you ask of a panel gets no answer: after 20 seconds that browser is ended, each panel says `Stopped`, and the next `go` starts a new one |
| Menu of the right button | Back, reload, copy, paste and such. What would open a window of Edge is not in it |

These would open a window of Windows or Edge that your app could not answer, so they are not there or say no: print, passkeys, choosing a file by script, share, payment, USB, Bluetooth, serial, speech recognition, a picture of the screen, a certificate of the person for a server, notifications.

- A panel has nothing in its place until its first page is there. Then `ui` cuts the hole.
- A page gets each key first. A script of ours in a world of its own hears what the page left, and gives it to your app. When a page hangs, your app gets its shortcuts directly.
- The first page of a new store took 6 to 7 seconds in 2 of 520 tries on the machines of GitHub. Perhaps the browser asks the web for something of its own: for widgets that is off, for panels not, as its safety needs it.
- The browser of the panels ends with the last one. To open a panel right after that took 5.5 seconds in 3 of 12 tries, else 0.6.
- Copies of your app that run at the same time share one browser for panels, as they have the same stores. So when it is ended, the panels of the other copy stop too. What a page stored in the last seconds can be lost then, also a sign-in: in 3 of 3 tries a cookie that was 8 seconds old.
- When the network or the proxy changes, panels use the new proxy only after all of them have closed, in all copies of your app. The first panel of a copy that was started with other settings takes about a second more, as it joins the browser of the other copy.
- When your app starts and finds a browser of a former run that stands still, it cannot know it. Each panel says `Stopped` after 20 seconds, until somebody ends that process.
- Not tried: a real camera (the check has one that is made up), a place after a yes, sign-in with the account of Windows, "Sign in with Google", a page with a service worker at `forget`.

### See, pick and find

![A panel on Windows with a blue frame around a green button, where the mouse of the person is](windows-point.png)

- The scripts that read a page are those of macOS, in a world of their own. Its name is a new random number at each start of your app, and Chromium tells the engine which worlds are ours. So a page, a frame or a worker cannot stand in for it.
- The frame around what the person points at is a picture above the page, in the color that Windows has for what is selected. The page does not hear the mouse, and the picture in `Picked` does not show the frame.
- A page in which a frame gives no answer for 4 seconds is `silent`, as on macOS.
- What a worker asks the web for is not waited for by `see`.
- The icon of a site is asked for by the browser, not by the page, so it is not in `missing`.
- `find` goes through the page and then through each frame in it, and then begins again. It starts at the last place that it found.
- Not tried: a page that is made larger with two fingers by a person, other scales than 100 %.

### An agent acts

![A panel on Windows after a click of an agent: its pointer and a frame stand at the button, and the page says that tea was added](windows-act.png)

- The clicks and keys of an agent go to the page through the developer tools of Chromium. So the mouse and the keys of the person stay where they are: who types in your app goes on typing there. For the page they count as those of a person (`isTrusted`).
- `Command` and `Control` are both the Control key, and `Option` is Alt. So `Command+K` from your agent works on both systems.
- `Cannot` also for `Shift+Delete`, `Control+Insert` and `Shift+Insert`, which cut, copy and paste here.
- No key goes on to the browser when the page leaves it, as `Control+P` would.
- What a page opens with a click of the agent, such as the list of a `<select>` or a color window, is stopped. If the page hides it from that guard, its window is closed as soon as it is there, and the act says `Cannot`. The person can see it for a moment.
- While an act runs, the page does not hear the mouse of the person move. A click or a key of the person goes through, and stops the agent.
- Nothing is dragged out of the page while an agent uses it.
- `Hung` comes later than on macOS: a page is asked every 5 seconds. So an act on a page that stands still for less can wait, and then be done.
- Not tried: other keyboards than the American one, a page that is made larger by the fingers of a person, a real screen with a graphics card.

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
webferatu-check FOLDER            all, in a window on the screen, with real mouse and keys. Its pictures go into FOLDER. The parts that need no mouse run beside it in a second program
webferatu-check FOLDER demo       pictures of the demo. Needs the web
webferatu-check FOLDER moves      one part: first, messages, heights, hand, asks, moves, reach, network, localhost, breaks, pictures, alone, panels, astray, stores, questions, panel-keys, beside, point, aim, find, act, hands, rows, drags, leftovers, harm, ends or still
webferatu-check FOLDER demo-panel pictures of the demo with a panel. Needs the web
```
