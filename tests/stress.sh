#!/bin/sh
# Build a throwaway release binary with an in-process Cloudflare substitute.
set -eu
cd "$(dirname "$0")/.."
export PATH="$HOME/.blood/bin:$PATH" MACOSX_DEPLOYMENT_TARGET=15.0
mkdir -p build
out=$(mktemp -d build/stress.XXXXXX)
trap 'rm -rf "$out"' EXIT
sh tests/prepare.sh "$out" Stress
cp tests/AccountsFixture.h "$out/macos/"
sed -i '' '/^extern service Mac {/a\
    fn live() -> i32 = "cloudy_live";\
    fn check_tab(code: i32, index: i32, first: i32) = "cloudy_check_tab";\
    fn measure_window(expected: i32) = "cloudy_measure_window";\
    fn fixture(step: i32) = "cloudy_fixture";\
    fn expect(ok: i32, label: [u8]) = "cloudy_expect";
' "$out/src/Mac.blood"
# The 34 pre-existing connections use distinct synthetic keys. The new
# connection exercises the real save/read/delete path in a unique service.
sed -i '' '/^static void cloudRequest/i\
static NSData *fixtureToken(NSString *key,BOOL interactive){\
    if([key hasSuffix:@"0035"])return readTokenForRequest(key,interactive,generation);\
    if([key isEqual:@"analytics"])key=@"00000000000000000000000000000001";\
    return [[@"offline-" stringByAppendingString:key] dataUsingEncoding:NSUTF8StringEncoding];\
}
s/:readTokenForRequest(key,useField==2,serial)/:fixtureToken(key,useField==2)/' "$out/macos/Cloudflare.h"
sed -i '' 's/readToken(self.key)/fixtureToken(self.key,NO)/' "$out/macos/Activity.h"
echo '#include "AccountsFixture.h"' >> "$out/macos/Bridge.m"
(cd "$out" && blood build --release -o stress)
"$out/stress" "$@"
