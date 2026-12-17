# CG architecture

How CG code is organized inside the Telegram Desktop fork, how it connects to upstream code, and the rules it follows. Read this before writing CG code. Related: [coding guidelines](coding-guidelines.md), [tasks](tasks.md), [upstream patches](upstream-patches.md), [v1 screens](ui-v1.md).

## 1. What CG adds

CG is the normal Telegram Desktop messenger plus one extra top-level window, the **companion**:

* It is a second window in the same process, owned by CG code, not a `Window::Controller`.
* By default it is docked to the left or right edge of the main window and moves, minimizes and restores with it. The user can drag it away (detach), put it on another monitor and dock it back by dragging it near the main window's edge.
* It opens together with the app and has its own taskbar / Alt-Tab entry.
* Screens: onboarding, My assets (portfolio), gift passport, watchlist and alerts, settings.

CG only reads data. It never holds money, never signs transactions and never buys or sells. Trading happens on marketplace sites in the browser; CG only opens links to them.

## 2. Overview

```
 upstream Telegram Desktop                     CG (Telegram/SourceFiles/cg/)
 ─────────────────────────                     ──────────────────────────────────────────────
 Core::Application ──Start()/Finish()──────▶  cg_hooks ──▶ Cg::Manager
   main window (Window::Controller)                          │  owns
     ▲ geometry (event filter, read-only)                    ├─ Companion::Window ── screens (UI layer)
     └───────────────────────────────────────────────────────┤     onboarding / portfolio / passport /
 Settings::GenericCreditsEntryBox                            │     watchlist / settings
   (gift box) ──UniqueGiftShown()──────────▶  cg_hooks       │
 Window::MainMenu ──ToggleCompanion()──────▶  cg_hooks       └─ Cg::Session (one per Main::Session)  (domain layer)
                                                                  ├─ Assets::Registry ◀─ Assets::ProfileGifts
 Main::Session                                                    │                    ◀─ Assets::ProfileCollectibles
   ├─ api()  (MTP::Sender, Telegram API) ◀── data sources ────────│                    ◀─ Assets::WalletNfts ─▶ Ton::Client ─▶ tonapi.io
   ├─ data() (Data::Session, Data::UniqueGift)                    ├─ Market::Prices ◀─ Market::TelegramPrices
   └─ local() (Storage::Account, encrypted prefs) ◀── storage ────│                 ◀─ Market::GramRate ─▶ tonapi.io
                                                                  │                 ◀─ (later) Market::PriceServer ─▶ CG price server
                                                                  └─ Alerts::Watchlist + Alerts::Checker
```

Arrows into CG are the only places upstream code knows about CG. Everything else is CG code calling public upstream APIs.

## 3. Layers

| Layer | Folder(s) | May use | Must not use |
|---|---|---|---|
| UI | `cg/companion/`, `cg/onboarding/`, `cg/portfolio/`, `cg/passport/`, `cg/watchlist/`, `cg/settings/` | domain layer, `lib_ui` widgets, `cg.style` | `MTP`, `QNetworkAccessManager`, `Storage::Account` directly |
| Domain | `cg/cg_manager*`, `cg/cg_session*`, `cg/assets/`, `cg/market/`, `cg/alerts/` | model, data sources, storage | widgets |
| Model | `cg/model/` | `lib_base`, Qt Core only | everything else; this is pure code with unit tests |
| Data sources | inside `cg/assets/`, `cg/market/`, `cg/ton/` (classes named `*Source` / `Client`) | `Main::Session::api()`, `Data::` types, `QNetworkAccessManager` | widgets |
| Storage | `cg/storage/` | `Storage::Account` prefs (`writePref` / `readPref`), `Core::Settings` prefs | widgets, network |

Data flows one way: sources → domain services (cache, merge, rules) → `rpl::producer`s → UI. UI never calls a source directly.

## 4. Folder layout

