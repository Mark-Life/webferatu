#!/bin/sh
# Temporary.
set -u
[ "${RUNNER_OS:-}" = Windows ] || exit 0
export BLOOD_DB="$HOME/.cache/wf"; out=.deps/build; mkdir -p $out shots
blood build webferatu.check.main -o $out/webferatu-check || exit 1
bad=0
for p in still hand; do echo "== $p"; from=$(date +%s); timeout 700 $out/webferatu-check shots $(echo $p | tr + " ") || { echo "ended: $?"; bad=1; }; echo "== $p: $(($(date +%s) - from)) s"; done
find "$LOCALAPPDATA/webferatu" -maxdepth 4 -type d | grep panels | head -30
echo "== bad: $bad"
# So the step with all parts does not run.
exit 1
