# Cloudy performance and interaction review

Tested on an Apple M4 Pro with macOS 27.4, using arm64 release builds of Blood 0.0.25. The bundled offline preview provides a repeatable workload. No real token, network latency, or Cloudflare response time is included in these measurements.

## 0.0.6 range switching

The previous dashboard showed the old chart and Worker rows under a newly selected time range until the network response arrived. Cloudy now renders placeholders for range-dependent data while keeping the quota and range control visible. Another selection cancels the pending request. A completed read fills the panel and a failed read restores the last successful range with an error.

On the same Mac, three release-mode runs of `tests/profile.sh` measured the median of 100 layout passes per run. The pending dashboard took **0.968 ms** per pass, down from **1.577 ms**. This measures view construction only. Network latency and display presentation are outside this benchmark. The 128-Worker parser took about 60 µs. The normal dashboard remained around 1.7 ms.

## Earlier dashboard results

| Measurement | Earlier app | Current app |
| --- | ---: | ---: |
| Dashboard layout, median | 7.002 ms | 1.693 ms |
| Parse 128 Workers, median | 46 µs | 58 µs |
| Visible dashboard after settling | 43.7 MB | 30.8 MB |
| Peak through first dashboard display | 191.7 MB | 39.1 MB |
| CPU time at first and second idle samples | 0.25 s → 0.25 s | 0.15 s → 0.16 s |

The median time to prepare the dashboard fell by 76%. These are view construction times. Drawing, animation and networking are separate. The current parser spends an extra 12 microseconds on the 128-Worker sample. Each benchmark run parsed 50 responses containing a total of 6,400 rows and prepared the overview 100 times. Timings are medians across three runs of each version. The previous layout measurements were 7.308, 6.677 and 7.002 ms. The current measurements were 1.669, 1.693 and 1.707 ms.

The navigation test opens All metrics, returns to the dashboard, opens Activity history, returns and switches to Paid. A development build using the default drawing path reached 171 MB during these transitions. The current release reached **51.7 MB** and settled to **36.6 MB** seven seconds later. These values are macOS physical footprint readings from `vmmap`. The peak is an observation for these screens. It can vary with display resolution, graphics allocations, system load and account data. A large live account, API retries and optional polling need separate long-running measurements. The short idle samples showed the main thread waiting for events. They do not establish zero CPU use or rule out leaks.

## Implementation

- A native borderless panel releases its backing store when closed. When hidden, the app updates the menu display without rebuilding the dashboard.
- A single bitmap holds static artwork and text. AppKit controls, chart hover and small Core Animation layers remain interactive. Drawing the static content this way used about 8 MB more on first display than the 27 MB intermediate version, but it removed the much larger graphics allocation during navigation.
- Automatic analytics refresh defaults to five minutes. Build monitoring starts only when enabled, batches Worker tags and speeds up checks on active builds. Access failures pause automatic retries that would need user authorization.

## Checks

- Passed 18 Blood tests at the time of profiling, type checking, lint, and native integration tests using a disposable Keychain item and in-process HTTP responses. Covered token handling, permission denial, build transitions, deployment status, theme selection and refresh geometry.
- The build checks the frames of interactive controls in light and dark captures. A delayed offline response exercised the refresh button through the spinner, completion animation and return to idle.
- Used the app with an isolated profile to preview Light and Dark, cancel, save, navigate and quit. Tested a 370 × 594-point simulated visible area. The dashboard reduced the Worker list and retained readable counts and accessible actions.
- Verified the app signature and ZIP integrity, and compared the designated requirement after rebuilding. The signed local builds matched. No Cloudflare deployment was started for these tests.

## Update build checks

Cloudy 0.0.3 (build 8) prepared the offline dashboard layout in **1.56 ms** on an M4 Pro. Across three runs of 100 layouts each, the per-layout averages were 1.556, 1.552 and 1.572 ms. The median was 1.556 ms. Parsing a 128-Worker response averaged 56 µs in each run. These timings exclude drawing, network latency and live update checks.

The 1.2.0 suite includes 20 Blood tests and native checks for an unavailable feed, a single restart action and recovery after an aborted installation. With the update controls included in the 1.1.0 baseline, the three offline layout runs measured 1.565, 1.589 and 1.567 ms. Parsing 128 Workers took 57, 57 and 56 µs. The offline benchmark skips the live Sparkle service.

## Repeat locally

```sh
./test.sh
./build.sh
tests/profile.sh . current
tests/measure.sh build/Cloudy.app/Contents/MacOS/Cloudy current
NAVIGATE=1 tests/measure.sh build/Cloudy.app/Contents/MacOS/Cloudy navigation
```

Leave the preview visible until the script exits. The navigation test uses macOS Accessibility permission to press controls only in its own preview process. The measurement script checks that the preview window is on screen before sampling. The traces are written under `build/profiling/`. Use a saved source tree as the first argument to `tests/profile.sh` to compare a previous version.
