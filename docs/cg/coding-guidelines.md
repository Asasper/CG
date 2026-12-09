# CG coding guidelines

Rules for CG code in this fork. CG follows the upstream Telegram Desktop rules in [AGENTS.md](../../AGENTS.md) and [REVIEW.md](../../REVIEW.md); this file adds only what is specific to CG. Where they conflict, the "CG fork" section of `AGENTS.md` wins. See [architecture.md](architecture.md) for where code goes.

## 1. Where code goes

* All CG C++ code lives in `Telegram/SourceFiles/cg/`, in the folder of its module (architecture, section 4). New folder = new module = new `README.md`.
* CG CMake lists live in `Telegram/cmake/cg_sources.cmake` and `Telegram/cmake/cg_tests.cmake`, not in upstream CMake files.
* CG styles: `Telegram/SourceFiles/cg/cg.style` (one file until it grows past ~300 lines; then one `.style` per screen folder).
* CG text: `lng_cg_*` keys in the CG block of `lang.strings`.
* Docs: `docs/cg/`. Never commit files outside these places unless it is a listed upstream patch (section 6).

## 2. Naming (tdesktop style)

| Thing | Style | Example |
|---|---|---|
| Namespace | `Cg::<Module>`, PascalCase | `Cg::Market`, `Cg::Companion` |
| Class / struct / enum | PascalCase | `PriceQuote`, `enum class Freshness` |
| Method, local variable | camelCase | `refresh()`, `const auto quote = ...` |
| Free function | PascalCase | `MergeAssets()`, `DockedGeometry()` |
| Member | `_camelCase` | `_requestId` |
| Constant | `kPascalCase` in an anonymous namespace | `constexpr auto kStaleAfter = TimeId(300);` |
| File | `<folder>_<name>.h/.cpp`, snake_case | `market/market_prices.cpp` |
| Style name | `cg` prefix | `st::cgPassportTitle` |
| Lang key | `lng_cg_` prefix | `lng_cg_portfolio_empty` |
| Pref key | `cg_` prefix | `cg_watchlist` |
| Log line | `CG <Module>: ...` | `LOG(("CG Market: value info failed %1").arg(...))` |

Use `Cg::Settings` only fully qualified from outside `cg/`, because upstream already has `::Settings`.

## 3. Files and size

* One public class (or one group of free functions on one subject) per `.h/.cpp` pair. Helpers stay in the `.cpp` anonymous namespace.
* Targets: header ≤ 150 lines, source ≤ 400 lines. Over 600 lines is a review blocker: split by responsibility, not by "part 1 / part 2".
* Headers forward-declare upstream types (`namespace Main { class Session; }`) instead of including big headers.
* A widget does not talk to the network; a source does not create widgets (architecture, section 3).
* Reuse upstream code instead of copying it: `Data::MyUniqueGiftsSlice`, `Api::FromTL`, `Wallet::ParseAddress`, `Ui::` widgets, `rpl`, `crl`, `base::Timer`. Copying an upstream function into `cg/` is allowed only when it is private there and small; say where it came from in the commit message.

## 4. Code style

* Follow `REVIEW.md` and the "Coding Style" rules in `AGENTS.md`: `auto`, `u"..."_q`, `not_null`, `rpl` lifetimes, no `(void)` casts, empty line before a class's closing brace, operators at the start of continuation lines.
* No hard-coded pixel sizes: every size and margin goes to `cg.style`. Animation durations are `constexpr crl::time` in the `.cpp`.
* Every API callback that captures something shorter-lived than the session is guarded (`crl::guard`, an owned `MTP::Sender`, or a stored and cancelled request id), as `AGENTS.md` "API Request Callback Lifetime" says.
* Keep it simple: no interfaces with one implementation, no options nobody asked for, no generic frameworks. Add an abstraction when the second real user appears.

## 5. Comments and module READMEs

* Code says *what*; a comment may say only *why*, in one line, when the reason is not visible from the code: `_limit = 100; // the server rejects anything larger`. Upstream allows at most two such lines per commit; CG keeps that limit.
* Longer explanations (design, edge cases, which API returns what) go to the module's `README.md`, not into code.
* Every folder in `cg/` has a `README.md` of 10–30 lines:
  1. what the module does (one sentence);
  2. public classes and their one-line jobs;
  3. what it depends on and what it must not depend on;
  4. non-obvious rules (rate limits, stale thresholds, privacy notes).
