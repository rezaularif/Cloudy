# Cloudy performance and interaction review

The scripts in `tests/` build temporary executables with offline data. The production app ships without those fixtures. Timings exclude live Cloudflare requests.

## Workers and Pages preview · January 2, 2027

The two local previews ran on the same Apple M4 Pro with macOS 27.4. Both used Blood 0.0.30 and the shipping arm64 compiler options (`--release --opt=z --lto=thin`). Each number is the median of three run averages from `tests/profile.sh`. The Pages workload has 1,000 projects across two accounts, with two domains per project.

| Work per operation | Earlier preview (16.1) | Updated preview (16.3) | Time saved |
| --- | ---: | ---: | ---: |
| Switch between Pages and Both, layout and canvas | 13.910 ms | 4.264 ms | 69% |
| Repaint Pages | 12.617 ms | 2.480 ms | 80% |
| Repaint Both | 8.068 ms | 3.124 ms | 61% |
| Change the dashboard option in Settings, layout | 0.887 ms | 0.554 ms | 38% |
| Lay out filtered projects | 0.589 ms | 0.362 ms | 39% |
| Lay out Workers | 0.394 ms | 0.253 ms | 36% |
| Lay out Pages | 0.440 ms | 0.276 ms | 37% |
| Lay out Both | 0.455 ms | 0.294 ms | 35% |

Each run alternates products 20 times, paints each warmed canvas 40 times and repeats each layout 100 times. The offscreen measurement uses Cloudy's normal IOSurface drawing path. It excludes event delivery, animation duration and final screen presentation. Parsing 128 Workers took 73 µs before and 72 µs after.

Time sampling located repeated drawing of the header dots and gradients, native menu construction and layout of button bezels. Cloudy now draws the dots individually and reuses a single header raster while the panel is open. It discards the raster on dismissal and redraws it when size, display scale or appearance changes. Product tabs share one header and viewport. Settings menus can reuse a matching set of choices. Pages transfers completed results to the dashboard and computes each account's search match once per query.

### Interaction checks

The old 60% multi-account window went from 579 to 144 points tall when opening an uncached Pages tab. The updated panel stays 462 points tall for that sequence. Longer content scrolls inside it. The native `--tabs` workload rapidly switches products and Settings tabs at ten sizes, with charts on and off. It covers a single account, 34 accounts, permission denial and recovery. In each appearance, all 672 samples kept both the panel and the active control in place within each tab group.

The stress harness handled 2,440 simulated requests per appearance. The Worker chart test completed 360 metric switches and 4,320 hover checks. The median switch took 1.17 ms and the 95th percentile was 2.02 ms. These time the event handler through the Core Animation flush.

In the 34-account window test, physical footprint measured 32.5 MiB at 100%, settled at 45.5 MiB at 150%, and settled at 36.8 MiB after returning to 100%. A five-second idle sample of the installed preview with the panel closed showed a 17.5 MB physical footprint and unchanged CPU time. This short idle sample excludes scheduled refreshes and does not establish long-term memory use.

The prior measurements below used Blood 0.0.25.

## 0.0.9 Worker metrics and performance

The native Worker test ran 180 selections across five window sizes, with 36 per size, 2,160 hover updates and 15 panel openings. It used a seven-day series in a release-mode test binary. Each measurement starts when the app handles the selection and ends after AppKit displays pending changes and flushes the Core Animation transaction. It excludes the animation duration, input delivery and network time.

| Window size | Chart update (bitmap), median | Chart update (GPU layer), median | Chart update (GPU layer), p95 |
| --- | ---: | ---: | ---: |
| 60% | 7.24 ms | 1.09 ms | 2.45 ms |
| 80% | 6.32 ms | 1.57 ms | 2.25 ms |
| 100% | 7.77 ms | 1.47 ms | 2.52 ms |
| 120% | 8.93 ms | 1.37 ms | 2.38 ms |
| 140% | 9.18 ms | 1.42 ms | 2.51 ms |