```
Telegram/SourceFiles/cg/
  README.md                  map of this folder, links to docs/cg/
  cg.style                   all CG styles (generates styles/style_cg.h)
  cg_hooks.h / .cpp          the ONLY functions upstream code calls
  cg_manager.h / .cpp        Cg::Manager: app-wide root, session switching
  cg_session.h / .cpp        Cg::Session: per-account services
  model/                     pure types and logic (unit tested)
  storage/                   CG prefs and caches on top of upstream storage
  assets/                    asset discovery and the merged asset list
  market/                    prices, cache, freshness, Gram rate
  ton/                       tonapi.io client, watched wallet addresses
  alerts/                    watchlist, alert rules, periodic checker
  companion/                 the companion window, docking, navigation
  onboarding/  portfolio/  passport/  watchlist/  settings/    screens
  devmode/                   reserved, README only (see 12)
  tests/                     unit tests for model/ and docking geometry
Telegram/cmake/cg_sources.cmake   list of CG sources (included by Telegram/CMakeLists.txt)
Telegram/cmake/cg_tests.cmake     CG unit test target
```

Namespaces follow folders: `Cg`, `Cg::Assets`, `Cg::Market`, `Cg::Ton`, `Cg::Alerts`, `Cg::Storage`, `Cg::Companion`, `Cg::Portfolio`, etc. File names are prefixed with the folder: `cg/market/market_prices.h`, `cg/companion/companion_docking.h`.

## 5. Modules

Each module has one job. Public classes are listed; anything else stays in the `.cpp` anonymous namespace.

### Root

| Class / file | Responsibility | Public interface |
|---|---|---|
| `cg_hooks.h` | Entry points for upstream code. Each is a one-liner that forwards to `Cg::Manager`; does nothing before `Start()` or after `Finish()`. | `Cg::Start()`, `Cg::Finish()`, `Cg::UniqueGiftShown(not_null<Main::Session*>, const Data::UniqueGift &)`, `Cg::Toggle()` |
| `Cg::Manager` | Created by `Start()`. Owns the companion window and one `Cg::Session` for the active account (follows `Core::App().domain().activeSessionValue()`). Hides the companion on passcode lock (`Core::App().passcodeLockValue()`). | `companion()`, `session() -> Cg::Session*` (null before login), `sessionValue()` |
| `Cg::Session` | Per-account container. Created when a `Main::Session` appears, destroyed with it (`session->lifetime()`). | `assets()`, `prices()`, `wallets()`, `watchlist()`, `checker()`, `prefs()` |

### Model (`cg/model/`, pure)

| File | Contents |
|---|---|
| `model_money.h` | `Cg::Money { int64 amount; Currency currency; }` with `Currency { Stars, Nanogram, UsdCents }`, conversion with a `GramRate`. |
| `model_asset.h` | `AssetKey` (gift slug or NFT address, username, +888 number), `AssetKind` (Gift, Username, Number), `AssetOrigin` flags (Profile, Hosted, Wallet), `Asset` (key, title, model/backdrop/symbol names, owner wallet, `std::optional<Money> estimate`). |
| `model_price.h` | `PriceQuote { Money value; PriceKind kind; QString source; TimeId fetchedAt; }`, `PriceKind` (Floor, Average, LastSale, Estimate, ResaleListing), `Freshness Classify(TimeId fetchedAt, TimeId now)`. |
| `model_dedupe.h` | `std::vector<Asset> MergeAssets(profile, wallets)` – merge rules in section 6.1. |
| `model_alert_rule.h` | `AlertRule` (target key, condition: floor below / floor above / listed / sold, threshold), `AlertState`, `Evaluate(rule, state, quote) -> std::optional<AlertEvent>` with hysteresis. |

### Storage (`cg/storage/`)

