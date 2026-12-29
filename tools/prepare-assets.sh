#!/bin/sh
# Avoid initializing the AVIF decoder when the menu bar panel first opens.
set -eu
cd "$(dirname "$0")/.."
export PATH="$HOME/.local/bin:$PATH"
mkdir -p build/Assets
tmp=$(mktemp -d build/art.XXXXXX)
trap 'rm -rf "$tmp"' EXIT
for name in Badge Hero; do
    sips -s format png "Design/Assets/$name.avif" --out "$tmp/$name.png" >/dev/null
done
if command -v rimage >/dev/null; then
    mkdir "$tmp/small"
    rimage oxipng --quiet --effort 6 --quantization 96 --dithering 1 -x \
        -d "$tmp/small" "$tmp/Badge.png" "$tmp/Hero.png"
    mv "$tmp/small/Badge.png" "$tmp/small/Hero.png" "$tmp/"
fi
mv "$tmp/Badge.png" "$tmp/Hero.png" build/Assets/
cp Design/Motion/Cloudy-Refresh.json build/Assets/
