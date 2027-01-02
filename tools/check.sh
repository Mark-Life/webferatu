#!/bin/sh
# tools/check.sh PROGRAM: the parts of the check, each in a process of its own, as many at once as the machine can take. No window appears.
set -u
work=$(mktemp -d "${TMPDIR:-/var/tmp}/webferatu-check.XXXXXX")
trap 'rm -r "$work"' EXIT
parts='alone easy floods clipboard leftovers drags hands rows act asks aim panels astray stores panel-keys point pictures states hold far apart frames quote failures localhost refusals vh memory late network keys tab fields typing heights messages keychain questions'
at_once=$(($(getconf _NPROCESSORS_ONLN) / 2)); [ "$at_once" -ge 1 ] || at_once=1
export work program="$1"
printf '%s\n' $parts | xargs -P "$at_once" -I '{}' sh -c '"$program" {} >"$work/{}" 2>&1; echo $? >"$work/{}.end"'
bad=0
for part in $parts; do
    echo "$part"; cat "$work/$part"
    end=$(cat "$work/$part.end"); [ "$end" = 0 ] || { bad=1; echo "$part ended with $end"; }
done
exit $bad
