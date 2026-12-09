# CG roadmap

CG is an unofficial Telegram client for traders of Telegram collectible gifts and usernames, built on Telegram Desktop. This file tracks what is planned and in what order.

Developer docs: [architecture](architecture.md), [coding guidelines](coding-guidelines.md), [development tasks](tasks.md), [upstream patches](upstream-patches.md), [v1 screens](ui-v1.md).

## Decisions

| Topic | Decision |
|---|---|
| Base | Official Telegram Desktop (C++/Qt). Upstream updates are merged into this fork. |
| First platform | Windows x64. macOS and Linux use the same code base and come later. |
| First audience | Traders of collectible gifts and usernames, worldwide. English and Russian. |
| Price | Free. |
| Builds | GitHub Actions, `.github/workflows/cg-windows.yml`, with the `API_ID` and `API_HASH` secrets. |
| Name | CG. The name must not contain "Telegram" (except "Unofficial Telegram"), and the official Telegram logo must not be used. |
| Updates | The Telegram auto-updater is disabled: it would replace CG with the official app. New versions are published on the Releases page. |

## Stages

### 0. Setup – done

Fork of Telegram Desktop, upstream CI workflows removed, own build workflow.

### 1. Rebranding – in progress

* App name `CG`, own Windows AppUserModelID and AppId, so CG does not clash with an installed Telegram (taskbar, notifications, startup shortcut).
* Own icon (`tools/cg/make_icon.py` regenerates the icon set).
* Version info, About box and main menu show CG as an unofficial client.
* Auto-update and crash reports to Telegram servers are turned off in CG builds.
* Still to do: rename strings in `lang.strings` that say "Telegram Desktop", own intro screen logo, installer.

### 2. Gifts and usernames

* Gift card: open a collectible gift and see its value via `payments.getUniqueStarGiftValueInfo` (floor price, average price, last sale, Fragment listings, initial price).
* Portfolio: value of the user's own gifts via `payments.getSavedStarGifts` and `value_usd_amount`.
* Usernames: purchase info via `fragment.getCollectibleInfo`, a local watchlist of auctions.

### 3. Marketplace overview

* Small price service (planned in Rust, hosted on Cloudflare Workers) that caches prices from Portals, Tonnel, MRKT and Getgems and on-chain sales from the TON blockchain.
* Gift card shows where it is cheaper to buy or sell after fees.

### 4. Privacy options

Optional, off by default: hide read receipts, online status and typing; keep a local history of deleted and edited messages. To be ported from AyuGram (GPL-3.0) with attribution. Note: section 1.4 of the [Telegram API Terms of Service](https://core.telegram.org/api/terms) forbids interfering with basic Telegram functionality, and Telegram may revoke the `api_id` of a client that does.

### 5. Crypto tools

Live tickers in messages, signal cards, alerts.

## Not planned

* Built-in crypto wallet.
* Automatic buying of gifts or usernames.
