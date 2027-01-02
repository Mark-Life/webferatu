#!/bin/sh
# tools/picture.sh PROGRAM: the command `webferatu-picture` as an agent calls it. Needs no web. Nothing appears.
set -u
program="$1" bad=0
case "$program" in /*) ;; *) program="$PWD/$program" ;; esac
work=$(mktemp -d "$(dirname "$program")/picture.XXXXXX") || exit 1
trap 'cd / && rm -r "$work"' EXIT
cd "$work" || exit 1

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
if [ "$(uname)" = Linux ]; then
    yes "not supported here" "$(call 1 page.html)"
    yes "  and it says so" "$(has '"png":null,"end":"not-supported"')"
    exit $bad
fi

yes "a picture" "$(call 0 page.html --width 300 --scale 2)"
yes "  what it tells" "$(has '{"png":"page.png","end":"ready","width":300.0,"height":150.0,"content":150.0,"wide":300.0,"cut":false,"console":["hello"],"errors":["')"
yes "  and the error of a script" "$(has 'ReferenceError')"
yes "  its pixels" "$(if [ "$(od -An -tu1 -j16 -N8 page.png | tr -s ' \n' ' ')" = ' 0 0 2 88 0 0 1 44 ' ]; then echo true; else echo false; fi)"
yes "from standard input, cut" "$("$program" - --out in.png --height 100 <page.html >out 2>err; has '"png":"in.png","end":"ready","width":720.0,"height":100.0,"content":150.0,"wide":720.0,"cut":true')"
printf '%s' '<p>x<script>for(;;);</script>' >endless.html
yes "an endless page ends without a picture" "$(call 1 endless.html --seconds 1)"
yes "  and says so" "$(has '"png":null,"end":"hung"')"
yes "  and writes none" "$(if [ -e endless.png ]; then echo false; else echo true; fi)"

printf '%s' '<p>x<script>let n=0;setInterval(()=>document.body.style.background=`hsl(${++n*37%360} 90% 50%)`,50)</script>' >moves.html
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