| Class | Responsibility |
|---|---|
| `Storage::Prefs` | Typed getters/setters for CG keys. Per-account values (watchlist, wallets, onboarding done, price cache) go to `session->local().writePref<QByteArray>()` – encrypted inside the account's tdata. App-wide values (companion placement and dock side, developer mode flag) go to `Core::App().settings().writePref<>()`. All keys start with `cg_`. Values are small JSON blobs with a `version` field. |
| `Storage::PriceCache` | Last known `PriceQuote`s by key, kept in memory and saved (delayed, at most once a minute) through `Prefs`, so the portfolio shows old prices marked stale right after start. Size-capped (e.g. 2000 entries, oldest dropped). |

### Assets (`cg/assets/`)

| Class | Responsibility |
|---|---|
| `Assets::ProfileGifts` | Loads all unique gifts of the logged-in user, owned and hosted, by paging `Data::MyUniqueGiftsSlice(session, Data::MyUniqueType::OwnedAndHosted, offset)` (`data/data_star_gift.h`), which calls `payments.getSavedStarGifts`. Converts `Data::UniqueGift` to `Cg::Asset`; the estimate comes from `UniqueGift::value` (`value_amount` / `value_usd_amount` of `starGiftUnique`), so the portfolio needs no per-gift request. |
| `Assets::ProfileCollectibles` | Collectible usernames of the user (`Data::Username` entries with `editable == false`) and a `+888` number if the account uses one. Purchase price on demand via `fragment.getCollectibleInfo` (same call as `SessionNavigation::resolveCollectible` in `window/window_session_controller.cpp`). |
| `Assets::WalletNfts` | Telegram gifts, usernames and numbers held on watched TON addresses, via `Ton::Client`. |
| `Assets::Registry` | Runs the sources, merges with `MergeAssets`, exposes `rpl::producer<AssetsState>` where `AssetsState { std::vector<Asset> list; LoadState state; QString error; TimeId updated; }`. `refresh()` reloads everything; no live updates in v1. |

### Market (`cg/market/`)

| Class | Responsibility |
|---|---|
| `Market::TelegramPrices` | `payments.getUniqueStarGiftValueInfo(slug)` → floor, average, last sale, listed counts, Fragment listing URL (fills a `Data::UniqueGiftValue`, as `gift_premium_box.cpp` already does). `payments.getResaleStarGifts(gift_id, attributes, sort_by_price)` → cheapest listings for a model on Telegram's own market. |
| `Market::RequestQueue` | Throttles CG's Telegram requests: one in flight per kind, a pause between requests, same-key requests joined. Keeps CG from causing `FLOOD_WAIT` for the whole client. |
| `Market::GramRate` | Gram → USD rate from tonapi (`/v2/rates`), refreshed every 10 minutes while the companion is visible. |
| `Market::Prices` | The only price API for UI and alerts: `rpl::producer<PriceView> value(AssetKey)`, `refresh(AssetKey, Reason)`. Serves from `PriceCache` first, then asks the right source. `PriceView` = quotes + `Freshness` + `loading` + `error`. |
| `Market::Links` | Builds "open on market" URLs (Telegram `t.me/nft/<slug>`, Fragment, marketplace sites) from a slug. The only file with marketplace URL templates. |
| later: `Market::PriceServer` | Client of the CG price server (Cloudflare Workers, Rust) that aggregates marketplaces through official APIs. Same `PriceQuote` output. |

### TON (`cg/ton/`)

| Class | Responsibility |
|---|---|
| `Ton::Client` | Read-only HTTPS client for tonapi.io (`QNetworkAccessManager`, JSON). Timeouts, `429` back-off, optional user API key from `Prefs`. Sends only public data: addresses, collection addresses. |
| `Ton::Wallets` | The list of addresses the user watches (label, address in canonical raw form, added date, proven flag). Validation and normalization through `Wallet::ParseAddress` / `Wallet::CanonicalAddress` (`wallet/wallet_address.h`). |
| later: `Ton::Proof` | Optional ownership proof with TON Connect (CG acts as a dApp). Research first, see tasks M4. |

### Alerts (`cg/alerts/`)

