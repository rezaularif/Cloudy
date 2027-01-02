# Using Cloudy

[Download and connect Cloudy](../README.md#connect-cloudflare) · [Pages](#pages) · [Workers](#workers) · [Accounts](#accounts) · [Privacy](#privacy)

## Menu bar and window

Click the cloud to open Cloudy. The app lives in the menu bar, so you won’t see a Dock icon. Press **⌘R** to refresh the open dashboard or **⌘Q** to quit and keep your connections.

In **Settings → General**, choose **Workers**, **Pages**, or **Both**. In Both, use **Show first** to put your preferred service at the top. The time range applies to both charts, and each service keeps its own measurements. Turn off **Show activity charts** to shorten the window.

| Setting | How it works |
| --- | --- |
| Menu bar | Choose a value from the dashboards you use. Select one account for quota or a Workers Paid estimate. **Icon only** hides the number. |
| Auto-refresh | The default is every five minutes. Choose one minute, fifteen minutes, or manual. In automatic mode, reopening the panel can refresh data over a minute old. |
| Appearance | Preview Light, Dark, or System. **Save changes** keeps your choice. **Cancel** restores the saved settings. |
| Window size | Click **Resize**, drag the slider, click a percentage or use the arrow keys. Release to resize, then choose **Done → Save changes**. The panel ranges from 60% to 150% in 10% increments. |
| Startup | Choose **Open at Login** and drag Cloudy from the guide into Login Items in System Settings. A green check confirms it was added. To disable it, open **Manage Login Items** and remove Cloudy. |

On shorter screens, scroll inside the panel. The slim scrollbar widens when you hover over it. Click **View all** to search beyond the top results.

## Pages

Select **Pages** and open a project. Choose page views, visits, views per visit, Function requests, errors or error rate to change the chart. The production deployment and the latest build or preview appear below it. Open the site, its custom domain or its deployment history from this view.

| What you see | What to check |
| --- | --- |
| A request for Pages access | Keep **Account Analytics → Read** and add **Developer Platform → Cloudflare Pages → Read** for the same account. Save the token changes in Cloudflare and press **⌘R**. |
| Projects but no visits | Enable [Web Analytics](https://developers.cloudflare.com/pages/how-to/web-analytics/) for the production hostname or custom domain. Try a longer time range. |
| Page views without Function requests | A static page can serve a visitor without running code. Cloudy counts [production Pages Functions](https://developers.cloudflare.com/pages/functions/metrics/) separately. |
| A dash | Cloudy has no measurement or valid comparison for that value. A measured zero appears as zero. |

Turn on **Deployment status** in Settings to include the latest result in the list. You can search up to 1,000 projects per account by name, domain or account.

## Workers

### Usage and cost

On Free, the meter covers requests since midnight UTC. On Paid, it covers requests and CPU time for the billing cycle. Hover over the menu bar icon for usage and the remaining allowance or overage.

Optional **Billing → Read** lets Cloudy detect the Workers plan from [account subscriptions](https://developers.cloudflare.com/api/accounts/subscriptions/methods/get/). This permission also covers invoices and billing details. If you skip it, **Analytics only** still shows traffic and active Workers. A domain’s plan does not determine its Workers plan.

Cloudy estimates Standard charges from the base fee and usage above the included request and CPU allowances. Sampling, reporting delays, custom contracts and taxes can affect your bill. Check [Cloudflare’s pricing](https://developers.cloudflare.com/workers/platform/pricing/) and your invoice for exact charges.

### Activity and errors

Open a Worker to investigate a spike. Select invocations, error rate, request duration, CPU time, wall time or startup time. Hover over the chart for a UTC reading. Changes compare the selected period with the preceding period of the same length. A zero baseline has no percentage change.

- **Metrics** includes subrequests, response data, CPU and wall time. P99 is the value at or below which 99% of the measurements fall.
- **Triggers** shows what caused the Worker to run.
- **Outcomes** separates runtime results, including client disconnects. The invocation error rate excludes client disconnects and counts response stream failures.
- **HTTP** groups response codes. A Worker can finish successfully and still return an HTTP 500 response.

Cloudy reads [GraphQL analytics](https://developers.cloudflare.com/analytics/graphql-api/) and uses [Analytics SQL](https://developers.cloudflare.com/analytics/sql-api/) for individual Worker measurements. When SQL is unavailable, Cloudy keeps the available GraphQL data. **View all** lists up to 1,000 active scripts per account and supports search and sorting by requests or errors.

### Builds and deployments

Enable **Build status** or **Build and deployment status** in General. Grant **Developer Platform → Workers → Metadata Read**. Keep Content Read, Edit and Admin off. Press **⌘R** after changing access.

Hover over the cloud for the Worker and its state. A blue check means the build passed. A green check means the deployment is serving traffic. **Activity history** keeps recent results after the menu bar returns to normal. The badge covers all monitored accounts even if the dashboard is filtered.

In automatic mode, Cloudy typically checks Workers Builds once a minute and active builds about every 15 seconds. Short builds may finish between checks. External CI jobs can appear through their deployment even when Cloudy can’t see the build. Manual mode waits for a refresh after the initial read.

## Accounts

Use **Settings → Cloudflare accounts → Add account** for each account ID and token. Give accounts local names, pin favorites, search by name or ID, and replace tokens there.

**All accounts** combines matching metrics across accounts. Choose an individual account to check its plan, quota, costs or detailed timings. When a refresh only partly succeeds, Cloudy flags the missing accounts. If a refresh fails, it keeps the last successful data for that selection.

Editing permissions on the same token only requires a refresh. If you create a replacement token, update it in Settings. Disconnecting removes the local credential. Disconnecting the last account also clears local settings. Revoke unused tokens separately in [Cloudflare](https://dash.cloudflare.com/profile/api-tokens).

## Privacy

Cloudy makes read-only requests directly to Cloudflare using an ephemeral network session. Refreshes use the management APIs and count toward [API limits](https://developers.cloudflare.com/fundamentals/api/reference/limits/). Refreshing does not invoke your Workers or start a build.

- **Keychain** holds one token for each connection. Use a dedicated token with only the [permissions you need](../README.md#connect-cloudflare).
- **Mac preferences** store account IDs, local names, pins and display settings.
- **Memory** holds analytics, plan details and project metadata. Cloudy discards deployment secrets and does not collect telemetry.

If macOS asks for Keychain access, verify that you opened the expected copy of Cloudy. Enter your login keychain password only in the macOS dialog. Click **Allow Keychain access** or refresh to retry. See [Apple’s Keychain guide](https://support.apple.com/en-gb/guide/mac-help/kychn002/26/mac/26).

## Updates

Official builds use [Sparkle](https://sparkle-project.org/) to check GitHub for signed releases, normally every four hours. Update checks are separate from Cloudflare refreshes and receive no Cloudflare token or account ID.

When the green **Update Now** button appears, hover to see the version and click to install and restart. You can also let the update finish when you quit. **What’s new** opens once after an update. Click the version in Settings to read it again offline.
