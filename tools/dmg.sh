#!/bin/sh
# Keep the entire HFS+ volume in one 4 MiB ULMO chunk. Automatic sizing can
# split Cloudy and its updater across two independent LZMA dictionaries.
set -eu
cd "$(dirname "$0")/.."
app=build/Cloudy.app
codesign --verify --deep --strict "$app"
temp=$(mktemp -d "${TMPDIR:-/tmp}/cloudy-dmg.XXXXXXXX")
root="$temp/Cloudy"
mount="$temp/mount"
cleanup() {
    if [ -e "$mount/Cloudy.app" ]; then hdiutil detach -quiet "$mount" || return; fi
    case "$temp" in */cloudy-dmg.????????) rm -r "$temp" ;; esac
}
trap cleanup EXIT
mkdir -p "$root" "$mount"
ditto --noextattr --noqtn "$app" "$root/Cloudy.app"
ln -s /Applications "$root/Applications"
image="$temp/Cloudy.dmg"
hdiutil create -quiet -size 4m -fs HFS+ -layout NONE -volname Cloudy -nospotlight \
    -srcfolder "$root" -format ULMO -imagekey lzma-level=9 -imagekey udif-chunk-size=8192 "$image"
if [ -n "${CLOUDY_SIGN_IDENTITY:-}" ] && [ "$CLOUDY_SIGN_IDENTITY" != "-" ]; then
    codesign --sign "$CLOUDY_SIGN_IDENTITY" --timestamp --identifier app.cloudy.workers.dmg "$image"
    codesign --verify --strict "$image"
fi
hdiutil verify -quiet "$image"
hdiutil attach -quiet -readonly -nobrowse -mountpoint "$mount" "$image"
test "$(readlink "$mount/Applications")" = /Applications
codesign --verify --deep --strict "$mount/Cloudy.app"
cmp "$mount/Cloudy.app/Contents/MacOS/Cloudy" "$app/Contents/MacOS/Cloudy"
hdiutil detach -quiet "$mount"
mv "$image" build/Cloudy.dmg
stat -f 'Built and checked %N (%z bytes)' build/Cloudy.dmg
