#!/bin/sh
# Rebuild an isolated release with an offline workload. No token or defaults.
set -eu
export PATH="$HOME/.blood/bin:$PATH" MACOSX_DEPLOYMENT_TARGET=15.0
cd "$(dirname "$0")/.."
base="${1:-.}"
tag="${2:-current}"
case "$tag" in ""|*[!a-zA-Z0-9_-]*) exit 2;; esac
mkdir -p build/profiling
out="$(mktemp -d "build/profiling/$tag.XXXXXX")"
trap 'rm -rf "$out"' EXIT
sh tests/prepare.sh "$out" Profile "$base"
# Keep the same compiler and underlying test data across both revisions.
(cd "$out"; blood build --release --opt=z --lto=thin -o bench)
test -x "$out/bench"
for n in 1 2 3; do "$out/bench"; done
