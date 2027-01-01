#!/bin/sh
# tools/many.sh [REVISION [RUNS]]: what a chat with 30 widgets costs, here and in REVISION (main), in turns.
# Needs a Mac with macOS 14.4 and a free screen: a window is open for about 45 seconds in each run.
set -eu
cd "$(dirname "$0")/.."
rev="${1:-main}" runs="${2:-3}"
. tools/both.sh
n=1
while [ "$n" -le "$runs" ]; do
    ${RUN:-caffeinate -d} "$then" --lag many >"$out/many-then-$n.txt" 2>&1
    ${RUN:-caffeinate -d} "$now" --lag many >"$out/many-now-$n.txt" 2>&1
    n=$((n + 1))
done
grep -m1 'pictures a second' "$out/many-now-1.txt"
cat "$out"/many-then-*.txt | awk -F'\t' -v OFS='\t' 'NF > 1 { print "then", $0 }' >"$out/many.tsv"
cat "$out"/many-now-*.txt | awk -F'\t' -v OFS='\t' 'NF > 1 { print "now", $0 }' >>"$out/many.tsv"
awk -F'\t' -v rev="$rev" '
    function see(row, v) { k = $1 SUBSEP row; if (!(row in known)) { known[row] = ++rows; name[rows] = row }; if (!(k in low) || v < low[k]) low[k] = v; if (!(k in high) || v > high[k]) high[k] = v }
    function all(row, side) { k = side SUBSEP row; return low[k] == high[k] ? low[k] : low[k] " to " high[k] }
    $2 == "OPEN" { see("Widgets in the window ready, ms", $3) }
    $2 == "COST" { see("Pages, " $3, $4 + 0); see("Memory in all, MB, " $3, $5 + 0); see("  of it the app, MB, " $3, $6 + 0); see("Processor at rest, %, " $3, $7 + 0) }
    $2 == "TRIP" { see("Steps missed, " $3 (($3 != "throws") ? ", of " int(($8 + 5) / 10) * 10 : ""), $7 + 0); see("Pictures with an empty widget, " $3 ", %", $5 ? int(1000 * $4 / $5 + 0.5) / 10 : 0); see("Pictures with a widget beside its place, " $3, $6 + 0); see("Work of the main thread for a frame, " $3 ", half under, ms", $9 + 0); see("  99 of 100 under, ms, " $3, $10 + 0) }
    END { print "| | " rev " | here |\n|---|---|---|"; for (i = 1; i <= rows; i++) print "| " name[i] " | " all(name[i], "then") " | " all(name[i], "now") " |" }' "$out/many.tsv"