The Worker chart now renders with a `CAShapeLayer` line and masked `CAGradientLayer` fill instead of repainting a software bitmap on each metric switch, and `CloudCanvas` renders into an `IOSurface` backing. At 140% the Worker panel footprint settled at 34.0 MiB (down from 77.5 MiB) and dropped to 33.5 MiB on dismissal. In `tests/stress.sh --windows` across all five sizes, the 140% dashboard/Worker list measured 36.1 / 36.7 MiB (down from 77.7 / 87.0 MiB), the virtualized 34-account picker and Settings measured 35.5 / 35.3 MiB, and returning to 100% settled at 32.9 MiB. In `tests/measure.sh`, the isolated dashboard settled at 25.8 MB (26.1 MB peak, 0% idle CPU). In `tests/profile.sh`, dashboard layout averaged 358 µs, pending range-change layout 151 µs, and parsing 128 Workers 56 µs.

The 34-account stress run made 2,074 in-process requests per appearance. It checked account routing, comparison and chart loading, range cancellation, denial of SQL access and recovery. Account picker layout averaged 528 µs (down from 3,770 µs), and sorting by error rate across 34,000 Workers averaged 0.978 ms.

## 0.0.8 multiple accounts

The release-mode stress test used 34 synthetic accounts and 684 active Workers. Each of the light and dark runs made 2,064 in-process HTTP requests. The test checked that the credential matched the account on every request. It exercised duplicate Worker names, partial and complete outages, recovery, 80 quick range selections, every Worker page at all five sizes, and adding and removing an account. A separate upgrade scenario went from one saved connection to two and back to one.

The update tests checked the **Update Now** and **Updating…** states at each of the five window sizes in light and dark mode. They verified that the account filter stays in the header and the update button sits beside activity history in the footer. A separate launch test checked the four-line note on first upgrade, dismissal, relaunch, and a clean install. It also clicked the version twice to reopen the notes. Tests in Settings verified that opening and closing the notes preserved unfinished edits.

With build monitoring enabled, 33 accounts returned 667 builds and one denied access. Cloudy kept the successful results, showed the newest 160 entries for the combined view, then returned all 16 builds from the selected account. The test also checks cancellation during manual Keychain authorization, refresh while the picker is open, and access to history when analytics fails.

| Layout at 100% | Light | Dark |
| --- | ---: | ---: |
| Dashboard | 1.92 ms | 2.13 ms |
| Worker list | 2.53 ms | 2.41 ms |
| Filtered Worker list | 2.50 ms | 2.45 ms |
| Account picker | 3.77 ms | 4.73 ms |

Each cell is the mean of 100 layout passes. These timings exclude drawing and network latency. A separate in-memory workload combined and ranked 34,000 Worker rows in 2.38 ms in the light run. Sorting the full set by error rate averaged 0.98 ms. Filtering to 1,000 rows and sorting them averaged 0.42 ms. Across 20 repeated refreshes of 684 Workers, physical footprint sampled every fourth refresh was 69.2, 54.2, 54.2, 54.2 and 54.2 MiB.

### Memory during resizing

Each run opened the 60% dashboard first, then switched between the dashboard and Worker list at all five sizes in one process. The measurements below are physical footprint one second after each transition. Both runs used the same sample accounts and screen. The first 60% sample includes startup costs.

| Size | Dashboard in points | Dashboard before | Dashboard after | Worker list after |
| --- | ---: | ---: | ---: | ---: |
| 60% | 240 × 539 | 97.1 MiB | 26.3 MiB | 28.5 MiB |
| 80% | 320 × 618 | 38.0 MiB | 35.2 MiB | 34.8 MiB |
| 100% | 400 × 673 | 45.6 MiB | 42.8 MiB | 47.8 MiB |
| 120% | 480 × 808 | 188.9 MiB | 57.7 MiB | 65.0 MiB |
| 140% | 560 × 943 | 185.5 MiB | 77.7 MiB | 87.0 MiB |

