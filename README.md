# Cloudy — Cloudflare Workers and Pages for macOS

Monitor Workers and Pages from your Mac menu bar. Check your Workers quota, spot errors, see visits to your Pages projects, and follow deployments. Cloudy uses read-only access to Cloudflare.

[Download Cloudy for Apple silicon](https://github.com/rezaularif/Cloudy/releases/latest/download/Cloudy.dmg) · macOS 15 or later · [Release notes](https://github.com/rezaularif/Cloudy/releases/latest)

<a href="https://www.producthunt.com/products/cloudy-7?embed=true&amp;utm_source=badge-top-post-badge&amp;utm_medium=badge&amp;utm_campaign=badge-cloudy-2dc2679c-e3e2-4ddc-bb5e-7de8b4f253cb" target="_blank" rel="noopener noreferrer"><img alt="Cloudy — #4 Product of the Day on Product Hunt" width="250" height="54" src="https://api.producthunt.com/widgets/embed-image/v1/top-post-badge.svg?post_id=1387637&amp;theme=light&amp;period=daily&amp;t=1798868173685"></a>

[![Cloudy in the Mac menu bar showing requests left today, error rate, CPU time, and build status for each Worker](Design/Social/Cloudy-Menu-Bar@2x.jpg)](Design/Social/Cloudy-Tour@2x.jpg)

[View the full tour](Design/Social/Cloudy-Tour@2x.jpg) · [Multiple accounts](Design/Social/Product-Hunt/02-Multiple-accounts.png) · [Worker metrics](Design/Social/Product-Hunt/03-Worker-metrics.png) · [Builds and deployments](Design/Social/Product-Hunt/04-Build-status.png) · [Window size](Design/Social/Product-Hunt/06-Window-size.png)

## Start

Open the disk image, drag **Cloudy** into **Applications**, then launch it from there. The cloud icon in the menu bar opens the popover. Cloudy has no Dock icon. Connect a Cloudflare account to load live analytics. The packaged app contains no sample Workers or simulated activity.

1. Copy your 32-character **Account ID** from Cloudflare. A zone ID cannot be used here.
2. **Create token** opens [Cloudflare API Tokens](https://dash.cloudflare.com/profile/api-tokens) alongside a floating guide. Choose **Start from scratch** and add an **Account** policy. Set **Include** to the one account you want to monitor. Under **Analytics & Logs**, choose **Account Analytics → Read**. For Pages, also add **Developer Platform → Cloudflare Pages → Read**. Leave **Edit** unchecked.
3. For automatic plan detection, optionally enable **Account & Billing → Billing → Read**. Leave **Edit** unchecked. [Billing Read](https://developers.cloudflare.com/fundamentals/api/reference/permissions/) also grants access to invoices and your billing profile. Cloudy only queries [account subscriptions](https://developers.cloudflare.com/api/accounts/subscriptions/methods/get/). Skip this permission to use **Analytics only**.
4. Continue to the summary, create your token and paste it into Cloudy. Click **Connect account**. Cloudy saves the token in Keychain only after a successful analytics read. **Settings → Cloudflare accounts** shows the detected Workers plan. You can replace a token or disconnect an account there. Disconnecting removes its local credential. Disconnecting the last account clears local settings. You can separately revoke the token in Cloudflare.

**Upgrading from an earlier version?** Your saved token and preferences carry over. The old manual plan and billing date are ignored. If you added Billing Read to the same token, press **⌘R** on the dashboard. You do not need to paste the token again. Workers plans apply to the account. A Pro domain alone does not activate Workers Paid.

On the Workers dashboard, hover over the menu bar icon to see your estimated requests used and how many are left or over the included allowance. The menu bar can show requests used, quota percentage, estimated Standard cost on Paid, or the icon alone. Refresh is every five minutes by default. **Settings → General → Auto-refresh** also offers one minute, fifteen minutes, or manual. With automatic refresh enabled, reopening the popover can refresh data over a minute old. Click the circular arrow or press **⌘R** while the dashboard is open to refresh immediately. Open **Settings → General → Appearance** and choose **System** (the default), **Light**, or **Dark**. The panel previews the change immediately. Select **Save changes** to keep it or **Cancel** to restore the saved theme. Use **Quit Cloudy** in Settings or press ⌘Q while the panel is focused. Quitting keeps your connection. **Disconnect account** has a separate confirmation.

On the Workers dashboard, the large number is requests used today on Free, or used this cycle on Paid. The line under the meter shows the remaining allowance or overage. On shorter displays the list shows fewer rows. Use **View all** to reach every returned Worker. Taller views scroll.

## Workers and Pages

Select **Workers**, **Pages**, or **Both** at the top of the dashboard. Cloudy remembers the last selection and starts with Workers for existing accounts. Switching tabs keeps the window in place. If you switch back within a minute, Cloudy can reuse data for the same account and time range. Press **⌘R** to refresh immediately. In **Settings → General → Dashboard**, choose the same view, decide which product appears first in **Both**, and turn activity charts on or off. The menu bar can show page views or production Function requests when Pages is visible.

To add Pages to a connected account, edit its token in [Cloudflare API Tokens](https://dash.cloudflare.com/profile/api-tokens). Keep **Account Analytics → Read**, add **Developer Platform → Cloudflare Pages → Read**, leave **Edit** unchecked, and press **⌘R** in Cloudy. If you created a new token, replace the saved token in **Settings → Cloudflare accounts**.

- **Pages** lists up to 1,000 projects per account. Choose **View all** to search by project, domain, or account. Select a project to see its charts, production deployment, latest build or preview, and links to its site and Cloudflare history. Enable **Deployment status** to show the latest result in the list.
- **Page views and visits** come from [Cloudflare Web Analytics](https://developers.cloudflare.com/pages/how-to/web-analytics/) for each project’s production hostname and custom domains. If you see a dash, check that Web Analytics is enabled and try a longer time range.
- **Function requests and errors** cover [production Pages Functions](https://developers.cloudflare.com/pages/functions/metrics/). A static page view can happen without a Function invocation. A dash means no measurement was available. Select a metric to chart it over the last 30 minutes, hour, day, or week.
- **Both** uses the same time range for the two products and keeps their totals separate. Workers remain visible if a token needs Pages access.

## Multiple Cloudflare accounts

Open **Settings → Cloudflare accounts → Add account** and enter another account ID and read-only token. Give the account a local name such as Work or Personal, or leave it blank for a numbered name. Select an account in Settings to rename it, pin it in the filter, replace its token, or disconnect it. Search the settings list by account name or ID.

Cloudy starts on **All accounts** when you have more than one connection. Use the account filter on the dashboard, Worker list, Pages project list, or activity history to select one. Each Worker shows its account, including when two accounts use the same script name. Search the Worker list and activity history by account or Worker name. With one account, Cloudy hides the filter and account labels.

**All accounts** totals Worker requests, errors, and subrequests separately from Pages traffic for the selected time range. Select one account for its own plan period, quota, costs, and detailed metrics. If some accounts fail to refresh, Cloudy flags the partial results and keeps showing data from the others. If all fail, it keeps the last successful snapshot for that selection and shows an error.

## Window size

Open **Settings → General → Window size → Resize**. Drag the slider, click a percentage, or use the arrow keys. The slider has ten stops from 60% to 150% in 10-point increments. The window changes size when you release the slider. At 100% the panel is 400 points wide. The menu bar icon stays the same size.

**Done** hides the slider. Choose **Save changes** to keep the size across launches or **Cancel** to restore the saved size. Cloudy keeps the panel inside the current display and lets you scroll when needed.

## Open at login

Cloudy starts automatically only if you add it to Login Items. Open the installed app from Applications, then choose **Settings → General → Startup → Open at Login**. Drag the Cloudy icon from the floating guide into **Open at Login** in System Settings. You can also click **+** under the list and choose Cloudy in Applications. Check that Cloudy appears in the list once.

Once macOS confirms startup is enabled, the guide shows **Added to Login Items** and a green check appears beside **Startup** in Cloudy. A gray row means startup is off. If approval is pending, choose **Review Login Items**. Opening the guide alone leaves your login items unchanged.

After you sign in to your Mac, Cloudy appears in the menu bar. To turn this off, choose **Manage Login Items**, select Cloudy in the list and click **−**.

## Build and deployment status

In **Settings → General → Build status**, turn on the switch and select **Save changes**. This is off by default. For build monitoring, keep Account Analytics Read and open **Developer Platform** in the same account policy. Find **Workers** and check only **Metadata Read**. Leave **Content Read**, **Edit**, and **Admin** unchecked. The [Workers role](https://developers.cloudflare.com/workers/authorization/workers/) can also read settings, logs and traces. Cloudy only requests script metadata, latest builds and active deployments. It does not request source, secrets or logs. Leave build monitoring off if you only want traffic analytics.

If the dashboard says **Check build access**, choose **Review access → Manage API tokens**. Cloudflare can return traffic while hiding every Worker from the metadata list. Edit the existing token, check the account and **Developer Platform → Workers → Metadata Read**, then save in Cloudflare and press **⌘R** in Cloudy. You only need to paste a token again if you replaced it. An empty list is checked again in five minutes in automatic mode. An explicit access denial pauses build checks until you refresh.

Hover over the menu bar icon for the Worker name and state. The icon changes while keeping your chosen menu value visible. Open **Activity history** to see the latest available build and deployment records and recent request counts. The blue check means a build passed. The green check requires a deployment serving traffic. Both checks return to the normal cloud after five seconds. Refreshing the same result leaves that timer alone. The deployment remains in Activity history. An active build takes priority. Failure badges last up to 30 minutes. Canceled, skipped and partial rollouts stay visible for up to 10 minutes unless a newer event replaces them.

Cloudy polls [Workers Builds](https://developers.cloudflare.com/api/builds/latest/methods/get/) about once a minute, with up to 20 tags per call. Known active builds get faster checks roughly every 15 seconds. It refreshes the Worker list every five minutes or when you request a refresh, and checks [deployments](https://developers.cloudflare.com/api/workers/deployments/methods/list/) on recent script changes and successful builds. Manual refresh mode makes an initial read and waits for you to refresh. There is no streaming connection. Very short builds can complete between checks. External CI progress is outside Workers Builds, though its deployment may still appear. Cloudy checks up to 1,000 scripts per account and shows up to 160 records for the selected accounts. The menu bar badge tracks activity across all monitored accounts even when the dashboard is filtered.

## Reading the numbers

- **Account usage** covers the detected plan period. Free resets at midnight UTC and includes 100,000 requests per day. Paid Standard includes 10 million requests and 30 million CPU milliseconds per monthly cycle. Cloudy reads the plan and Paid cycle dates from account subscriptions. Allowances and unit prices come from published plan rules bundled with Cloudy. Remaining quota and cost are local estimates based on live analytics. Without a verified plan, Cloudy shows today’s requests and active Workers, and hides allowances, plan limits and cost estimates.
- **Activity** covers the last 30 minutes, hour, day, or week. The two shortest ranges use one-minute buckets, the day uses 15-minute buckets and the week uses hourly buckets. Hover over a point to see its UTC time. Recent buckets can change as requests arrive. The first and last buckets may be partial. Empty invocation buckets show zero. Rate and timing charts leave a gap when there are no measurements. **All metrics** opens account details. Click a Worker for its own metrics. The list shows up to 1,000 active scripts per account, sorted by requests. Use **View all** to search or sort by error rate. The list keeps your position when you return from a Worker. It shows ten Workers per page. With multiple accounts, smaller windows show six to nine rows from 60% through 90%. [See page eight of a 128-Worker example](Design/Screens/29-All-Workers-Page-8@2x.avif). When you change the time range, placeholders cover only the numbers that are loading. Choose another range at any time to cancel the pending read. Five-minute counts and 15-minute sparklines appear when enough data is available. Late in long billing cycles, the query prioritizes full-period usage over additional traffic groups.
- **Worker activity** shows invocations, error rate, and P99 request duration, CPU time, wall time and startup time. Click any available metric to chart it over the same range. The orange dot identifies the selection. Hover for the full metric name, the previous value or a UTC chart reading.
- **Changes** compare the selected period to the immediately preceding period of equal length. Cloudy divides the current value by the previous value, subtracts one, then multiplies by 100. It uses the unrounded inputs from Cloudflare. The change in error rate compares the two rates. A dash means a measurement or a valid comparison is unavailable, including a zero baseline.
- **Invocation errors** exclude successful invocations and client disconnects. Response stream failures count as errors. Cloudy divides failed invocations by total invocations for the selected range. **Outcomes** shows the share of each runtime result, including client disconnects. **Triggers** and **HTTP** show invocation types and response codes. A Worker can run successfully and return HTTP 500. See [Cloudflare’s error definitions](https://developers.cloudflare.com/workers/observability/errors/).
- **Data availability** depends on account permissions. The Worker view uses [Cloudflare Analytics SQL](https://developers.cloudflare.com/analytics/sql-api/) for production invocations across versions. It requests weighted P99 measurements for the entire period and each chart interval. Startup time includes only reported starts. If SQL is unavailable, Cloudy can still show GraphQL counts and timings and reconstruct the error rate from complete outcomes. Missing measurements stay unavailable. The directory uses the same outcome rules when the rows cover all invocations for a Worker. Otherwise it retains the GraphQL error count.
- **Estimates** use Cloudflare's [Workers GraphQL analytics](https://developers.cloudflare.com/analytics/graphql-api/tutorials/querying-workers-metrics/). Adaptive sampling, reporting delays, and differences between invocations and chargeable requests can cause discrepancies. A failed refresh preserves the last successful snapshot and shows an error. Check Cloudflare for authoritative balances and invoices.
- **Paid cost** uses the $5 monthly base plus $0.30 per million excess requests and $0.02 per million excess CPU milliseconds. It excludes other products, taxes, negotiated rates, and adjustments. Cloudy supports Workers Free and Standard. Enterprise and legacy contracts may have different rates. See [Workers pricing](https://developers.cloudflare.com/workers/platform/pricing/) and [Workers limits](https://developers.cloudflare.com/workers/platform/limits/).

## Does refreshing cost money?

Cloudy queries Cloudflare's management APIs directly. A refresh never invokes your Worker or starts a build. Based on [Workers pricing](https://developers.cloudflare.com/workers/platform/pricing/) and [Builds pricing](https://developers.cloudflare.com/workers/ci-cd/builds/limits-and-pricing/), there is no separate per-refresh charge listed. These reads count against [GraphQL limits](https://developers.cloudflare.com/analytics/graphql-api/limits/) and the [shared API rate limit](https://developers.cloudflare.com/fundamentals/api/reference/limits/). A single GraphQL request can contain multiple query nodes. Opening or refreshing one Worker also makes two read-only SQL requests, one for the current and previous totals and one for all six series. Switching charts uses the result already in memory.

## Automatic updates

Official builds check for a new signed release in the background. Once Cloudy has downloaded and verified an update, a green **Update Now** button appears on the left side of the dashboard footer. The account filter stays in place and activity history remains available on the right. Hover over it to see the new version. Click once to install the update and restart Cloudy. The button reads **Updating…** until Cloudy closes. You can also keep monitoring and let the update finish when you quit. Settings shows the installed version. A missing release, unreachable feed or failed check leaves the dashboard alone.

On the first launch after an update, Cloudy opens with a short **What’s new** note showing the installed version and release highlights. Close the note with **×** or dismiss the panel. The note opens automatically once per updated build and works offline. Click the version number in Settings to read it again at any time.

Cloudy uses [Sparkle](https://sparkle-project.org/) to check the latest stable GitHub Release, normally every four hours. The signed feed is bound to this app and the downloaded disk image must have a valid update signature before extraction. An ordinary branch push does not update installed copies.

## Privacy

Cloudy checks the account’s subscriptions at startup, when connecting credentials, and on manual refresh. Automatic refresh rechecks a detected plan after four hours or at the end of a paid period. Only the tier and period are retained in memory. If access is denied or the response is inconclusive, analytics still work. Cloudy sends queries by HTTPS POST to `https://api.cloudflare.com/client/v4/graphql` and, for individual Workers, `https://api.cloudflare.com/client/v4/accounts/{account_id}/analytics/sql`. When Pages is selected, Cloudy reads the project list and individual projects from the Pages API. It keeps only the metadata needed for the dashboard and discards configuration secrets. Optional Worker build monitoring uses GET on the same API host for the account's Worker list, latest builds and deployments. All Cloudflare calls use an ephemeral URLSession. Cloudflare requests reject redirects. Sparkle contacts GitHub and its release asset hosts separately. It never receives your Cloudflare account or token. The app has no Cloudflare write operations, embedded secrets, telemetry, or backend. Account IDs, local names, pins, and display preferences are in macOS user defaults. Metrics stay in memory. Each connection has its own Keychain item. Tokens stay in the native secure input, Keychain, and request handling. Cloudy cannot narrow the rights of an overprivileged token, so create a dedicated read-only token.

### When macOS asks for Keychain access

The password prompt is macOS checking whether this copy of Cloudy can read the saved item. An ad hoc signature changes when the app is rebuilt. Switching to the consistently signed version may require one more approval. Cloudy pauses automatic reads when authorization is needed. Click **Allow Keychain access** or the refresh arrow to retry. If you trust the installed copy, use **Always Allow** in the macOS dialog to remember it. **Allow** grants one read. Enter your login keychain password only in the system dialog. There is no need to create a new Cloudflare token when the existing one is valid. See [Apple's Keychain guide](https://support.apple.com/en-gb/guide/mac-help/kychn002/26/mac/26) and [code signing requirements](https://developer.apple.com/documentation/technotes/tn3127-inside-code-signing-requirements).

## Build and test

The Blood executable owns the app state, views, GraphQL and Analytics SQL queries, analytics parsing, and plan calculations. A native Objective-C bridge connects it to AppKit, URLSession, and Keychain.

Use the Xcode Command Line Tools with Apple Clang 17 or newer and [Blood 0.0.30](https://blood-lang.org/). The toolchain is pinned in `package.blood`. Both scripts include `~/.blood/bin` in PATH. The build downloads the SHA-256 pinned Sparkle SDK to the user cache on first use. Python 3 packages the resources. The build converts the AVIF artwork to PNG with `sips` to reduce memory use when opening Cloudy. Install [rimage](https://github.com/SalOne22/rimage) to shrink the macOS icon and setup illustration further.

```sh
./test.sh
tests/screens.sh
./build.sh --dmg
open build/Cloudy.app
```

All sample accounts, Workers, build history and screenshots are generated by code in `tests/`. The app builds without that directory. `./test.sh` checks and lints the production sources, then stages the unit tests and fixtures in a temporary directory. The native bridge tests use simulated HTTP responses and a disposable Keychain item. They need an unlocked login keychain and use no real account credentials.

`tests/screens.sh` builds a temporary test executable and renders light and dark screenshots into `build/`. The screenshot renderer and test entry point stay out of both `build/Cloudy` and the packaged app.

`./build.sh` compiles Cloudy, generates the icon with a separate AppKit tool, signs and verifies the app, and packages `build/Cloudy-macOS.zip`. The build uses the single valid Developer ID Application identity when available. Set `CLOUDY_SIGN_IDENTITY` explicitly if there are several. A new development installation without a certificate falls back to ad hoc signing with a warning. Keep the bundle identifier and signing team consistent across updates. Developer ID builds use the hardened runtime and secure timestamps. Add `--dmg` to create and verify `build/Cloudy.dmg`. Ad hoc builds omit the updater. A local build is not automatically notarized.

Run `tests/stress.sh` for a release-mode test with 34 synthetic accounts and an in-process Cloudflare API. It uses isolated preferences and disposable Keychain items. Add `--dark` for dark screenshots or `--tabs` to check for movement while switching dashboard and Settings tabs. Use `--windows` to measure dashboard and list panels or `--worker-windows` to measure Worker chart interactions at all ten sizes. See [performance measurements](PERFORMANCE.md) for the workloads and limits.

### Publishing a signed update

For a fork, set `CLOUDY_UPDATE_REPOSITORY=owner/repo` and `CLOUDY_UPDATE_PUBLIC_KEY` to your own Sparkle public key before building. Set `CLOUDY_UPDATE_REPOSITORY=` to omit the updater. The repository and public key are embedded at build time. Keep the same signing team, app identifier and update key for successive releases. Never put private keys in source control.

1. Run `sdk=$(sh tools/sparkle.sh)` and `"$sdk/bin/generate_keys" --account app.cloudy.workers` once to provision a signing key in Keychain. The default signing account is `app.cloudy.workers`. Override it with `SPARKLE_ACCOUNT` if needed.
2. In `macos/Info.plist`, set `CFBundleShortVersionString` to the public version and increase `CFBundleVersion` for every build you distribute. Set `CloudyReleaseNote` to up to ten short plain-text lines (lines ending with `:` render as section headings). Check the 60% preview for clipping. Sparkle uses the internal build number to order updates, even when the public version starts over. Run `./test.sh` and `tests/screens.sh`, then `./build.sh --dmg` with a Developer ID Application identity.
3. Use `xcrun notarytool store-credentials Cloudy` to save a notary profile, or supply an existing profile name through `NOTARY_PROFILE`. Run `tools/prepare-release.sh` to submit the DMG, staple and validate the ticket, then sign the final image and feed.
4. Publish `Cloudy.dmg` and `appcast.xml` from the matching `build/releases/v<version>/` directory together in a stable GitHub Release tagged `v<version>`. Leave the filenames unchanged. Do not edit the signed feed. Check the update from an older installed copy.

See [profiling results and reproduction steps](PERFORMANCE.md). Cloudy uses [Nucleo UI Essential Outline](https://nucleoapp.com/license) and Nucleo Social Media icons with original Cloudy artwork. See [artwork credits](macos/Icons/NOTICE.txt). Cloudy is an independent project. The included third-party marks and icons retain their respective terms. Blood calculates how the selection moves between tabs. AppKit supplies frame timing and draws the highlight. Reduce Motion makes selection changes immediate. Cloudy reads opacity, scale and rotation from the refresh and checkmark layers in the bundled Lottie file. Native Core Animation plays those tracks, respects Reduce Motion and requires no Lottie runtime.
