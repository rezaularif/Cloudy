#!/bin/sh
set -eu
cd "$(dirname "$0")"
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
export MACOSX_DEPLOYMENT_TARGET=15.0
identity="${CLOUDY_SIGN_IDENTITY:-}"
if [ -z "$identity" ]; then
    identities=$(security find-identity -v -p codesigning | awk '/"Developer ID Application:/{print $2}')
    case "$(printf '%s\n' "$identities" | awk 'NF{n++}END{print n+0}')" in
        1) identity="$identities" ;;
        0) if codesign -dv build/Cloudy.app 2>&1 | grep -q '^Authority='; then
               echo 'Set CLOUDY_SIGN_IDENTITY to the existing signing identity.' >&2
               exit 1
           fi
           identity=- ;;
        *) echo 'Choose a Developer ID using CLOUDY_SIGN_IDENTITY.' >&2; exit 1 ;;
    esac
fi
if [ "$identity" = - ]; then
    echo 'Using ad hoc signing. macOS may require Keychain approval again after each build.' >&2
fi
mkdir -p build
sdk=$(sh tools/sparkle.sh)
timestamp=--timestamp=none
if [ "$identity" != "-" ]; then timestamp=--timestamp; fi
stage=$(mktemp -d build/pack.XXXXXX)
trap 'rm -rf "$stage"' EXIT
app="$stage/Cloudy.app"
mkdir -p build/Cloudy.iconset "$app/Contents/MacOS" "$app/Contents/Resources"
cp macos/Info.plist "$app/Contents/Info.plist"
info="$app/Contents/Info.plist"
repo=${CLOUDY_UPDATE_REPOSITORY-rezaularif/Cloudy}
if [ -n "$repo" ] && [ "$identity" != "-" ]; then
    if ! printf '%s' "$repo" | grep -Eq '^[a-zA-Z0-9][a-zA-Z0-9-]*/[a-zA-Z0-9_-][a-zA-Z0-9_.-]*$'; then
        echo 'Expected CLOUDY_UPDATE_REPOSITORY=owner/repository' >&2; exit 1
    fi
    plutil -replace SUFeedURL -string "https://github.com/$repo/releases/latest/download/appcast.xml" "$info"
    if [ -n "${CLOUDY_UPDATE_PUBLIC_KEY:-}" ]; then
        plutil -replace SUPublicEDKey -string "$CLOUDY_UPDATE_PUBLIC_KEY" "$info"
    fi
else
    plutil -remove SUFeedURL "$info"
    repo=''
fi
mkdir -p build/Assets
cp Design/Assets/Badge.avif Design/Assets/Hero.avif build/Assets/
cp Design/Motion/Cloudy-Refresh.json build/Assets/
cp build/Assets/Badge.avif build/Assets/Hero.avif "$app/Contents/Resources/"
# Blood loads regular files only. Keep macOS framework symlinks out of its source input.
mkdir -p "$stage/source/build"
cp -R src macos package.blood "$stage/source/"
cp -R build/SparkleHeaders "$stage/source/build/"
(cd "$stage/source" && blood build --release -o Cloudy)
mv "$stage/source/Cloudy" build/Cloudy
build/Cloudy --capture
build/Cloudy --capture --dark
iconutil -c icns build/Cloudy.iconset -o "$app/Contents/Resources/Cloudy.icns"
if command -v rimage >/dev/null; then
    mkdir -p "$stage/icons"
    rimage oxipng --quiet --effort 5 --quantization 86 --dithering 1 -x \
        -d "$stage/icons" build/Cloudy.iconset/*.png
    python3 tools/package_resources.py "$app/Contents/Resources" "$stage/icons"
else
    echo 'rimage unavailable. Keeping the native iconutil encoding.' >&2
    python3 tools/package_resources.py "$app/Contents/Resources"
fi
cp build/Cloudy "$app/Contents/MacOS/Cloudy"
xcrun strip -S -x "$app/Contents/MacOS/Cloudy"
if [ -n "$repo" ]; then
    fw="$app/Contents/Frameworks/Sparkle.framework"
    mkdir -p "$app/Contents/Frameworks"
    ditto --arch arm64 --noextattr --noqtn "$sdk/Sparkle.framework" "$fw"
    # Cloudy is outside the App Sandbox. Sparkle runs these tasks in process.
    for part in Headers PrivateHeaders Modules XPCServices; do
        rm -f "$fw/$part"
        rm -rf "$fw/Versions/B/$part"
    done
    cp "$sdk/LICENSE" "$app/Contents/Resources/Sparkle-LICENSE.txt"
    for part in "$fw/Versions/B/Autoupdate" "$fw/Versions/B/Updater.app" "$fw"; do
        codesign --force --sign "$identity" --options runtime "$timestamp" "$part"
    done
fi
codesign --force --sign "$identity" --options runtime "$timestamp" --identifier app.cloudy.workers "$app"
codesign --verify --deep --strict "$app"
ditto -c -k --keepParent "$app" "$stage/Cloudy-macOS.zip"
if [ -d build/Cloudy.app ]; then mv build/Cloudy.app "$stage/previous.app"; fi
if ! mv "$app" build/Cloudy.app; then
    if [ -d "$stage/previous.app" ]; then mv "$stage/previous.app" build/Cloudy.app; fi
    exit 1
fi
mv -f "$stage/Cloudy-macOS.zip" build/Cloudy-macOS.zip
printf 'Built build/Cloudy.app\n'
if [ "${1:-}" = --dmg ]; then CLOUDY_SIGN_IDENTITY="$identity" sh tools/dmg.sh; fi
