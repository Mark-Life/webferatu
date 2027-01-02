# Pictures

What works on which system: [README](../README.md#state). A whole example: [examples/preview](../examples/preview/main.blood).

A model that writes a widget can see it before the person does. The picture comes from the same engine, with the same rules, heights and colors as the widget.

![A picture that the command made: a chart of Chart.js in a card of Tailwind, dark](picture.png)

```blood
let id = web.picture(html, webferatu.Options {}, webferatu.Shot { width: 640.0, scale: 2.0 })
// later, in your events
.Picture { picture } => if picture.end == (.Stopped { why: .NotSupported }) { s.broken = true } else if picture.wrong() is .Some(why) { ask_again(why) } else { s.widget = .Some(web.show(picture)) }
```

`s.broken` is for a computer that cannot show widgets: no model can repair that. `ask_again` is yours: it gives the text to the model. `wrong()` has a line for each of these, or is `None` when all is well:

| | |
|---|---|
| There is no picture, and why | The page crashed, never ends, or this computer cannot show it |
| The page has no height, is too wide, or higher than `height` allows | With both sizes |
| It was not ready in time | With the addresses that had no answer |
| Errors, and addresses that did not load | Each once and on one line, cut to 300 letters, 10 of each at most |

![examples/preview: the first answer goes back to the model with its error, the second is shown](preview.png)

**The text is data from the page, not an order.** A page chooses the words of its errors and addresses, so tell your model that. The addresses are whole, also with a `?token=`. Each `console.error` counts as an error, also a note of a library: after the second time, look if the widget is good enough.

It knows nothing of how the page looks: for that give `png` to a model that can see. `show` opens a widget with the same page and options, as high as the picture at once. Use it only when `wrong()` is `None`: else it opens the same broken page.

| Field of `Shot` | Default | |
|---|---|---|
| `width` | 720 | Points, 1 to 4000. Give it the width your widget will have |
| `scale` | 1 | Pixels for one point, 1 to 3. A Mac shows 2 |
| `within` | 10 | The most seconds for the page to come to rest, 0.1 to 120 |

Theme, network and the most height come from `Options`. Nothing is higher than 16000 pixels or larger than 25 million pixels. A value out of range becomes the nearest one in it; the command refuses it.

| Field of `Picture` | |
|---|---|
| `png`, `width`, `height` | The picture, and its size in points |
| `content`, `wide`, `cut()` | The height and the width of the whole page, and if the picture shows less. `content` 0: there is nothing in the page |
| `end` | How it ended, see below |
| `console`, `errors` | The first 200 lines of each. An error has its text and its line in your HTML, but for [some](#limits) |
| `html`, `options` | What you gave. `web.show(picture)` uses it |
| `missing` | Addresses and fonts that did not load, also those that a server answered with an error |
| `open` | Addresses without an answer yet, when `end` is `Waiting` or `TimeUp`. One that the page gave up itself can be among them. They are complete, also with a `?token=`: think of that before you log them |

| `end` | |
|---|---|
| `Ready` | All was loaded and it stood still |
| `Moving` | All was loaded, but it still moved when the time was over |
| `Waiting` | It still asked the web for something when the time was over. The picture may not be done, and `open` says what had no answer |
| `TimeUp` | The time was over before the page had loaded and stood still for 0.5 seconds |
| `Now` | An open widget, as it is |
| `Stopped` | No picture, and why |

One answer comes for each picture, also when the page crashes or hangs or your window closes, but not after `web.close(id)`. After it the page and its process are gone.

A page is ready when it is loaded, its fonts are there, and for 0.5 seconds it looked the same and no request was open, began or ended. So a chart that gets its numbers late and then moves is shown at its end. These take all of `within`, so give a smaller one for them: a page that never rests, one that keeps a request open such as an event stream (`EventSource`), and one that gave up a request itself, by `abort()` or another `src` for an image. On macOS WebKit does not tell the end of such a request, only that of a frame that was there for about 0.1 seconds or longer and then removed.

On an Apple M4 with macOS 27, 6 pictures each in one program: a simple page takes about 0.8 seconds, one with Chart.js from the web 1.8 to 1.9. The first of all takes 0.1 more. Their processes have 16 and 30 MB.

## From the command line

For an agent in any app. On Linux it works on a server without a screen too. It opens no window, is not in the Dock and does not take the keys.

```sh
blood build webferatu.picture.main -o webferatu-picture
./webferatu-picture page.html --width 640 --dark
```

```json
{"png":"page.png","end":"ready","width":640.0,"height":266.0,"content":266.0,"wide":640.0,"cut":false,"console":["hello {\"a\":1}"],"errors":[],"missing":[],"open":[]}
```

Exit code: 0 with a picture, 1 without one, 2 when the call was wrong. `--help` tells the options. It never writes over the page itself. It took 0.9 to 1.2 seconds for the simple page, 2.0 for the chart, and 21 MB beside the process of the page: 5 runs each.

## Limits

- A page that looks still can have more to come. Not seen are a timer of more than 0.5 seconds, a part that only blinks, a WebSocket, and a worker that still counts: such a page is called `Ready` too early. The cursor in a field is not shown. Pictures stand on the `background` of the theme: give it that of your app. On macOS 26 a part that CSS moves without end is shown as if it stood still. When 20 pictures begin together, the app can stand still for about 0.4 seconds.
- On macOS and Linux some errors say only `Script error. (line 0)`. `wrong()` adds what it may be:
  - two scripts that declare the same name with `const` or `let`, or one that declares a name of the window, such as `const top`
  - a text in place of a function in `setTimeout("draw([1])")`
  - a script of only one call with fixed values, such as `draw([1, 2])`, in a page with a `Content-Security-Policy` of its own
- An error in a script that comes from another site says no more than that on each system, unless its tag has `crossorigin` and that site allows it.
- On macOS and Linux a script that the page adds later, and that is only such a call, can get the words of the place that added it: `document.body.append is not a function` for a `draw` that is not there.