| Class | Responsibility |
|---|---|
| `Alerts::Watchlist` | Watched items and their rules, stored in `Prefs`. `add`, `remove`, `rules()`, `rpl::producer<>` on change. |
| `Alerts::Checker` | Timer (every 5 minutes, only while logged in and not locked). For each rule asks `Market::Prices::refresh`, then `Evaluate`; fired events go to the feed. |
| `Alerts::Feed` | Recent `AlertEvent`s with read state; the companion shows a badge and calls `QApplication::alert()` on the companion window. |

### Companion (`cg/companion/`)

| Class | Responsibility |
|---|---|
| `Companion::Window` | Owns a `Ui::RpWindow` (as `Calls::Window` does in `calls/calls_window.h`), title "CG", a `Ui::LayerManager` for boxes and toasts, and the screen stack. No `Qt::Tool` flag, so it gets its own taskbar and Alt-Tab entry. |
| `Companion::Docking` | Watches the primary main window (`Core::App().activePrimaryWindow()->widget()`) with a Qt event filter (move, resize, window state, show, hide) – no upstream patch. Moves the companion when docked; snaps it when dragged near an edge; detaches when dragged away. Saves placement through `Prefs`. |
| `companion_geometry.h` | Pure functions: `DockedGeometry(main, side, width, screen)`, `ShouldSnap(companion, main)`, `ShouldDetach(...)`. Unit tested. |
| `Companion::Navigation` | Screen stack: `show(Screen)`, `back()`. `Screen` is a small enum + argument (e.g. passport with an `AssetKey`). |

### Screens

| Folder | Class | Shows |
|---|---|---|
| `onboarding/` | `Onboarding::Screen` | Before login: "sign in in the main window". After first login: what CG does, what it reads, "Scan my profile", optional "Add a TON wallet". Sets `cg_onboarded`. |
| `portfolio/` | `Portfolio::Screen` | Totals, gifts and usernames list from `Assets::Registry` + `Market::Prices`, currency switch, refresh. |
| `passport/` | `Passport::Screen` | One gift: model / backdrop / symbol with rarity, floor, average, last sale, listed counts, initial price, freshness line, "open on market" buttons, "watch". |
| `watchlist/` | `Watchlist::Screen` | Watched items, rules, alert feed. |
| `settings/` | `Settings::Screen` (namespace `Cg::Settings`, not upstream `::Settings`) | Dock side, follow gift clicks, currency, wallets, tonapi key, privacy summary, about. |

## 6. Data flows

### 6.1 Login → asset discovery

1. `Cg::Manager` sees a non-null `Main::Session` in `domain().activeSessionValue()` and creates `Cg::Session`.
2. If `cg_onboarded` is not set for this account, the companion shows onboarding; otherwise My assets.
3. `Assets::Registry::refresh()` starts `ProfileGifts` (all pages, `OwnedAndHosted`), `ProfileCollectibles` and, for every watched address, `WalletNfts`.
4. Merge (`MergeAssets`): a gift is the same asset when the **NFT address** matches (`UniqueGift::giftAddress` vs the NFT item address) or, if one side has no address, the **slug** matches. A profile gift with `hostId` set and `ownerAddress` equal to a watched wallet is shown once, with origins `Profile | Hosted | Wallet`. Wallet NFTs that are not Telegram gifts / usernames / numbers are ignored.
5. The registry publishes `AssetsState`; the portfolio renders it. Estimates from the gift list are shown at once; other prices load lazily for visible rows only.

### 6.2 Click a gift in a chat, profile or list → passport

1. Upstream opens its standard gift box; all paths (chat bubble in `history/view/media/history_view_premium_gift.cpp`, profile gift list, `t.me/nft/` links) end in `Settings::GenericCreditsEntryBox` (`settings/settings_credits_graphics.cpp`).
2. One hook line there calls `Cg::UniqueGiftShown(session, *entry.uniqueGift)` when the entry is a unique gift.
3. If "Follow gift clicks" is on, the companion shows the passport for that slug (shows the companion if hidden, does not steal focus from the main window).
4. `Passport::Screen` subscribes to `Market::Prices::value(key)` and asks `refresh(key, Reason::Opened)`.

