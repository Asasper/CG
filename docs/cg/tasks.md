# CG development tasks

The plan for CG v1, split into small ordered tasks. Each task is one commit (or a few), builds on CI and leaves the app working. Architecture: [architecture.md](architecture.md). Rules: [coding-guidelines.md](coding-guidelines.md).

Status: `[x]` done, `[ ]` open. Take tasks in order inside a milestone; milestones M2 and M4 can run in parallel once M1 is done.

## M0. Setup and rebranding

- [x] **M0.1 Fork and CI.** Upstream workflows removed, `.github/workflows/cg-windows.yml` builds Windows x64 with `API_ID` / `API_HASH` secrets.
- [x] **M0.2 Rename.** App name CG, own `AppId` and AppUserModelID, About box, main menu, notifications (see [upstream-patches.md](upstream-patches.md)).
- [x] **M0.3 Icon.** CG icon set from `tools/cg/make_icon.py`.
- [x] **M0.4 Docs.** README, roadmap, v1 screens, this plan, architecture, guidelines.
- [x] **M0.6 Installer, updates and access gate.** `Telegram/build/cg_setup.iss` (per-user installer), CI publishes `CG-X.Y.Z-win64-setup.exe` + `.sha256` on tag `vX.Y.Z`; `cg/updates/` offers the GitHub release page for manual updates; `cg/access/` asks for the private-testing code. `cg/cg_hooks.*` and `cg_sources.cmake` exist, so M1.1 only adds the style and test wiring.
- [ ] **M0.5 Rest of the rebranding.** `lang.strings` texts that say "Telegram Desktop", intro screen logo, installer. Not needed for M1–M5.

M1–M5 have a first implementation in the companion. Open checkboxes require
verification of their acceptance criteria. See [the Windows checklist](windows-checks.md).

## M1. Companion window skeleton and docking

- [ ] **M1.1 CG folder and build wiring.**
  Goal: an empty `cg/` module compiles into the app.
  Files: `cg/README.md`, `cg/cg.style`, `cg/cg_hooks.h/.cpp` (empty `Start`/`Finish`), `Telegram/cmake/cg_sources.cmake`, `Telegram/cmake/cg_tests.cmake` (empty test executable), one line each in `Telegram/CMakeLists.txt` and `Telegram/cmake/td_ui.cmake`, `docs/cg/upstream-patches.md`.
  Done when: CI build is green; the app runs exactly as before.

- [ ] **M1.2 Manager and hooks.**
  Goal: `Cg::Manager` exists for the app's lifetime and follows the active session.
  Files: `cg/cg_manager.*`, `cg/cg_session.*` (empty services), `cg/cg_hooks.cpp`, `core/application.cpp` (two hook lines).
  Done when: log shows `CG: started`, `CG: session on/off` on login, logout and account switch; quitting the app does not crash; no change in behaviour.

- [ ] **M1.3 Companion window shell.**
  Goal: a second top-level window opens with the app.
  Files: `cg/companion/companion_window.*`, `cg.style`.
  Done when: the window has its own taskbar / Alt-Tab entry with the CG icon, has a title "CG", follows the app theme (light / dark), closes with the app, is hidden while the passcode lock is on and when the app starts in tray.

- [ ] **M1.4 Docking geometry (pure).**
  Goal: functions that compute docked position, snapping and detaching.
  Files: `cg/companion/companion_geometry.*`, `cg/tests/test_cg_companion_geometry.cpp`, CI step that runs the CG tests.
  Done when: tests cover left/right dock, no room on a side (switch side), no room on both (stay free), snap distance, detach distance, multi-monitor screen rectangles.

- [ ] **M1.5 Docking behaviour.**
  Goal: the companion sticks to the main window like a magnet.
  Files: `cg/companion/companion_docking.*`, `cg/storage/storage_prefs.*` (placement only).
  Done when: docked companion moves and resizes in height with the main window; minimizes and restores with it; hides when the main window goes to tray; dragging it 16 px from the main window's edge snaps it; dragging it away detaches; a detached window can live on another monitor; placement and side are restored after restart; maximized main window leaves the companion where it was.

- [ ] **M1.6 Open and close.**
  Goal: the user can close the companion and get it back.
  Files: `window/window_main_menu.cpp` (one item), `cg/cg_hooks.*`.
  Done when: main menu has "CG companion" which shows / hides it; closing the companion with its close button only hides it; the visible state is remembered.

- [ ] **M1.7 Navigation, placeholder screens, strings.**
  Goal: the screen stack and empty screens with real titles.
  Files: `cg/companion/companion_navigation.*`, `cg/onboarding/`, `cg/portfolio/`, `cg/passport/`, `cg/watchlist/`, `cg/settings/` (placeholders with README), `lang.strings` CG block, `cg/devmode/README.md`.
  Done when: bottom or side tabs switch screens; back works in the passport; before login the companion shows "Sign in to Telegram in the main window"; settings has the dock side switch.

## M2. Asset discovery from the Telegram profile

- [ ] **M2.1 Model types.**
  Files: `cg/model/model_money.h`, `model_asset.h`, `cg/model/README.md`, tests.
  Done when: `Money` converts Stars / Nanogram / USD with a given rate, rounding tested.

