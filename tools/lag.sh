#!/bin/sh
# tools/lag.sh [REVISION [RUNS]]: how far widgets stand from their place in scroll and resize, here and in REVISION (main), in turns.
# Needs a Mac with macOS 14.4 and a free screen. A window opens for 25 seconds in each run. RUN: what starts each run.
set -eu
cd "$(dirname "$0")/.."
rev="${1:-main}" runs="${2:-6}" out="$PWD/.deps/lag" cache="${BLOOD_DB:-${XDG_CACHE_HOME:-$HOME/.cache}/webferatu/lag}"
mkdir -p "$out/then" "$cache"
rm -f "$out"/now-*.txt "$out"/then-*.txt
# The program that measures is the same for both: only the library differs.
git archive "$rev" | tar xf - -C "$out/then"
rm -r "$out/then/check"; cp -R check "$out/then/check"
BLOOD_DB="$cache-now" blood build webferatu.check.main -o "$out/now"
(cd "$out/then" && BLOOD_DB="$cache-then" blood build webferatu.check.main -o "$out/before")
good=0 bad=0
while [ "$good" -lt "$runs" ] && [ "$bad" -lt "$runs" ]; do
    n=$((good + 1))
    if ${RUN:-caffeinate -d} "$out/before" --lag >"$out/then-$n.txt" && ${RUN:-caffeinate -d} "$out/now" --lag >"$out/now-$n.txt"; then good=$n; echo "$n of $runs"; else bad=$((bad + 1)); rm -f "$out/then-$n.txt" "$out/now-$n.txt"; fi
done
head -1 "$out/now-1.txt"
for side in then now; do
    cat "$out/$side"-*.txt | awk -F'\t' -v name="$([ $side = now ] && echo here || echo "$rev")" '
        $1 == "LAG" && $2 { n++; a += $3; b += $4; c += $5; d += $6; e += $8; f += $9; if ($7 > g) g = $7; if ($10 > h) h = $10 }
        $1 == "LAG" { m[$2] += $11; s[$2] += $12; p[$2] += $14; q[$2] += $15; if ($15 > w[$2]) w[$2] = $15 }
        END {
            printf "%s, %d runs\n  scroll: beside its place in %d of %d refreshes, at most %.0f points; in the first 100 ms %d of %d\n  resize: %d of %d, at most %.0f points\n", name, n, a, b, g, c, d, e, f, h
            for (i = 1; i >= 0; i--) printf "  %s a widget: %d of %d steps of the page missed; main thread for a frame, mean of the runs: p50 %.2f ms, p99 %.2f ms (worst run %.2f)\n", i ? "with" : "without", m[i], s[i], p[i] / n, q[i] / n, w[i]
        }'
done
echo "$good valid runs of each, $bad thrown away"
[ "$good" -eq "$runs" ]
