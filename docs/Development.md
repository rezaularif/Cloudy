# Building Cloudy

[Back to Cloudy](../README.md) · [Performance measurements](../PERFORMANCE.md) · [Artwork credits](../macos/Icons/NOTICE.txt)

[Blood](https://blood-lang.org/) owns app state, views, analytics queries, response parsing, plan calculations and tab motion. The Objective-C bridge connects Blood to AppKit, Core Animation, URLSession and Keychain. Animations respect Reduce Motion.

## Local build

Use an Apple silicon Mac, Xcode Command Line Tools with Apple Clang 17 or later, Python 3 and the Blood version pinned in [package.blood](../package.blood). The scripts include `~/.blood/bin` in the search path. [rimage](https://github.com/SalOne22/rimage) is optional for packaging smaller icons and illustrations.

```sh
./test.sh
tests/screens.sh
./build.sh --dmg
open build/Cloudy.app
```

The first build downloads a pinned, checksum-verified Sparkle SDK to the user cache. The build converts AVIF artwork to PNG for faster panel startup. It signs and verifies the app and writes a ZIP archive. The optional `--dmg` flag also creates and verifies the disk image.

If the login keychain has one Developer ID Application identity, the script uses it. Set `CLOUDY_SIGN_IDENTITY` to select a specific identity. A fresh installation without a certificate can build with an ad hoc signature. Ad hoc builds omit the updater and macOS may request Keychain access again after a rebuild. Notarization is a separate step.

## Test without a Cloudflare account

| Command | Coverage |
| --- | --- |
| `./test.sh` | Check and lint production sources, run Blood tests, then exercise the native bridge with simulated HTTP responses and a disposable Keychain item. The login keychain must be unlocked. |
| `tests/screens.sh` | Render light and dark captures into `build/` with the test-only entry point. |
| `tests/stress.sh` | Exercise 34 synthetic accounts with isolated preferences and an in-process Cloudflare API. Add `--dark`, `--tabs`, `--windows` or `--worker-windows` to target a workload. |

The fixture data and test entry points stay out of the packaged app.

## Publish a signed update

For forks, set `CLOUDY_UPDATE_REPOSITORY=owner/repo` and `CLOUDY_UPDATE_PUBLIC_KEY` to the fork’s public key before building. Set `CLOUDY_UPDATE_REPOSITORY=` to omit the updater. Keep the same team, bundle identifier and update key across releases. Keep private keys out of the repository.

1. For a new signing account, run `sdk=$(sh tools/sparkle.sh)` and `"$sdk/bin/generate_keys" --account app.cloudy.workers` once. The key lives in Keychain.
2. In [Info.plist](../macos/Info.plist), set the public version and increase `CFBundleVersion` for every distributed build. Sparkle uses this number to order updates. Keep `CloudyReleaseNote` to ten short lines including headings. A trailing colon marks a heading. Check the notes at 60%.
3. Run the tests and build a Developer ID signed DMG with `./build.sh --dmg`.
4. Configure the Cloudy notary profile with `xcrun notarytool store-credentials Cloudy` or set `NOTARY_PROFILE` to an existing profile. Run `tools/prepare-release.sh` to notarize, staple, validate and sign the update feed.
5. Publish the matching `Cloudy.dmg` and `appcast.xml` from `build/releases/v<version>/` to a stable GitHub Release tagged `v<version>`. Keep both filenames unchanged. Verify the update from an older installed copy.
