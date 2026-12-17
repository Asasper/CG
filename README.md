# CG – Unofficial Telegram client for traders

<img src="Telegram/Resources/art/icon256.png" width="96" alt="CG icon">

CG is an **unofficial** desktop client for Telegram, built from the open source code of [Telegram Desktop](https://github.com/telegramdesktop/tdesktop). You sign in with your normal Telegram account. On top of the regular messenger, CG adds tools for people who trade Telegram collectible gifts and usernames.

> CG is an independent project. It is not affiliated with, endorsed by or supported by Telegram. It uses the [Telegram API](https://core.telegram.org/api) with its own `api_id`.

## Status

The CG companion is under development. Open **CG companion** in the main menu to explore the portfolio, gift details, public wallet tracking and local alerts. Windows verification is pending. See the [checklist](docs/cg/windows-checks.md) and [roadmap](docs/cg/roadmap.md).

Profile scans use Telegram. Watching a wallet shares its public address with tonapi.io. Gram rates use the same service. CG does not place orders or sign transactions. Prices are estimates.

## Planned features

* **Gift prices in chat** – open a collectible gift and see its floor price, average price, last sale and Fragment listings.
* **Portfolio** – the current value of your gifts and usernames.
* **Usernames** – estimated value of a username and a watchlist of Fragment auctions.
* **Marketplace overview** – prices from Portals, Tonnel, MRKT and Getgems side by side, with fees taken into account.
* **Crypto tools** (later) – live tickers in messages, signal cards and alerts.

## Download

Builds are published on the [Releases](../../releases) page. For a portable copy, unpack the ZIP in its own writable folder and run `CG.exe`. For a per-user installation, use the Windows installer. Match the package to the existing installation, close CG and back up your data before updating. The update prompt opens GitHub Releases. It does not install software.

Supported systems: Windows 10 and above (64 bit). macOS and Linux are planned.

## Building

CG is built on GitHub Actions (`.github/workflows/cg-windows.yml`):

1. Get your own `api_id` and `api_hash` at [my.telegram.org](https://my.telegram.org) (*API development tools*).
2. In the repository, open *Settings → Secrets and variables → Actions* and add two secrets: `API_ID` and `API_HASH`. Never commit them to the code.
3. Open *Actions → CG Windows build → Run workflow* and pick `Debug` or `Release`. The zipped build appears as an artifact of the run.
4. Pushing a tag like `v0.1.0` builds it and publishes a release.

The first run builds all third-party libraries and can take several hours; later runs reuse the cache. To build locally, follow the upstream [Windows build guide][win] and add `-D TDESKTOP_API_ID=... -D TDESKTOP_API_HASH=... -D DESKTOP_APP_DISABLE_AUTOUPDATE=ON -D DESKTOP_APP_DISABLE_CRASH_REPORTS=ON` to `configure.bat`.

## License

CG is free software under the GNU GPL v3 with the OpenSSL exception, the same license as Telegram Desktop. See [LICENSE](LICENSE) and [LEGAL](LEGAL). The source code of every published build is available in this repository.

Credits: [Telegram Desktop](https://github.com/telegramdesktop/tdesktop) by Telegram and its contributors, on which CG is based.

## Third-party

* Qt 6 ([LGPL](http://doc.qt.io/qt-6/lgpl.html)) slightly patched
* OpenSSL 3.2.1 ([Apache License 2.0](https://openssl-library.org/source/license/apache-license-2.0.txt))
* WebRTC ([New BSD License](https://github.com/desktop-app/tg_owt/blob/master/LICENSE))
* zlib ([zlib License](http://www.zlib.net/zlib_license.html))
* LZMA SDK 9.20 ([public domain](http://www.7-zip.org/sdk.html))
* liblzma ([public domain](http://tukaani.org/xz/))
* Google Breakpad ([License](https://chromium.googlesource.com/breakpad/breakpad/+/master/LICENSE))
* Google Crashpad ([Apache License 2.0](https://chromium.googlesource.com/crashpad/crashpad/+/master/LICENSE))
* GYP ([BSD License](https://github.com/bnoordhuis/gyp/blob/master/LICENSE))
* Ninja ([Apache License 2.0](https://github.com/ninja-build/ninja/blob/master/COPYING))
* OpenAL Soft ([LGPL](https://github.com/kcat/openal-soft/blob/master/COPYING))
* Opus codec ([BSD License](http://www.opus-codec.org/license/))
* FFmpeg ([LGPL](https://www.ffmpeg.org/legal.html))
* Guideline Support Library ([MIT License](https://github.com/Microsoft/GSL/blob/master/LICENSE))
* Range-v3 ([Boost License](https://github.com/ericniebler/range-v3/blob/master/LICENSE.txt))
* Open Sans font ([Apache License 2.0](http://www.apache.org/licenses/LICENSE-2.0.html))
* Vazirmatn font ([SIL Open Font License 1.1](https://github.com/rastikerdar/vazirmatn/blob/master/OFL.txt))
* Emoji alpha codes ([MIT License](https://github.com/emojione/emojione/blob/master/extras/alpha-codes/LICENSE.md))
* xxHash ([BSD License](https://github.com/Cyan4973/xxHash/blob/dev/LICENSE))
* QR Code generator ([MIT License](https://github.com/nayuki/QR-Code-generator#license))
* CMake ([New BSD License](https://github.com/Kitware/CMake/blob/master/Copyright.txt))
* Hunspell ([LGPL](https://github.com/hunspell/hunspell/blob/master/COPYING.LESSER))
* zxcvbn-c ([MIT License](https://github.com/tsyrogit/zxcvbn-c/blob/master/LICENSE.txt))
* twidget ([BSD 3-Clause License](https://github.com/TelegramMessenger/twidget/blob/main/LICENSE))
* litehtml ([BSD 3-Clause License](https://github.com/litehtml/litehtml/blob/master/LICENSE))
* Gumbo ([Apache License 2.0](https://github.com/google/gumbo-parser/blob/master/COPYING))
* Nova ([Mozilla Public License 2.0](https://github.com/trynova/nova/blob/main/LICENSE.md))
* FrequencyWords by Hermit Dave ([Creative Commons Attribution-ShareAlike 4.0](https://creativecommons.org/licenses/by-sa/4.0/))

## Build instructions

* [Windows][win]
* [macOS][mac]
* [GNU/Linux using Docker][linux]

[//]: # (LINKS)
[telegram]: https://telegram.org
[telegram_desktop]: https://desktop.telegram.org
[telegram_api]: https://core.telegram.org
[telegram_proto]: https://core.telegram.org/mtproto
[license]: LICENSE
[win]: docs/building-win.md
[mac]: docs/building-mac.md
[linux]: docs/building-linux.md
[preview_image]: https://github.com/telegramdesktop/tdesktop/blob/dev/docs/assets/preview.png "Preview of Telegram Desktop"
[preview_image_url]: https://raw.githubusercontent.com/telegramdesktop/tdesktop/dev/docs/assets/preview.png

## Thanks to

<a href="https://depot.dev">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="https://depot.dev/assets/brand/1693758816/depot-logo-horizontal-on-dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="https://depot.dev/assets/brand/1693758816/depot-logo-horizontal-on-light.svg">
    <img alt="Depot" src="https://depot.dev/assets/brand/1693758816/depot-logo-horizontal-on-light.svg" width="150">
  </picture>
</a>

CI infrastructure sponsored by [Depot](https://depot.dev) — fast GitHub Actions runners.

