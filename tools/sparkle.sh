#!/bin/sh
# Fetch the pinned upstream SDK. Only the arm64 runtime is shipped.
set -eu
version=2.11.1
digest=d1ab0b72bb04127d1bc3c530a65521a69399149c772d18937e4b5a18a73ade98
dir="$HOME/Library/Caches/app.cloudy.workers/Sparkle-$version"
mkdir -p "$dir"
if [ ! -f "$dir/.verified-$digest" ] || [ ! -f "$dir/Sparkle.framework/Sparkle" ]; then
    tarfile="$dir/sparkle.tar.xz"
    if [ ! -f "$tarfile" ]; then
        curl --fail --silent --show-error --location --retry 3 --proto '=https' \
          "https://github.com/sparkle-project/Sparkle/releases/download/$version/Sparkle-$version.tar.xz" -o "$tarfile.tmp"
        mv "$tarfile.tmp" "$tarfile"
    fi
    echo "$digest  $tarfile" | shasum --check --algorithm 256 --status
    tar -xf "$tarfile" -C "$dir" Sparkle.framework bin LICENSE
    touch "$dir/.verified-$digest"
fi
mkdir -p build/SparkleHeaders
cp "$dir"/Sparkle.framework/Versions/B/Headers/*.h build/SparkleHeaders/
printf '%s\n' "$dir"
