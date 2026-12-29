#!/bin/sh
# Stage one isolated UI workload. No source in the working tree is rewritten.
set -eu
out=$1
workload=$2
base=${3:-.}
sh tools/sparkle.sh >/dev/null
sh tools/prepare-assets.sh
mkdir -p "$out/build"
cp -R "$base/src" "$base/macos" "$base/package.blood" "$out/"
cp -R build/SparkleHeaders "$out/build/"
cp tests/Driver.blood "$out/src/Launch.blood"
cp tests/Fixtures.blood "$out/src/"
cp "tests/$workload.blood" "$out/src/"
sed -i '' '1i\
#define CLOUDY_TEST 1
' "$out/macos/Bridge.m"
case "$workload" in
    Screens|Stress)
        cp tests/Capture.h "$out/macos/"
        echo '#include "Capture.h"' >> "$out/macos/Bridge.m"
        sed -i '' '/^extern service Mac {/a\
    fn capture(name: [u8]) = "cloudy_capture";
' "$out/src/Mac.blood"
        ;;
    Measure)
        # Keep only the measurement panel open if another app takes focus.
        # The status item still exercises the actual dismissal path.
        cat >> "$out/macos/Bridge.m" <<'EOF'
void cloudy_measure_begin(void) { capturing=NO;createStatusItem(); }
void cloudy_measure_show(void) { cloudy_show();panel.delegate=nil; }
EOF
        sed -i '' '/^extern service Mac {/a\
    fn measure_begin() = "cloudy_measure_begin";\
    fn measure_show() = "cloudy_measure_show";
' "$out/src/Mac.blood"
        ;;
esac