- [ ] **M2.2 Profile gifts.**
  Goal: all unique gifts of the user, owned and hosted.
  Files: `cg/assets/assets_profile_gifts.*`.
  Done when: on an account with gifts, the log lists every gift (count equals the profile's gift list for unique gifts); hosted gifts carry `ownerAddress`; paging works over 100+ gifts; logout during loading does not crash.

- [ ] **M2.3 Profile collectibles.**
  Goal: collectible usernames and a +888 number.
  Files: `cg/assets/assets_profile_collectibles.*`.
  Done when: non-editable usernames are found; purchase price from `fragment.getCollectibleInfo` is loaded on demand and cached for the session.

- [ ] **M2.4 Asset registry and merge.**
  Files: `cg/assets/assets_registry.*`, `cg/model/model_dedupe.*`, tests.
  Done when: dedupe tests pass (same NFT address, same slug, hosted + wallet, wallet-only); the registry publishes loading / ready / error states.

- [ ] **M2.5 Onboarding.**
  Files: `cg/onboarding/onboarding_screen.*`.
  Done when: after the first login the companion explains what CG reads and that it never touches money, offers "Scan my profile" and "Add a TON wallet" (disabled until M4), sets `cg_onboarded`; a second login skips it.

- [ ] **M2.6 My assets v1.**
  Files: `cg/portfolio/portfolio_screen.*`, `portfolio_row.*`.
  Done when: list of gifts and usernames with image, name, model / backdrop, estimate from the gift list; total; empty, loading and error states; manual refresh; clicking a gift opens the passport placeholder.

## M3. Gift passport and prices

- [ ] **M3.1 Price model and freshness.**
  Files: `cg/model/model_price.h/.cpp`, tests.
  Done when: `Classify` tests cover all freshness bounds.

- [ ] **M3.2 Request queue.**
  Files: `cg/market/market_request_queue.*`.
  Done when: opening 50 passports fast sends requests one by one with a pause; the same slug twice sends one request; `FLOOD_WAIT_N` pauses the queue N seconds.

- [ ] **M3.3 Telegram prices.**
  Files: `cg/market/market_telegram_prices.*`.
  Done when: for a gift slug the passport data has floor, average, last sale (with Fragment flag), listed counts, initial price; cheapest listings for the gift's model come from `payments.getResaleStarGifts`.

- [ ] **M3.4 Price service and cache.**
  Files: `cg/market/market_prices.*`, `cg/storage/storage_price_cache.*`.
  Done when: second opening of a passport shows the cached value at once; after restart cached prices appear marked stale; offline shows saved data with "updated N ago".

- [ ] **M3.5 Gram rate and currency switch.**
  Files: `cg/market/market_gram_rate.*`, `cg/ton/ton_client.*` (minimal GET + JSON).
  Done when: values can be shown in Gram, USD or Stars; a failed rate request keeps the old rate and marks USD values stale.

- [ ] **M3.6 Passport screen.**
  Files: `cg/passport/passport_screen.*`, `passport_price_table.*`, `cg/market/market_links.*`.
  Done when: screen shows everything from `ui-v1.md` section 1 that Telegram data provides (per-market comparison waits for the price server); "Open on market" opens the browser; "Watch" is present but disabled until M5.

- [ ] **M3.7 Gift click hook.**
  Files: `settings/settings_credits_graphics.cpp` (one line), `cg/cg_hooks.*`, setting "Follow gift clicks".
  Done when: clicking a unique gift in a chat, in a profile gift list and opening a `t.me/nft/...` link all switch the companion to that gift's passport; the standard Telegram box still opens; focus stays in the main window; with the setting off nothing happens.

## M4. TON wallets by address

- [ ] **M4.1 tonapi client.**
  Files: `cg/ton/ton_client.*`, `cg/ton/README.md`.
  Done when: timeouts, `429` back-off and errors are handled; only allow-listed hosts are reachable; optional API key from settings is sent as a header and never logged.

- [ ] **M4.2 Watched wallets.**
  Files: `cg/ton/ton_wallets.*`, wallets part of `cg/settings/`.
  Done when: user can add (paste, validated by `Wallet::ParseAddress`), label and remove addresses; stored per account; duplicates in other formats are recognized.

- [ ] **M4.3 Wallet NFTs.**
  Files: `cg/assets/assets_wallet_nfts.*`.
  Done when: Telegram gifts, usernames and numbers on a watched address appear in My assets with origin "Wallet"; other NFTs are ignored; one failing wallet shows an error row and does not hide other assets.

- [ ] **M4.4 Dedupe with the profile.**
  Done when: a gift hosted by the profile on a watched wallet appears once; a gift moved from the profile to the wallet appears once after refresh.

- [ ] **M4.5 Ownership proof (research).**
  Goal: decide if TON Connect proof is worth it (needs a hosted manifest and a bridge). Output: a short note in `docs/cg/`, no code.

## M5. Watchlist and alerts

- [ ] **M5.1 Watchlist storage.**
  Files: `cg/alerts/alerts_watchlist.*`.
  Done when: items and rules survive restart, are per account and are removed with the account.

- [ ] **M5.2 Rule evaluation (pure).**
  Files: `cg/model/model_alert_rule.*`, tests.
  Done when: tests cover floor below / above, listed, sold, hysteresis (fires once, re-arms), stale quotes never fire.

- [ ] **M5.3 Checker.**
  Files: `cg/alerts/alerts_checker.*`.
  Done when: checks run every 5 minutes while logged in and unlocked, at most N per round, through the request queue; nothing runs while locked or logged out.

- [ ] **M5.4 Watchlist screen and "Watch" button.**
  Files: `cg/watchlist/watchlist_screen.*`, passport button.
  Done when: user adds a gift or a model floor from the passport, sets a threshold, sees and removes rules.

- [ ] **M5.5 Alert delivery.**
  Files: `cg/alerts/alerts_feed.*`.
  Done when: a fired alert shows in the feed with a badge on the companion and flashes it in the taskbar; reading clears the badge.

## Later (not v1)

* Price server (Cloudflare Workers, Rust) and the per-market comparison in the passport.
* Price chip under gifts in chats (`ui-v1.md` section 1).
* Username auction watchlist (needs a data source for Fragment auctions).
* OS notifications for alerts.
* Developer mode features (roadmap stage 4), off by default.
