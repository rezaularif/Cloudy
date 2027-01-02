# Cloudy for Mac

<p align="center">
  <a href="https://www.producthunt.com/products/cloudy-7?embed=true&amp;utm_source=badge-top-post-badge&amp;utm_medium=badge&amp;utm_campaign=badge-cloudy-2dc2679c-e3e2-4ddc-bb5e-7de8b4f253cb" target="_blank" rel="noopener noreferrer"><img alt="Cloudy — #4 Product of the Day on Product Hunt" width="250" height="54" src="https://api.producthunt.com/widgets/embed-image/v1/top-post-badge.svg?post_id=1387637&amp;theme=light&amp;period=daily&amp;t=1798868173685"></a>
</p>

![Cloudy in the Mac menu bar, showing Cloudflare Workers and Pages together across two accounts](Design/Readme/Cloudy-for-Mac.avif)

<p align="center">
  <a href="LICENSE"><img alt="Cloudy license — MIT" src="https://img.shields.io/badge/License-MIT-187548"></a>
  <a href="https://github.com/sparkle-project/Sparkle/blob/2.11.1/LICENSE"><img alt="Sparkle licenses and third-party notices" src="https://img.shields.io/badge/Sparkle-Licenses-2360A3"></a>
  <a href="https://nucleoapp.com/license"><img alt="Nucleo icon license" src="https://img.shields.io/badge/Icons-Nucleo-6946AD"></a>
  <a href="macos/Icons/NOTICE.txt"><img alt="Artwork and trademark credits" src="https://img.shields.io/badge/Artwork-Credits-B34814"></a>
</p>

<p align="center">
  <a href="https://github.com/rezaularif/Cloudy/releases/latest/download/Cloudy.dmg"><strong>Download Cloudy for Apple silicon</strong></a> · macOS 15 or later · <a href="#connect-cloudflare">Setup</a> · <a href="https://github.com/rezaularif/Cloudy/releases/latest">Release notes</a>
</p>

Cloudy gives you a read-only view of Cloudflare Workers and Pages in your Mac menu bar. Click the cloud to check your quota, see which sites are getting traffic, or find out whether a deployment went live.

## Workers, Pages, or both

Focus on one service or choose [**Both**](Design/Readme/Both.avif?raw=true) to see separate totals for the same time range. The window stays put as you switch, and Cloudy remembers your selection.

<p align="center">
  <a href="Design/Readme/Workers.avif?raw=true"><img src="Design/Readme/Workers.avif" width="370" alt="Workers dashboard showing daily quota, requests, error rate, CPU time and build status"></a>
  <a href="Design/Readme/Pages.avif?raw=true"><img src="Design/Readme/Pages.avif" width="370" alt="Pages dashboard showing page views, visits, production Functions and top projects"></a>
</p>

- Track **Worker requests**, errors, CPU time and remaining quota. On [Workers Paid](Design/Readme/Usage.avif?raw=true), check the estimated cost for this billing cycle.
- Compare **Pages traffic** with production Functions usage. See views, visits, requests and errors for each project.
- Explore **30 minutes, 1 hour, 24 hours or 7 days** of activity. Select a metric to chart it, hover for a reading, or compare it with the previous period.

<details>
<summary><strong>Inspect a Worker and follow its builds</strong></summary>

Sort Workers by requests or error rate. Open one to check P99 latency, CPU, wall time, startup time, triggers, outcomes and HTTP codes. Enable **Build status** to follow builds and rollouts in the menu bar and **Activity history**.

<p align="center">
  <a href="Design/Readme/Worker-metrics.avif?raw=true"><img src="Design/Readme/Worker-metrics.avif" width="370" alt="Worker metrics in dark mode with duration, CPU and startup time compared with the previous hour"></a>
  <a href="Design/Readme/Build-history.avif?raw=true"><img src="Design/Readme/Build-history.avif" width="370" alt="Activity history showing a build in progress, a deployment, a failure and a partial rollout"></a>
</p>

</details>

<details>
<summary><strong>Explore a Pages project and its deployments</strong></summary>