The standard Telegram box keeps working unchanged.

### 6.3 Price refresh, cache and stale states

1. `Prices::value(key)` first emits the cached quote from `PriceCache` with its `Freshness`.
2. `refresh` sends a request through `RequestQueue` unless the cached quote is younger than the minimum age (60 s for an opened passport, 10 min for list rows and alerts).
3. On success: update cache, emit, save cache delayed. On failure: keep the old quote, set `error`, retry later with back-off (1, 2, 5, 10 min).

| Freshness | Age | UI |
|---|---|---|
| Fresh | < 5 min | normal |
| Stale | 5 min – 24 h | value in grey + "updated N min ago" |
| Expired | > 24 h | value hidden, "no recent price"; never used for alerts |
| None | never loaded | "—" placeholder, skeleton while loading |

Values in another currency are converted with the current Gram rate; if the rate is stale, the converted value is marked stale too.

### 6.4 Alert check

1. Every 5 minutes `Alerts::Checker` takes rules due for a check (at most N per round).
2. For each: `Prices::refresh(key, Reason::Alert)`, wait for a Fresh quote (Stale/Expired quotes are skipped, never fire).
3. `Evaluate(rule, state, quote)`; a rule fires once and re-arms only after the condition has been false again (hysteresis).
4. Events go to `Alerts::Feed`: badge on the companion, `QApplication::alert()`, entry in the watchlist screen. OS notifications are out of v1, because upstream notifications are built around `HistoryItem` (`Window::Notifications::Manager::NotificationFields`).

## 7. Upstream files CG touches

Keep this list short. Every line is marked `// CG` (or `# CG`) and listed in [upstream-patches.md](upstream-patches.md).

| File | Change | Why |
|---|---|---|
| `Telegram/CMakeLists.txt` | `include(cmake/cg_sources.cmake)` and `include(cmake/cg_tests.cmake)` | compile CG sources and tests |
| `Telegram/cmake/td_ui.cmake` | add `cg/cg.style` to `style_files` | CG styles |
| `Telegram/Resources/langs/lang.strings` | one block of `lng_cg_*` keys after `lng_switch_to_this` | CG text, generated `tr::lng_cg_*` |
| `Telegram/SourceFiles/core/application.cpp` | `Cg::PassAccessGate()` before windows, `Cg::Start()` after `finishFirstShow()`, `Cg::Finish()` first in `~Application()` | create / destroy CG |
| `Telegram/SourceFiles/settings/settings_credits_graphics.cpp` | `Cg::UniqueGiftShown(...)` in `GenericCreditsEntryBox` | open the passport on gift click |
| `Telegram/SourceFiles/window/window_main_menu.cpp` | one menu item "CG companion" → `Cg::ToggleCompanion()` | reopen a closed companion |
| later, optional: `history/view/media/history_view_premium_gift.cpp` | price chip under a gift bubble | ui-v1 idea, only if it fits in a few lines |

Not touched: `Main::Session`, `Data::Session`, `ApiWrap`, `api.tl`, `Core::Settings` serialization (CG uses the KV prefs, which have no ordering problem).

## 8. States

| State | Where | Behaviour |
|---|---|---|
| Not logged in | companion | onboarding "sign in in the main window"; no CG requests |
| Loading | lists, passport | skeleton rows; previous data stays visible during refresh |
| Empty | portfolio | "No collectible gifts or usernames found" + "Add a TON wallet" |
| Error | any source | inline message with Retry; other sources still shown; errors of one wallet do not hide profile assets |
| Stale | prices | see 6.3 |
| Offline | app-wide | upstream connection state (MTP) for Telegram data; tonapi errors per request; header shows "offline – showing saved data" |
| Locked (passcode) | companion | hidden, no checks; shown again after unlock |
| Rate limited | Telegram `FLOOD_WAIT_x` / tonapi `429` | the queue pauses that source for the given time; never retried in a loop |

