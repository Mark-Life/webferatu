# Tests

How each part is tried: [DESIGN.md](../DESIGN.md#tests).

```sh
sh tools/gate.sh                             # all that needs no person, no visible window
.deps/build/webferatu-check --window .       # mouse, wheel, dialog above: a window on the screen for 15 seconds
.deps/build/webferatu-check --alike          # are pictures what the screen shows, also with Chart.js, three.js, D3 and Tailwind: a window for 25 seconds
.deps/build/webferatu-check --times          # how long pictures take. No visible window
.deps/build/webferatu-check --demo .         # the demo, and pictures of it. `--demo . panel`: with a panel beside. `--demo . act`: an agent does three steps in it. `--demo . point [ADDRESS]`: somebody points at a button in it
.deps/build/webferatu-check --panel          # keys, wheel and size of a panel beside a widget, pointing, and an agent: a window for 40 seconds
.deps/build/webferatu-check --lag stream     # are widgets beside their place: starts, list-starts, scroll, stream, list, many, drag or list-drag. With `panel` behind it: a live one beside. macOS 14.4
sh tools/many.sh main                        # a chat with 30 widgets, this checkout and main, 3 runs of each: 5 minutes
sh tools/lag.sh main                         # all of these for this checkout and main, 6 runs of each in turns: 30 minutes. PARTS=list: only that
```
