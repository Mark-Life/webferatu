# Panels

What an agent sees and does in a panel: [agent.md](agent.md). A whole example: [examples/beside](../examples/beside/main.blood). What works on which system: [README](../README.md#state).

A panel is a browser page beside your own: your app on `localhost`, or any site. It goes where links lead, and a person stays signed in.

![The demo with a panel beside the chat, light and dark](panel.png)

```blood
let id = web.browse("localhost:3000", webferatu.Panel {})
// in `draw`: fills the place around it
web.fill(mut v, "page", id)
// in `update`
web.go(id, .To { address: s.typed.clone() })       // or .Back, .Forward, .Reload, .Stop
// in your events
.Page => { s.typed = web.page(id).address; r.invalidate(ui.app.MAIN) }
```

Your app draws the address bar, tabs and errors: [chat/browser.blood](../chat/browser.blood) has them, to copy.

| You call | It does |
|---|---|
| `web.browse(address, panel)` | Loads a page. Gives an `Id`. `localhost:3000` and `example.com` are made whole: `http` for this computer, else `https` |
| `web.fill(mut v, key, id)` | Shows it, as large as the place around it. A panel that you do not draw goes on running |
| `web.go(id, how)` | `.To`, `.Back`, `.Forward`, `.Reload`, `.Stop`. `Reload` after an error tries the address that failed. It sends a form again without a question |
| `web.page(id)` | `address`: of the page that is there, or the one you asked for. `title`, `loading`, `back`, `forward`, and `trouble`: why there is no page |
| `web.see(id)` | What an agent needs to know of the page: see [agent.md](agent.md#see-and-point). Gives a ticket |
| `web.pick(id, true)`, `web.picking(id)` | The person points at something in the page: see [agent.md](agent.md#see-and-point) |
| `web.reply(question, answer)`, `web.stop_file(question)` | Answers what the page asks, and stops a download: see [Questions and files](#questions-and-files) |
| `web.act(id, act)`, `web.allow(ticket, yes)`, `web.hands(id, how)` | An agent uses the page: see [agent.md](agent.md#an-agent-acts) |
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

| Event | |
|---|---|
| `Page` | Something in `web.page(id)` is new |
| `Opened { by }` | A click in the panel `by` opened a window. This event has the id of a new panel: draw it, or close it |
| `Closed` | The page closed itself, as a sign-in does when it is done. Its id is gone |
| `Link` | A click on an address that is not of the web, such as `mailto:` |
| `Console` | The console of the page and its errors, also of its frames. And what was refused: a window or a `mailto:` without a click, a file that is not there |
| `Asks { question, by, ask }`, `Settled { question }` | The page asks, and needs no answer any more: see [Questions and files](#questions-and-files) |
| `File { question, load }` | How a download goes |
| `Saw { ticket, sight }`, `Picked { found }` | The answers to `see` and `pick` |
| `Did { ticket, did }`, `Wants { ticket, act, on, site, frame }`, `Taken` | What came of an act, an act that waits for your yes, the person uses the page: see [agent.md](agent.md#an-agent-acts) |
| `Answer`, `Stopped`, `Awake` | As for a widget |

**Keys.** The page gets each key first. A shortcut with Command that it does not use goes to your app, and Escape that it does not use gives the keys back. On macOS Tab goes in and out as in a [widget](widgets.md#what-it-does). So Command and K of your app works, unless the page has one of its own.

**An app in a bundle** can load `http://localhost` only with these lines in its `Info.plist`. A program without a bundle needs nothing:

```xml
<key>NSAppTransportSecurity</key><dict><key>NSAllowsArbitraryLoadsInWebContent</key><true/></dict>
```

## Questions and files

![Four dialogs of the demo: a question of a page, a sign-in, a certificate, a file](ask.png)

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

[chat/ask.blood](../chat/ask.blood) has a dialog for each, to copy. The fields of `ui` have no kind for passwords, so this demo shows what is typed.

### Limits of questions and files

- `run` and `see` wait while an `Alert`, `Confirm`, `Prompt` or `Leave` has no answer. A page that waits so is not told as `Hung`.
- `by` is empty for a page without a site, such as `data:`.
- After `forget`, a panel that is still open keeps the certificates that it got a yes for, until you close it.
- You do not hear which types of files a field wants. A download cannot go on where it was stopped.
- After a no to a sign-in or a certificate you are not asked for it again until the next `go` or click on a link.
- Cookies of another site in a frame stay off, without a question.
- Tried here: the question and the no for the camera, the microphone and the place. Not a real camera or place after a yes.

## Limits

More for [Windows](windows.md#panels) and [Linux](linux.md#panels).

- Before macOS 15 a service worker that stores a crypto key still makes WebKit write into the login keychain: it asks nobody there.
- "Open Link in New Window" does nothing when its menu was open for more than 5 seconds.
- `loading` can stay true after a page went to an address like `vscode:`.
- The store belongs to your app, not to Safari: a person signs in once more. Cookies without an end date are gone when the app ends.
- Passkeys need a right that Apple gives only to browsers. Google may refuse "Sign in with Google" in a view inside an app. Not tried.
- A panel lives in one window. When that closes, the next window loads its address again, without the pages before it.
- No `file:` addresses, full screen video or print.
- Panels use eighteen names of WebKit that Apple does not document: `_callAsyncJavaScript:arguments:inFrame:inContentWorld:withUserGesture:completionHandler:` or `_evaluateJavaScript:asAsyncFunction:withSourceURL:withArguments:forceUserGesture:inFrame:inWorld:completionHandler:`, `_frames:`, `_setResourceLoadDelegate:` with its messages, `_setIgnoresNonWheelEvents:`, `_webProcessIdentifier`, `_features` with `_setEnabled:forFeature:`, `_webCryptoMasterKeyForWebView:completionHandler:` and `_delegate` of a store with `webCryptoMasterKey:`, two that begin with `_webView:requestStorageAccessPanelForDomain:`, `_webView:runBeforeUnloadConfirmPanelWithMessage:initiatedByFrame:completionHandler:`, `_webView:requestGeolocationPermissionForOrigin:initiatedByFrame:decisionHandler:`, `_WKWebsiteDataTypeCredentials`, `_setShouldSuppressFirstResponderChanges:`, `_doAfterProcessingAllPendingMouseEvents:` and `_flushCookiesToDiskWithCompletionHandler:`. Without them a page can write to the clipboard after any script from here, `see` and `pick` do not look into frames, `forget` keeps the sign-ins at servers until your app ends, `act` says `Cannot`, `missing` has fewer addresses, a page hears the mouse move while a person points, or while an agent drags, an endless page may go on after you close it, macOS may ask the person for speech, the screen or the cookies of another site, WebKit puts a key for stored crypto keys into the login keychain, and the newest cookies can be lost when the app ends at once.
