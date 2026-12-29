#!/bin/sh
# Render light and dark captures with the test-only application entry point.
set -eu
cd "$(dirname "$0")/.."
export PATH="$HOME/.blood/bin:$PATH" MACOSX_DEPLOYMENT_TARGET=15.0
mkdir -p build
out=$(mktemp -d build/screens.XXXXXX)
trap 'rm -rf "$out"' EXIT
sh tests/prepare.sh "$out" Screens
(cd "$out" && blood build --release -o screens)
"$out/screens"
"$out/screens" --dark
