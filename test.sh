#!/bin/sh
set -eu
cd "$(dirname "$0")"
export PATH="$HOME/.blood/bin:$PATH"
mkdir -p build
sh tools/sparkle.sh >/dev/null
tmp=$(mktemp -d build/test.XXXXXX)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/build"
cp -R src macos package.blood "$tmp/"
cp -R build/SparkleHeaders "$tmp/build/"
(cd "$tmp" && blood check && blood lint)
cp tests/Fixtures.blood tests/*_tests.blood "$tmp/src/"
(cd "$tmp" && blood test)
# Exercise the same Blood animation functions in the standalone AppKit tests.
mkdir -p "$tmp/motion/src"
cp src/Motion.blood "$tmp/motion/src/"
printf '%s\n' 'Package { name: "cloudy", ffi: Ffi { symbols: ["cloudy_*"] } }' > "$tmp/motion/package.blood"
(cd "$tmp/motion" && blood build --release --emit staticlib -o Motion.a)
xcrun clang -fobjc-arc -Wall -Wextra -Werror tests/BridgeTests.m "$tmp/motion/Motion.a" -framework AppKit -framework QuartzCore -framework IOSurface -framework Security -framework Foundation -framework ServiceManagement -o "$tmp/CloudyBridgeTests"
"$tmp/CloudyBridgeTests"
