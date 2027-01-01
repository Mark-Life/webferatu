# Read by lag.sh and many.sh: builds the program that measures, here and with the library of $rev. Gives $now and $then.
out="$PWD/.deps/lag" cache="${BLOOD_DB:-${XDG_CACHE_HOME:-$HOME/.cache}/webferatu/lag}"
now="$out/now" then="$out/before"
rm -rf "${out:?}/then"
mkdir -p "$out/then" "$cache"
rm -f "$out"/*.txt
git archive "$rev" | tar xf - -C "$out/then"
# What measures is the same for both. The other checks there know only the library they came with.
cp check/lag.blood check/many.blood check/package.blood "$out/then/check/"
cp check/native/* "$out/then/check/native/"
BLOOD_DB="$cache-now" blood build webferatu.check.main -o "$now"
(cd "$out/then" && BLOOD_DB="$cache-then" blood build webferatu.check.main -o "$then")
