#!/bin/sh
# tools/picture.sh PROGRAM: the command `webferatu-picture` as an agent calls it. Needs no web. Nothing appears.
set -u
program="$1" bad=0
case "$program" in /*) ;; *) program="$PWD/$program" ;; esac
prompt="$(cd "$(dirname "$0")/.." && pwd)/docs/prompt.md"
work=$(mktemp -d "$(dirname "$program")/picture.XXXXXX") || exit 1
trap 'cd / && rm -r "$work"' EXIT
cd "$work" || exit 1
# A server has none of these.
if [ "$(uname)" = Linux ]; then unset DISPLAY WAYLAND_DISPLAY XDG_RUNTIME_DIR DBUS_SESSION_BUS_ADDRESS; fi

# yes WHAT FOUND: true is right.
yes() { if [ "$2" = true ]; then echo "ok     $1"; else echo "WRONG  $1: $(cat out err 2>/dev/null | head -c 2000)"; bad=1; fi; }
# call EXIT ARGUMENTS...: does it end so?
call() { want="$1"; shift; "$program" "$@" >out 2>err; got=$?; if [ "$got" = "$want" ]; then echo true; else echo "ended with $got" >>err; echo false; fi; }
has() { if grep -qF -- "$1" out; then echo true; else echo false; fi; }

printf '%s' '<div style="height:150px">x</div><script>console.log("hello");setTimeout(()=>nowhere.at,0)</script>' >page.html
yes "a wrong call" "$(call 2 page.html --hight 3)"
yes "  tells how to call it" "$(if grep -q -- --height err; then echo true; else echo false; fi)"
yes "  a value that is out of range" "$(call 2 page.html --scale 0.5)"
cp page.html same.html; ln -s page.html link.html
for out in page.html ./page.html link.html "$PWD/page.html"; do yes "the page itself is not overwritten: $out" "$(call 2 page.html --out "$out")"; done
yes "  it is as it was" "$(if cmp -s page.html same.html; then echo true; else echo false; fi)"
yes "a page that is not there" "$(call 2 none.html)"
yes "a picture" "$(call 0 page.html --width 300 --scale 2)"
yes "  what it tells" "$(has '{"png":"page.png","end":"ready","width":300.0,"height":150.0,"content":150.0,"wide":300.0,"cut":false,"console":["hello"],"errors":["')"
yes "  and the error of a script" "$(has 'ReferenceError')"
yes "  its pixels" "$(if [ "$(od -An -tu1 -j16 -N8 page.png | tr -s ' \n' ' ')" = ' 0 0 2 88 0 0 1 44 ' ]; then echo true; else echo false; fi)"
printf '%s\n' '<p>x' '<script>drawBars([40,80])</script>' >short.html
"$program" short.html >out 2>err
yes "the error of a script that is only a call" "$(if has drawBars | grep -q true; then has '(line 2)'; else echo false; fi)"
# What we do for that text may never change a right page, nor hide another error.
printf '%s' "<p>x<script>window.add=a=>console.log('sum '+a)
;let seen=1;</script><script>document.write('<scr'+'ipt>add([40,80,')</script>20,60])</script>" >half.html
"$program" half.html >out 2>err
yes "  a script that arrives in two halves runs" "$(has 'sum 40,80,20,60')"
printf '%s' '<p>x<script>let a=1;</script><script>if (a == 1)</script>' >cut.html
"$program" cut.html >out 2>err
yes "  one that is not finished is an error" "$(has 'SyntaxError')"
printf '%s' "<meta http-equiv=Content-Security-Policy content=\"script-src 'sha256-dO9ddzRlxtsQa1Dydd/+849Zz3EANgUnRqrrllORllk=' 'nonce-a'\"><script nonce=a>window.add=a=>console.log('sum '+a)</script><script>add([1,2])</script>" >policy.html
"$program" policy.html >out 2>err
yes "  one that a policy allows by its exact text runs" "$(has 'sum 1,2')"
printf '%s' "<p>x<script>class Text {}</script><script>window.add=a=>console.log('sum '+a)
;let seen=1;</script><script>add([1,2])</script>" >own.html
"$program" own.html >out 2>err
yes "  a page with a Text of its own runs" "$(has '"console":["sum 1,2"],"errors":[]')"
yes "from standard input, cut" "$("$program" - --out in.png --height 100 <page.html >out 2>err; has '"png":"in.png","end":"ready","width":720.0,"height":100.0,"content":150.0,"wide":720.0,"cut":true')"
awk '/^```html$/ { inside = 1; next } inside && /^```$/ { exit } inside' "$prompt" >prompt.html
yes "the example in docs/prompt.md" "$(call 0 prompt.html --width 560 --offline)"
yes "  has no mistake" "$(if grep -q 'webferatu.send' prompt.html; then has '"end":"ready","width":560.0,"height":1'; else echo false; fi)"
yes "  and says nothing" "$(has '"console":[],"errors":[],"missing":[]')"
printf '%s' '<p>x<script>for(;;);</script>' >endless.html
yes "an endless page ends without a picture" "$(call 1 endless.html --seconds 1)"
yes "  and says so" "$(has '"png":null,"end":"hung"')"
yes "  and writes none" "$(if [ -e endless.png ]; then echo false; else echo true; fi)"

printf '%s' '<p>x<script>let n=0;setInterval(()=>document.body.style.background=`hsl(${++n*37%360} 90% 50%)`,50)</script>' >moves.html
if [ "$(uname)" = Linux ]; then
    "$program" moves.html --seconds 3 >out 2>err
    yes "a picture of a page that moves" "$(has '"end":"moving"')"
    # WebKit never asks port 9 and its like. A quick computer reads all that the page says. So any end is right, but it comes in time.
    for script in 'const s="x".repeat(8000);setInterval(()=>{for(let i=0;i<2000;i++)console.log(s)},1)' \
        'let n=0;setInterval(()=>{for(let i=0;i<500;i++)fetch("http://127.0.0.1:20009/"+ ++n+"x".repeat(3000)).catch(()=>{})},1)' \
        'const s="x".repeat(900000);setInterval(()=>{for(;;)webkit.messageHandlers.webferatu.postMessage(s)},1)'; do
        printf '<p>x<script>%s</script>' "$script" >flood.html
        from=$(date +%s)
        "$program" flood.html --seconds 5 >out 2>err
        took=$(($(date +%s) - from))
        yes "a page that talks or asks without end, after $took s: $(grep -o '"end":"[a-z-]*"' out)" "$(if [ "$took" -lt 12 ] && grep -q '"end":"' out; then echo true; else echo false; fi)"
        yes "  and the next page comes" "$(call 0 page.html)"
    done
    for n in 1 2 3 4; do "$program" page.html --out "same$n.png" >"same$n" 2>&1 & done
    wait
    yes "four calls at once" "$(if [ "$(grep -l '"end":"ready"' same1 same2 same3 same4 | wc -l)" = 4 ]; then echo true; else echo false; fi)"
    sleep 1
    yes "no process stays" "$(if find /proc -maxdepth 2 -name exe -lname "$(realpath "$program")*" 2>/dev/null | grep -q .; then echo false; else echo true; fi)"
    exit $bad
fi
if [ "$(uname)" != Darwin ]; then
    "$program" moves.html --seconds 3 >out 2>err
    yes "a picture of a page that moves" "$(has '"end":"moving"')"
    printf '%s' '<p>x<script>const s="x".repeat(8000);setInterval(()=>{for(let i=0;i<2000;i++)console.log(s)},1)</script>' >flood.html
    yes "a page that logs without end" "$(call 1 flood.html --seconds 20)"
    yes "  ends" "$(has '"png":null,"end":"hung"')"
    yes "  and the next page comes" "$(call 0 page.html)"
    printf '%s' '<p>x<script>let n=0;setInterval(()=>{for(let i=0;i<500;i++)fetch("http://127.0.0.1:9/"+ ++n+"x".repeat(3000)).catch(()=>{})},1)</script>' >flood.html
    yes "a page that asks the web without end" "$(call 1 flood.html --seconds 5)"
    yes "  and the next page comes" "$(call 0 page.html)"
    left=$(find "$(cygpath "$LOCALAPPDATA")/webferatu" -path "*picture.exe*" -name 'WV2Profile_w*' -prune | wc -l)
    yes "no folder stays for each call: $left" "$(if [ "$left" -le 3 ]; then echo true; else echo false; fi)"
    exit $bad
fi
"$program" moves.html --seconds 12 >out 2>err &
while kill -0 $! 2>/dev/null; do lsappinfo info "$(lsappinfo find pid=$!)" 2>/dev/null | grep -o 'type="[A-Za-z]*"' >>kinds; done
wait $!
yes "while it works it is no app in the Dock: $(sort -u kinds)" "$(if [ "$(sort -u kinds)" = 'type="BackgroundOnly"' ]; then echo true; else echo false; fi)"
yes "  and it gave a picture of a page that moves" "$(has '"end":"moving"')"
exit $bad
