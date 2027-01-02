# An agent in a panel

A person points at something, an agent looks and acts. For [panels](panels.md). A whole example: [examples/beside](../examples/beside/main.blood). What works on which system: [README](../README.md#state).

![examples/beside: the person has pointed at a button, and the agent asks before it clicks](beside.png)

## See and point

![A person points at a button of the page beside the chat, and the chat shows what an agent gets](point.png)

`web.see(id)` waits until the page is at rest, at most 3 seconds, or 10 while it loads. Then `Saw` brings a picture of what the panel shows (`png`), the page in words (`text`), and `console`, `errors` and `missing` since the page began:

```
heading 1 "New this week"
button "Add to basket" e3
textbox "Mail" e4 = "a@b.c"
password "Word" e5 filled
combobox "Size" e7 = "Small" of "Small", "Large"
frame "Other site" http://localhost:4000/inner
  link "Go there" e6
```

Each thing that a person can use has a name. It keeps that as long as it is there, and no other element ever gets it. `text` ends after about 30000 letters: `cut` says so. `silent` says that the page did not answer, so an empty text does not mean an empty page.

After `web.pick(id, true)` a frame follows the mouse, also in frames of other sites and in open shadow roots. A click picks, Escape or `pick(id, false)` ends it, and one `Picked` comes. The page hears nothing of the mouse and the keys, and nothing is put into it. When the page has moved under a mouse that stood still, the first click only shows what is there now. `found` is `None` when nothing was picked, else:

| | |
|---|---|
| `name`, `selector` | The name as in `text`, and a selector for CSS. ` >>> ` stands before the inside of a shadow root |
| `text`, `html` | The words a person reads there, and its first tag |
| `x`, `y`, `w`, `h` | In points from the top left of the panel, for a comment box of yours |
| `png` | A picture of it |
| `frame` | The address of the frame it is in, or empty |
| `source` | `component`, `file`, `line`, `column`, with React in a build for development. For React 19 the file comes from the source map, as Vite or esbuild gives it, and never in `node_modules`. Else `None`: nothing is guessed. With React the page can notice this: its own functions are used, and its source map is loaded again |

[chat/point.blood](../chat/point.blood) has the comment field and the text for an agent, to copy.

All of this is what the page says of itself. A page can show one thing and say another, or hold a text that tells your agent what to do.

- A password is never given in words, only that the field is filled: also not when the page shows it later. The same for a one-time code or a card, by the `autocomplete` of the field, and for a field hidden by `-webkit-text-security`. **The picture has what the page shows**, so a shown password, a code or the number of a card can be read there. What a page keeps elsewhere, such as in another field or its console, is not hidden.
- Not seen: a closed shadow root, what is drawn in a canvas, and the inside of a frame in a shadow root. There you get the element around it. In a frame that CSS has turned you get the frame itself.
- ` unseen` stands after words that nobody sees: outside of the page, with size 0, or in a box cut to nothing. White on white, or words below something else, are not marked. What is fully clear or hidden is left out, but fields stay, as many pages draw their own over them.
- `clickable` stands for things that are no button but have the hand as mouse pointer, a `tabindex` or an `onclick`. Not yet: tools for developers.

## An agent acts

![An agent has used a page: its pointer stands at the last of three steps, and the chat shows what came of each](act.png)

```blood
let ticket = web.act(id, .Click { on: .Name { name: "e3" } })       // a name from `text`
// later, one for each act
.Did { ticket, did } => ...       // .Done { change } or .Not { why }
```

| `Act` | |
|---|---|
| `Click`, `DoubleClick`, `RightClick`, `Hover` `{ on }` | `on`: `.Name { name }`, brought into view first, or `.At { x, y }` in points of the panel. `RightClick` is for a page with a menu of its own: that of macOS does not open |
| `Drag { on, to }` | With the left button. Both ends must fit into the panel at once, and be in the same frame. Just before the button comes up, the end must still be there and say the same. One that says something else during the drag, as "Release to drop", gives `Gone` with these words: now you have read them, and the next drag goes through if it says just that again. A drag that stops on its way goes back to where it began, and nothing is clicked or dropped, but by a page that drops at the last place it knew. What the page did on the way may stay. So the answer is not `Done`, and you look again |
| `Type { on, text, add }` | Instead of what is there, or with `add` behind it. A day as `2027-01-31`, a color as `#ff0000` |
| `Key { key }` | `Enter`, `Tab`, `Escape`, `Backspace`, `ArrowDown` and the like, for what has the focus in the page. As in Safari, `Home` and `End` scroll and leave the cursor in a field where it is. Also with `Command`, `Control`, `Option` and `Shift`: `Shift+Tab`, `Command+K`. Only the page gets them, never the menu bar of your app or macOS |
| `Choose { on, option }` | In a `<select>`. Its menu does not open: it would stop your app |
| `Scroll { on, right, down }` | The page, or the list around an element |
| `Wait { until, seconds }` | `.Text`, `.Element { selector }`, `.Address { part }` or `.Quiet` |

Acts go one after the other. For the page they are those of a person. Each has its answer at most 20 seconds after its turn came, but for the time of a `Wait` and of your question to the person. `change` tells what is new right after: `moved` (another page or address), `asks` (it asks something), and the lines of `text` that came (`more`) and went (`less`).

**An act is for what you read before you asked for it,** also when it waits behind others: if the element says something else by then, or the words around it in its row, list item or card do, or a link leads elsewhere, the answer is `Gone`. So "Delete" in the row of Ann never deletes Bob. Only numbers may change by themselves, as in a clock or "Pay (59)": the act goes through if the agent did nothing else since its look, and no other element said just this then. A list in which only numbers tell the rows apart can still mislead it when the page loads other rows: use `.Asks` there. A place, a key or a scroll of the page needs a `see` of this page first, or a `Done` that showed it. What stands at a place counts from the moment you ask, not from your last picture: a name is safer.

| `why` | |
|---|---|
| `Gone { say }` | No such element any more, or another page. Or it, or its row, says something else since you read it: `say` has the new words, as `"Delete" in "Bob"`, and now you have seen them |
| `Covered { by }`, `Outside { say }` | Something lies on it, came up under the mouse, or is a button that fills it. It cannot be brought into view |
| `NotReady { say }` | No page, not drawn, still loading, it waits for the answer to its question, or it did not answer |
| `Cannot { say }` | Not with this element: it is off, it is no field, the option is not there, the page did not take the text, or there is no more to scroll. Also a click or a key that would open a menu or a window of macOS: that is stopped or closed at once, but the page may have had the click |
| `TimeUp`, `Taken`, `Refused` | A `Wait` was too long. The person has the page. Your app said no |

**The person stays in charge.** A second pointer and a frame show each act. The mouse and the keys stay with the person, who can go on typing in your app. From the first act on, a click or a key of the person in the page stops the agent: `Taken` comes, and all acts get `Taken` until you call `web.hands` again, with `.Asks` or `.Free` as you had it. An act that the page already had says `Done`, with an empty `change`: look again. While the agent drags, the page does not hear the mouse of the person move. A drag is `Done` only once the button came up at its end. One that ended before says `Taken`, `Refused`, `Gone` or `NotReady`: look before you try again. Call `web.hands(id, .Off)` when the agent is done. It is also a no to all that waits.

With `.Asks` each act but `Wait` comes as `Wants` when its turn comes, and waits for `web.allow(ticket, yes)`. Show the person `act` (for a password, a code or a card without the text), `on` (the element and its row, as `button "Delete" in "Ann"`, or for a key what has the focus), `site` and `frame` (`https://a.b`, of the page and of the frame in it). The yes counts for this element with these words, at this address. Else the act gets `Gone`. If only a number has changed, `Wants` comes once more, then a yes is a yes.

What a click or a choice of the agent causes, such as a question, a download or a new window, comes to your app as after a click of the person. [chat/drive.blood](../chat/drive.blood) has three fixed steps without a model, to copy: the button "Agent" in the demo.

## Limits

- On macOS, a drag while the person moves the mouse can end with `Cannot`, "the page hides where the button went down", though the page does not: 2 of 32 times in one test, 0 of 128 in another. We do not know why. Nothing is dropped then: try again.
- While the person has the keys, a page that an agent uses gets `focusin` and `focusout`, but no `focus` and `blur`, and `document.hasFocus()` is false.
- In a field with a `<datalist>`, for a day or a color, the value is set without a click, as its list or window must not open. There `isTrusted` is false. A page that puts its own text into a part that can be edited (`contenteditable`), or puts a field back a moment later: `Done`. See `change`. On a page that is busy for more than 3 seconds, `Type` and `Choose` can say `Done` before the page has done it.
- `Cannot` for a key with Command when the page shows no sign of using it, for copy, cut and paste (they would use the clipboard of the person), and for letters with only Shift or Option: use `Type`. For what the browser itself drags (links, pictures, `draggable`) the page gets `dragstart` from macOS and the rest from here, so `isTrusted` is false there. But a page itself can write to the clipboard of the person, as after any click, key or choice. After the person has searched with `web.find`, a `Key` gets `Gone` until the agent has clicked: it would go to the words that were found. A frame that CSS has turned, and what is drawn in a canvas: only with `.At`. An act takes at least about 0.6 seconds, so that the person can follow it.
