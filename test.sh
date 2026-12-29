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
xcrun clang -fobjc-arc -Wall -Wextra -Werror tests/BridgeTests.m -framework AppKit -framework QuartzCore -framework IOSurface -framework Security -framework Foundation -framework ServiceManagement -o "$tmp/CloudyBridgeTests"
"$tmp/CloudyBridgeTests"
