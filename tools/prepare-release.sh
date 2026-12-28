#!/bin/sh
# Run after ./build.sh --dmg. Only the DMG and signed feed are release assets.
set -eu
cd "$(dirname "$0")/.."
sdk=$(sh tools/sparkle.sh)
info=build/Cloudy.app/Contents/Info.plist
version=$(plutil -extract CFBundleShortVersionString raw "$info")
feed=$(plutil -extract SUFeedURL raw "$info")
repo=${feed%/releases/latest/download/appcast.xml}
image=build/Cloudy.dmg
profile=${NOTARY_PROFILE:-Cloudy}
account=${SPARKLE_ACCOUNT:-app.cloudy.workers}
out="build/releases/v$version"
mkdir -p "$out"
codesign --verify --strict --deep build/Cloudy.app
codesign --verify --strict "$image"
test "$(plutil -extract SUPublicEDKey raw "$info")" = "$("$sdk/bin/generate_keys" --account "$account" -p)" || {
    echo 'The selected signing account does not match the app update public key.' >&2
    exit 1
}
if ! xcrun stapler validate "$image" >/dev/null 2>&1; then
    xcrun notarytool submit "$image" --keychain-profile "$profile" --wait --output-format json > "$out/notary.json"
    if [ "$(plutil -extract status raw "$out/notary.json")" != Accepted ]; then
        echo "Apple has not accepted this build. Review $out/notary.json." >&2
        exit 1
    fi
    xcrun stapler staple "$image"
fi
xcrun stapler validate "$image"
hdiutil verify -quiet "$image"
spctl -a -t open --context context:primary-signature --verbose=2 "$image"
# The ticket changes the bytes of the image. Sign the feed only after stapling.
stage=$(mktemp -d build/feed.XXXXXX)
trap 'rm -rf "$stage"' EXIT
cp "$image" "$stage/Cloudy.dmg"
"$sdk/bin/generate_appcast" --account "$account" --maximum-deltas 0 \
    --download-url-prefix "$repo/releases/download/v$version/" "$stage"
grep -Fq "$repo/releases/download/v$version/Cloudy.dmg" "$stage/appcast.xml"
grep -Fq '<sparkle:bundleIdentifier>app.cloudy.workers</sparkle:bundleIdentifier>' "$stage/appcast.xml"
grep -Fq 'sparkle:edSignature=' "$stage/appcast.xml"
grep -Fq 'sparkle-signatures:' "$stage/appcast.xml"
mv "$stage/Cloudy.dmg" "$stage/appcast.xml" "$out/"
printf 'Ready to publish %s/Cloudy.dmg and %s/appcast.xml\n' "$out" "$out"
