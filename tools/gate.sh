#!/bin/sh
# All that needs no person: types, advice, unit tests, the README, the programs, and on macOS the check without a visible window.
set -eu
cd "$(dirname "$0")/.."
# Blood refuses a build cache inside the checkout: one outside it, for each checkout.
export BLOOD_DB="${BLOOD_DB:-${XDG_CACHE_HOME:-$HOME/.cache}/webferatu/$(pwd | cksum | cut -d' ' -f1)}"
out="${OUT:-.deps/build}"
mkdir -p "$out"

long=$(find . -path ./.deps -prune -o -path ./.scratch -prune -o -type f \( -name '*.blood' -o -name '*.[mch]' -o -name '*.sh' -o -name '*.md' \) -exec wc -l {} + | awk '$2 != "total" && $1 > 500')
[ -z "$long" ] || { echo "too long: $long"; exit 1; }
# The quick start of the README is the program in example.
awk '/^```blood$/ { inside = 1; next } inside && /^```$/ { exit } inside' README.md | diff - example/main.blood

# On a computer of GitHub the widgets run in a window too. Elsewhere, also on a runner of your own, nothing is installed: call tools/linux.sh yourself.
window=; if [ "$(uname)" = Linux ] && [ -n "${GITHUB_ACTIONS:-}" ] && [ "${RUNNER_ENVIRONMENT:-}" = github-hosted ]; then window=yes; sh tools/linux.sh packages; fi

# A service of Windows scans the disk at any time. A page that starts just then can wait for 7 seconds, with the processor at rest.
if [ "${RUNNER_OS:-}" = Windows ] && [ "${RUNNER_ENVIRONMENT:-}" = github-hosted ]; then powershell -Command 'Set-Service StorSvc -StartupType Disabled; Stop-Service StorSvc -Force' || echo "the storage service stays on"; fi

blood check
blood lint
blood test webferatu
blood build my.app.main -o "$out/webferatu-example"
for p in stream preview beside demo check picture; do blood build "webferatu.$p.main" -o "$out/webferatu-$p"; done
sh tools/picture.sh "$out/webferatu-picture"
if [ "$(uname)" = Darwin ]; then sh tools/check.sh "$out/webferatu-check"; fi
# It opens a window, and reads another program: on a computer of GitHub that disturbs nobody.
if [ "$(uname)" = Darwin ] && [ "${RUNNER_ENVIRONMENT:-}" = github-hosted ]; then sh tools/tree.sh "$out/webferatu-check"; fi
if [ -n "$window" ]; then sh tools/linux.sh "$(realpath "$out")/webferatu-check"; fi
echo "gate: passed"
