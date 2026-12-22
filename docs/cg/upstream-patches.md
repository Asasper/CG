# Upstream patches

Every CG change to a file that comes from Telegram Desktop is listed here, so a merge from upstream knows what to re-apply. Rules: [coding-guidelines.md](coding-guidelines.md), section 6. Update this table in the same commit as the patch.

## Rebranding (done)

| File | Change | Why |
|---|---|---|
| `Telegram/SourceFiles/core/version.h` | `AppId`, `AppName`, `AppFile` | own name and Windows app id, no clash with Telegram |
| `Telegram/SourceFiles/platform/win/windows_app_user_model_id.cpp` | `AppUserModelIdBase` = `CG.Desktop` | own taskbar group and notifications |
| `Telegram/Resources/winrc/Telegram.rc`, `Updater.rc` | company, product and description strings | file properties show CG |
| `Telegram/SourceFiles/boxes/about_box.cpp` | About title | shows CG as an unofficial client |
| `Telegram/SourceFiles/window/window_main_menu.cpp` | app name and link to the CG repository | main menu footer |
| `Telegram/SourceFiles/window/notifications_manager_default.cpp` | `AppName` instead of "Telegram Desktop" | hidden-name notifications |
| `Telegram/SourceFiles/settings/sections/settings_notifications.cpp` | `AppName` in the notification sample | same |
| `Telegram/Resources/art/icon*`, `logo_256*` | CG icon (`tools/cg/make_icon.py`) | the Telegram logo must not be used |
| `.github/workflows/` | upstream workflows removed, `cg-windows.yml` added | own CI |
| `AGENTS.md`, `README.md` | "CG fork" section, CG readme | fork rules |

## Distribution (done)

| File | Change | Why |
|---|---|---|
| `Telegram/CMakeLists.txt` | `include(cmake/cg_sources.cmake) # CG` after the main source list | CG sources and `CG_VERSION` |
| `Telegram/SourceFiles/core/sandbox.cpp` | Notify `Cg::ReopenCompanion()` on an external `CMD:show` | Restore a temporarily dismissed companion on relaunch |
| `Telegram/SourceFiles/core/application.cpp` | `#include "cg/cg_hooks.h"`; `Cg::PassAccessGate()` in `Application::run()` before windows; `Cg::Start()` after `finishFirstShow()`; `Cg::Finish()` first in `~Application()` | access gate and update checker |
| `Telegram/Resources/langs/lang.strings` | `lng_cg_*` keys before `// Keys finished` | CG UI strings |

## Feature hooks under verification

These hooks implement the integration points in [architecture.md](architecture.md), section 7.

| File | Change | Task |
|---|---|---|
| `Telegram/CMakeLists.txt` | `include(cmake/cg_tests.cmake) # CG` | M1.1 |
| `Telegram/cmake/td_ui.cmake` | `cg/cg.style` in `style_files` | M1.1 |
| `Telegram/SourceFiles/window/window_main_menu.cpp` | "CG companion" item | M1.6 |
| `Telegram/SourceFiles/settings/settings_credits_graphics.cpp` | `Cg::UniqueGiftShown()` in `GenericCreditsEntryBox` | M3.7 |