## 9. Threading

* All CG code runs on the Qt main thread, like the rest of tdesktop's UI and data code.
* Telegram requests go through `session->api().request(...)` (`MTP::Sender`); `done` / `fail` callbacks arrive on the main thread.
* HTTPS to tonapi uses one `QNetworkAccessManager` on the main thread (asynchronous, no blocking calls).
* Parsing a large JSON reply (a wallet with many NFTs) may move to `crl::async`, with the result returned through `crl::on_main` guarded by a weak pointer (`base::has_weak_ptr`). Nothing else uses threads.
* Every callback that captures a CG object is guarded (`crl::guard`, `base::weak_ptr` or `rpl::lifetime`), because sessions and windows can disappear at any time (logout, account switch).

## 10. Privacy and safety rules

1. The Telegram session (auth keys, `tdata`) never leaves the process. The companion sends collectible usernames and numbers only to Telegram when opening their purchase details. It never forwards account identifiers or message contents to external services.
2. The companion uses HTTPS to `tonapi.io` for public wallet addresses and rates, with an optional user-supplied authorization header. Separately, the release checker requests metadata from `api.github.com`. Both reject redirects. Explicit browser actions open Fragment or GitHub Releases.
3. No analytics, telemetry or crash reporting.
4. No unofficial libraries that reuse marketplace login tokens; marketplace data only through official public APIs or the CG price server.
5. CG never signs or sends transactions and never stores private keys or seed phrases. TON Connect, if added, is used only for an ownership proof.
6. Watched wallets, watchlist and cached prices are stored encrypted in the account's `tdata` (`Storage::Account` prefs) and are removed on logout with the account.
7. Logs: no addresses in full, no API keys; `LOG(("CG: ..."))` lines only for errors and state changes.
8. CG uses only documented Telegram API methods from `api.tl` with the user's own session and respects rate limits (`Market::RequestQueue`).

## 11. Settings and stored keys

| Key | Scope | Meaning |
|---|---|---|
| `cg_companion_placement` | app | docked side or free geometry + screen, visible flag |
| `cg_follow_gift_clicks` | app | open the passport on gift click (default on) |
| `cg_currency` | app | Gram / USD / Stars |
| `cg_dev_mode` | app | reserved, always false in v1 |
| `cg_onboarded` | account | onboarding finished |
| `cg_wallets` | account | watched TON addresses |
| `cg_watchlist` | account | watched items and rules |
| `cg_price_cache` | account | saved quotes |
| `cg_tonapi_key` | account | optional user tonapi key |

## 12. Developer mode (reserved)

`cg/devmode/` holds only a README in v1. The flag `cg_dev_mode` exists, is off, and has no visible switch. Any future feature there (e.g. ghost mode) must be off by default, isolated in that folder, and checked against the Telegram API Terms of Service (see roadmap stage 4) before it is built.

## 13. Open questions

* Gram rate: decisions say tonapi; upstream already fetches currency rates over MTProto (`payments.getCurrencyRates`, used by `Wallet::Rates` in `wallet/wallet_rates.cpp`). Using it would remove one third-party call.
* Wallet NFTs: upstream reads TON data through Telegram's proxy (`toncenter.performApiRequest`, `Wallet::Api` in `wallet/wallet_api.cpp`, parser `Gram::ParseNftItems` in `gram/api/gram_api_nft.h`). CG does not use it: it would tie watched addresses to the Telegram account, and it may not be meant for third-party `api_id`s.
* Main window maximized or full screen: v1 keeps the companion at its last free position until there is room to dock again.
* Several primary windows (upstream "separate windows"): v1 docks to `activePrimaryWindow()` at start only.