Removing the badge in a diagnostic build reduced the first sample to 25.9 MiB. The release now converts the badge and setup illustration to PNG during packaging. Disabling page animations left the 120% spike unchanged, while removing the chart lowered it to 59.6 MiB. Cloudy now draws the chart line, grid and gradient in the existing dashboard bitmap. A separate view handles the marker and tooltip. Dashboard captures matched the originals pixel for pixel, and native tests checked the hover position at all five sizes.

After six more seconds the 140% dashboard settled at 77.3 MiB. Returning to 100% through the account picker and Settings left 79.3 MiB in use. A second run repeated the five sizes four times with half-second samples. The 140% Worker list measured 87.0, 89.1, 89.2 and 89.4 MiB. The app retained some memory after resizing. These short runs cannot establish a long-term bound.

Three single-account benchmark runs gave medians of 1.597 ms for dashboard layout, 0.929 ms during a range change and 57 µs for parsing 128 Workers.

The notarized app’s offline preview measured 36.0 then 35.3 MB with the panel open. CPU time stayed at 0.16 seconds over the eight-second interval. The main thread was waiting for events. The preview peaked at 56.0 MB while navigating through metrics, activity history and the Paid dashboard, then settled at 41.8 MB. Closing the panel reduced the footprint to 32.3 MB with the menu bar app still running. CPU time was 0.32 seconds in both closed-panel samples, six seconds apart. These short idle samples exclude live traffic.

## 0.0.7 window sizing

An isolated release-mode test loaded the Paid dashboard with 128 sample Workers. Each size ran in a fresh process. The table shows the visible panel in points and the macOS physical footprint six seconds after opening it. The display had room for all three top Worker rows at every size.

| Window size | Dashboard | Physical footprint |
| --- | ---: | ---: |
| 60% | 240 × 437 | 27.4 MiB |
| 80% | 320 × 582 | 31.7 MiB |
| 100% | 400 × 727 | 36.9 MiB |
| 120% | 480 × 873 | 43.2 MiB |
| 140% | 560 × 1,018 | 50.5 MiB |

A separate run switched sizes in sequence, cancelled and saved edits, read back the saved profile, and opened page eight of the Worker list at each size. Short samples taken 750 ms after transitions reached **193.6 MiB** on the 140% dashboard. The next sample on the Worker list was 94.2 MiB. These measurements include transient display allocations. The fresh-process figures above do not establish a bound on memory during repeated resizing.

At the default size, `tests/measure.sh` reported a settled footprint of 37.0 MB for the signed offline preview, compared with 37.6 MB for 0.0.6 on the same Mac. Peak readings were 108.9 MB and 109.2 MB respectively. CPU time moved from 0.15 s to 0.16 s between the two idle samples on 0.0.7. After navigating through metrics, history and the Paid dashboard, the footprint settled at 43.4 MB.

Three `tests/profile.sh` runs gave median times of **1.577 ms** for dashboard layout, **0.910 ms** for a pending range change and **56 µs** for parsing 128 Workers. These timings exclude drawing and network requests.

The build rendered Settings, the dashboard and the full Worker list at all five sizes in both appearances. Native tests exercised drag snapping, clicks on labels, arrow keys, accessibility increments, display constraints and scrolling. Isolated launches checked that the release note appears on upgrade, skips a fresh install and stays hidden after restarting, including when the user quits without closing the note.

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
tests/screens.sh
./build.sh
tests/profile.sh . current
tests/stress.sh
tests/stress.sh --dark
tests/stress.sh --tabs
tests/stress.sh --tabs --dark
tests/stress.sh --windows
tests/stress.sh --worker-windows
tests/measure.sh current
NAVIGATE=1 tests/measure.sh navigation
```

Leave the test window visible until the script exits. The navigation test uses macOS Accessibility permission to press controls only in its own process. The script checks that the window is on screen before sampling and writes traces under `build/profiling/`. To compare revisions, pass a compatible saved source tree as the first argument to `tests/profile.sh`.
