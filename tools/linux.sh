#!/bin/sh
# tools/linux.sh packages: installs what a window of `ui` and the check need. Only for a computer of CI.
# tools/linux.sh PROGRAM: the widgets and the panels, with real mouse and keys, in an X server that nobody sees. Needs Xvfb, WebKitGTK 4.1, python3 and openssl.
# No window manager: openbox swallows some quick clicks.
set -eu
if [ "$1" = packages ]; then
    needs="libwayland-dev libxcb1-dev libxkbcommon-dev libfreetype-dev libharfbuzz-dev libfontconfig-dev libdbus-1-dev
        mesa-vulkan-drivers fonts-dejavu-core xvfb xauth ffmpeg bubblewrap libwebkit2gtk-4.1-0
        gstreamer1.0-plugins-base gstreamer1.0-plugins-good gstreamer1.0-plugins-bad"
    # A mirror can be so slow that the whole gate runs out of time. Only a download is stopped, never an installation.
    fetch() { for _ in 1 2 3; do date +"%T $*" | cut -c1-60; sudo timeout -k 10 180 apt-get -o Acquire::Retries=2 -o Acquire::http::Timeout=20 "$@" >/dev/null && return; done; return 1; }
    fetch update -q
    fetch install -qy --no-install-recommends --download-only $needs
    date +"%T install"
    sudo apt-get install -qy --no-install-recommends $needs >/dev/null
    # A language that writes 0,5.
    sudo localedef -i de_DE -f UTF-8 de_DE.UTF-8
    date +"%T wgpu"
    # `ui` draws with this library.
    work=$(mktemp -d)
    trap 'rm -r "$work"' EXIT
    curl --retry 3 --max-time 180 -fsSLo "$work/wgpu.zip" https://github.com/gfx-rs/wgpu-native/releases/download/v29.0.1.1/wgpu-linux-x86_64-release.zip
    echo "95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a  $work/wgpu.zip" | sha256sum -c
    unzip -q "$work/wgpu.zip" -d "$work"
    sudo mkdir -p /usr/local/include/webgpu
    sudo cp "$work"/include/webgpu/*.h /usr/local/include/webgpu
    sudo cp "$work/lib/libwgpu_native.so" /usr/local/lib
    sudo ldconfig
    exit
fi
program="$1" shots="${SHOTS:-$(dirname "$1")/shots}" bad=0
mkdir -p "$shots"
rm -f "$shots"/log-*.txt
# Stores of the check, apart from those of the person. The camera is one that WebKit makes up.
XDG_DATA_HOME=$(mktemp -d)
trap 'rm -r "${XDG_DATA_HOME:?}"' EXIT
export XDG_DATA_HOME WEBFERATU_MOCK_CAMERA=1 WEB_CHECK_KEY=secret program shots
# In a few programs, so that a broken one does not hide the others.
part() {
    parts="$1" timeout 240 xvfb-run -a -s "-screen 0 1280x900x24" sh -c '"$program" "$shots" $parts' 2>&1 | grep -v 'GLib-GIO\|^$' >"$shots/log-$2.txt" || true
    echo "$(date +%T) done: $1"
}
# A language that writes 0,5, for one part. Without it in the system we make our own.
german() { [ "$(LC_ALL=de_DE.UTF-8 locale decimal_point 2>/dev/null)" = , ]; }
if ! german; then
    export LOCPATH="$XDG_DATA_HOME/languages"
    mkdir "$LOCPATH"
    localedef -i de_DE -f UTF-8 "$LOCPATH/de_DE.UTF-8"
    german || { echo "no language that writes 0,5"; ls "$LOCPATH"/*; exit 1; }
fi
# An agent uses pages: this mostly waits.
(part leftovers leftovers; part hands hands; export LC_ALL=de_DE.UTF-8; part "act aim" act) &
# These need the mouse, or time it: one after the other.
for parts in "first easy messages heights hand system" "moves files copies unseen" "network localhost spellings apart" "breaks ends clicks heavy secrets" busy; do part "$parts" "${parts%% *}"; done
wait
# These mostly wait: four at a time.
(part "drags rows" drags; part "clipboard point" clipboard) &
(part pictures pictures; part questions questions; part tricks tricks) &
(part still still; part harm harm; part replaced replaced) &
(part floods floods; part "stores astray panel-keys beside" stores; part panels panels) &
wait
cat "$shots"/log-*.txt
[ "$(cat "$shots"/log-*.txt | grep -c ' of .* right$')" = 19 ] && ! grep -q '^WRONG' "$shots"/log-*.txt || bad=1
exit $bad
