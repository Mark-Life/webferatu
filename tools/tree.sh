#!/bin/sh
# tools/tree.sh PROGRAM: what a screen reader finds in a window with a widget and a panel. A window appears, and macOS must allow this shell to read other programs.
set -u
work=$(mktemp -d "${TMPDIR:-/var/tmp}/webferatu-tree.XXXXXX")
"$1" --tree 2>/dev/null & window=$!
trap 'kill $window 2>/dev/null; rm -r "$work"' EXIT
want='Blood line above 1|Green tea|Add to basket|Amount|More about it|Button behind|Tea shop|Pay now|Your name'
# A page answers macOS a moment after the first question.
for _ in 1 2 3 4 5 6 7 8 9 10; do
    sleep 2
    "$1" --read $window >"$work/tree" || continue
    # Of each name the first line, without those of a text inside a button or a link.
    found=$(grep -oE "(title|value)=\"($want) ?\"" "$work/tree" | sed 's/^[a-z]*="//; s/ *"$//' | awk '!(seen[$0]++)' | paste -sd '|' -)
    [ "$found" = "$want" ] && break
done
bad=0
yes() { if [ "$2" = "$3" ]; then echo "ok     $1"; else echo "WRONG  $1: wanted $2, found $3"; bad=1; fi; }
yes "a screen reader goes through Blood, the widget, Blood and the panel in their order" "$want" "${found:-nothing}"
yes "  each page is there once" 2 "$(grep -c 'role="AXWebArea"' "$work/tree")"
yes "  a field of the widget has its name and its text" 1 "$(grep -c 'role="AXTextField" title="Amount" value="3"' "$work/tree")"
[ "$bad" = 0 ] || cat "$work/tree"
exit "$bad"
