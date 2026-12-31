#!/bin/sh
# tools/check.sh PROGRAM: all parts of the check at once, each in a process of its own. No window appears.
set -u
work=$(mktemp -d "${TMPDIR:-/var/tmp}/webferatu-check.XXXXXX")
trap 'rm -r "$work"' EXIT
parts='heights messages refusals network failures keys'
for part in $parts; do { "$1" "$part" >"$work/$part" 2>&1; echo $? >"$work/$part.end"; } & done
wait
bad=0
for part in $parts; do
    echo "$part"; cat "$work/$part"
    end=$(cat "$work/$part.end"); [ "$end" = 0 ] || { bad=1; echo "$part ended with $end"; }
done
exit $bad
