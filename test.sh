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
(cd "$tmp" && blood test && blood check && blood lint)
xcrun clang -fobjc-arc -Wall -Wextra -Werror tests/BridgeTests.m -framework AppKit -framework QuartzCore -framework Security -framework Foundation -framework ServiceManagement -o build/CloudyBridgeTests
build/CloudyBridgeTests --capture