Choose **View all** to search by project, domain or account. Select a site to see the live branch and latest preview, open its custom domain, or check deployment history.

<p align="center">
  <a href="Design/Readme/Projects.avif?raw=true"><img src="Design/Readme/Projects.avif" width="370" alt="Searchable Pages project list with account names, deployment states and request counts"></a>
  <a href="Design/Readme/Project.avif?raw=true"><img src="Design/Readme/Project.avif" width="370" alt="Storefront project showing traffic, Functions errors, production and preview branches, and a custom domain"></a>
</p>

</details>

## Make it yours

| In Settings | What you can change |
| --- | --- |
| Dashboard | Choose a view, pick which service comes first in **Both**, and show or hide charts. |
| Menu bar | Show Worker requests, quota used, estimated cost, page views, Function requests or just the cloud. |
| Accounts | Add, name and pin accounts. View them together or filter down to one. |
| Appearance and size | Follow macOS or choose Light or Dark. Pick one of ten sizes from 60% to 150%. |
| Refresh and startup | Refresh every 1, 5 or 15 minutes, or manually with **⌘R**. Choose whether to open at login. |

<details>
<summary><strong>See the account switcher and window controls</strong></summary>

Search across your accounts or pin favorites at the top. Drag the size slider or use the arrow keys, then choose **Save changes**. Long lists scroll inside the window, and the scrollbar widens on hover.

<p align="center">
  <a href="Design/Readme/Accounts.avif?raw=true"><img src="Design/Readme/Accounts.avif" width="370" alt="Account switcher with All accounts, search and pinned Work and Personal accounts"></a>
  <a href="Design/Readme/Settings.avif?raw=true"><img src="Design/Readme/Settings.avif" width="370" alt="General settings with dashboard order, charts, refresh interval and all ten window sizes"></a>
</p>

</details>

## Connect Cloudflare

1. Open the download, drag **Cloudy** into **Applications**, then launch it. Click the cloud in your menu bar.
2. Enter your 32-character **Account ID**. Click **Create token** to open [Cloudflare API Tokens](https://dash.cloudflare.com/profile/api-tokens) alongside Cloudy’s guide.
3. Choose **Start from scratch** and an **Account** policy. Include only the account you want to monitor. Select the read permissions below and leave **Edit** off.
4. Create the token, paste it into Cloudy and click **Connect account**.

| To see | Permission group | Access |
| --- | --- | --- |
| Traffic on any dashboard | Analytics & Logs | **Account Analytics → Read** (required) |
| Pages projects and deployments | Developer Platform | **Cloudflare Pages → Read** |
| Worker builds and deployments | Developer Platform | **Workers → Metadata Read** |
| Workers plan, quota and estimated cost | Account & Billing | **Billing → Read** |

**Already connected?** Add **Cloudflare Pages → Read** to your existing token and press **⌘R**. For page views and visits, enable [Web Analytics](https://developers.cloudflare.com/pages/how-to/web-analytics/) on the site.

<details>
<summary><strong>See the connection screen and token guide</strong></summary>

<p align="center">
  <a href="Design/Readme/Connect.avif?raw=true"><img src="Design/Readme/Connect.avif" width="370" alt="Connect Cloudflare with an account ID and a read-only API token"></a>
  <a href="Design/Readme/Token-guide.avif?raw=true"><img src="Design/Readme/Token-guide.avif" width="370" alt="Token guide showing the four Cloudflare permissions and which ones are optional"></a>
</p>

</details>

## Privacy and updates

Cloudy reads directly from Cloudflare and stores each token in **macOS Keychain**. Metrics stay in memory. There’s no Cloudy server or telemetry. Optional Billing access includes invoices and billing details. Cloudy only checks subscriptions.

Official builds check for signed updates. Click **Update Now** to install and restart. Click the version in Settings to reopen **What’s new**.

[User guide](docs/Guide.md) · [Build and test](docs/Development.md) · [Performance](PERFORMANCE.md) · [Artwork credits](macos/Icons/NOTICE.txt) · [MIT license](LICENSE)

Cloudy is an independent project and is not affiliated with Cloudflare.
