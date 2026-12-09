# CG v1 screens

> **Superseded (2026-12-09).** CG now shows its tools in a separate companion window docked to the main window, not in a panel inside the chat window. See [architecture.md](architecture.md) and the design canvas "CG — magnetic window: gift passport". This file is kept for history.

Design mockups: https://claude.ai/artifact/EbjYRnGKaXzW2Z3SQ5RsWA (private to the project owner). All numbers in the mockups are sample data.

Look: dark theme, accent green `#10B981` (text accent `#34D399`), font Inter, the CG icon from `tools/cg/make_icon.py`.

## 1. Chat with the gift value panel

* A collectible gift in a chat gets a small price chip under it: floor price of its model and the model's rarity.
* Clicking the gift opens a right-hand **Gift value** panel instead of (or next to) the standard gift box:
  * gift name, number and issued count;
  * model, backdrop and symbol with rarity;
  * floor price for this model, average price (30 days), last sale with market, initial price in Stars;
  * **Where to sell**: floor, fee and net amount for MRKT, Portals, Tonnel, Getgems and the Telegram market; the best net amount is highlighted;
  * buttons: open on the best market, track the gift.
* The top bar shows the portfolio total and daily change; clicking it opens the portfolio.

Data: `payments.getUniqueStarGiftValueInfo` for floor, average, last sale and Fragment listings; the price service (roadmap stage 3) for the per-market comparison.

## 2. Portfolio

* KPI row: total value, 7-day change, number of gifts, number of usernames.
* Value chart with 24h / 7d / 30d / All.
* Usernames card with estimated value and purchase price.
* Gifts table: gift, traits, floor, 7-day change, best market, value. Currency switch TON / USD / Stars.

Data: `payments.getSavedStarGifts` for own gifts with `value_usd_amount`; `fragment.getCollectibleInfo` for usernames.

## 3. Username value and watchlist

* Username card: status (owned, for sale, auction), estimated value range with the note that it is an estimate, factors (length, dictionary word, similar sales), comparable Fragment sales.
* Auction watchlist: current bid, time left, alerts 1 hour and 10 minutes before the end and when the user's price is outbid.

## 4. Settings

* New sections **CG: Trading** and **CG: Privacy options** in the standard settings list.
* Trading: price chip on gifts (on), auction alerts (on), portfolio in the top bar (on), prices in USD (off), markets used in the comparison.
* Privacy options, all off by default, with a warning that Telegram's rules for third-party apps do not allow them: hide read receipts, hide online status, hide typing, keep deleted messages, keep edit history.