* No line numbers in docs or comments; name the function and file instead.

## 6. Upstream patches

A change in a file that is not under `cg/`, `docs/cg/`, `tools/cg/`, `Telegram/cmake/cg_*.cmake` or `.github/workflows/cg-*` is an **upstream patch**.

* Keep each patch to one line (a call into `cg/cg_hooks.h`) or the smallest possible block. Logic belongs in `cg/`, never in the upstream file.
* Mark it so `git grep -n "CG"` finds it:
  * C++: `Cg::UniqueGiftShown(session, *unique); // CG` and `#include "cg/cg_hooks.h" // CG`;
  * CMake: `include(cmake/cg_sources.cmake) # CG`;
  * `lang.strings`: the block starts with `// CG strings` and ends with `// CG strings end`.
  Rebranding patches that only replace a string (app name, ids) are not marked, because the marker would itself be a conflict source; they are listed in the table anyway.
* Add every patch to [upstream-patches.md](upstream-patches.md) in the same commit: file, what, why.
* Do not reformat, reorder or "clean up" upstream code; do not fix upstream bugs in this fork unless they block CG (and then list the fix).

## 7. Tests and manual checks

* Pure code (`cg/model/`, `companion_geometry.h`) has unit tests in `cg/tests/`, built by `Telegram/cmake/cg_tests.cmake` as a small executable linked only to `lib_base` and Qt Core (like upstream `test_wallet_card_tint`). Each test file covers one header: `tests/test_cg_dedupe.cpp`, `tests/test_cg_alert_rule.cpp`, ...
* Code that needs a session or widgets is checked manually. Every task in [tasks.md](tasks.md) has a "Done when" list; copy it into the pull request description and tick it after running the build.
* Always check, for any UI task: light and dark theme, 100 % and 200 % interface scale, a second monitor, logout / login with another account, passcode lock and unlock, app start with no network.
* A feature that calls the network is checked once with the network off and once with a slow network (Windows: a throttling proxy or Clumsy).

## 8. Commits and branches

* Messages in English. Subject: one plain line in the imperative, about 50–60 characters, like the existing log: `Add the companion window docking`, `Load profile gifts for the portfolio`. Usually no body; one or two lines only if the subject cannot say what was done.
* No `Co-Authored-By:` or any tool or assistant attribution trailer, no `[ai]` prefix on product commits (`AGENTS.md`, "Commits").
* One task from `tasks.md` = one commit (or a few, each building). Do not mix an upstream merge with CG changes.
* Branches: `cg-setup` today; later `main` for releases and short-lived `cg/<task-id>` branches (for example `cg/m1-3-companion-window`), merged after the CI build is green.

## 9. Keeping upstream merges easy

* Add `telegramdesktop/tdesktop` as the `upstream` remote and merge `upstream/dev` into the CG branch regularly (at least every upstream release), in a separate commit `Merge upstream <version>`.
* Conflicts should only appear in the files listed in `upstream-patches.md`. Resolve by taking upstream's version and re-applying the one-line hook.
* When an upstream API that CG uses changes (`Data::UniqueGift`, `MyUniqueGiftsSlice`, `api.tl` constructors), the fix goes into the CG adapter that wraps it (`assets/`, `market/`), not into upstream code. That is why only `*Source` / `*Prices` classes touch MTP types.
* Never edit `api.tl`, generated files or submodules.
* After each merge: build on CI, run the CG unit tests, and run the manual checks of M1 (companion docking) and M3 (passport from a chat gift).

## 10. New developer quick start

1. Read `README.md`, `docs/cg/roadmap.md`, `docs/cg/architecture.md`, this file and `docs/cg/tasks.md`.
2. `git submodule update --init --recursive` (the `lib_*` folders and `codegen` are submodules and are empty after a plain clone).
3. Build with the GitHub Actions workflow (see `README.md`) or locally with the upstream Windows guide.
4. Pick the first open task in `tasks.md`.
