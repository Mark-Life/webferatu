#!/bin/sh
# tools/lag.sh [REVISION [RUNS]]: how far widgets stand from their place, here and in REVISION (main), in turns.
# Needs a Mac with macOS 14.4 and a free screen: a window is open for about 90 seconds in each run. RUN: what starts each part.
set -eu
cd "$(dirname "$0")/.."
rev="${1:-main}" runs="${2:-6}" out="$PWD/.deps/lag" cache="${BLOOD_DB:-${XDG_CACHE_HOME:-$HOME/.cache}/webferatu/lag}"
parts='scroll stream list drag list-drag bare'
mkdir -p "$out/then" "$cache"
rm -f "$out"/now-*.txt "$out"/then-*.txt
# The program that measures is the same for both: only the library differs.
git archive "$rev" | tar xf - -C "$out/then"
rm -r "$out/then/check"; cp -R check "$out/then/check"
BLOOD_DB="$cache-now" blood build webferatu.check.main -o "$out/now"
(cd "$out/then" && BLOOD_DB="$cache-then" blood build webferatu.check.main -o "$out/before")
bad=0 n=1
while [ "$n" -le "$runs" ]; do
    for part in $parts; do for side in then now; do
        program="$out/now"; [ "$side" = now ] || program="$out/before"
        until ${RUN:-caffeinate -d} "$program" --lag "$part" >"$out/$side-$n-$part.txt"; do bad=$((bad + 1)); [ "$bad" -lt 10 ] || { echo "too many runs are not valid"; exit 1; }; done
    done; done
    echo "$n of $runs"; n=$((n + 1))
done
head -1 "$out/now-1-scroll.txt"
for part in $parts; do for side in then now; do
    cat "$out/$side"-*-"$part.txt" | awk -F'\t' -v part="$part" -v name="$([ $side = now ] && echo here || echo "$rev")" '
        $1 == "LAG" {
            n++; a += $3; b += $4; if ($5 > c) c = $5; d += $6; e += $7; f += $8; g += $9; h += $10; i += $11; if ($12 > j) j = $12; k += $13; l += $14
            if (n == 1 || $15 < p0) p0 = $15; if ($15 > p1) p1 = $15; if (n == 1 || $16 < q0) q0 = $16; if ($16 > q1) q1 = $16
        }
        END {
            printf "%-10s %-5s %d runs: ", part, name, n
            if (part != "bare") printf "beside its place in %d of %d pictures, at most %.0f points", a, b, c
            if (e && part != "bare") printf "; in the first 100 ms of a scroll %d of %d", d, e
            if (part ~ /drag/) printf "; right edge %d of %d while it gets narrower, %d of %d while it gets wider, at most %.0f points", f, g, h, i, j
            else { if (l) printf "; %d of %d steps missed", k, l; printf "; main thread for a frame: p50 %.2f to %.2f ms, p99 %.2f to %.2f ms", p0, p1, q0, q1 }
            printf "\n"
        }'
done; done
echo "$bad runs thrown away"
