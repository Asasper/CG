# CG code

Everything CG adds to Telegram Desktop lives in this folder. Upstream code
calls CG only through `cg_hooks.h`; every such call is marked `// CG` and
listed in [docs/cg/upstream-patches.md](../../../docs/cg/upstream-patches.md).
The overall design is in [docs/cg/architecture.md](../../../docs/cg/architecture.md).

| Path | What it does |
|---|---|
| `cg_hooks.*` | `PassAccessGate()` before any window, `Start()` after the main window is shown, `Finish()` on shutdown. |
| `cg_version.h` | CG version. CI sets it from the release tag `vX.Y.Z` (`-D CG_VERSION=...`); local and test builds are `0.0.0`, which turns update checks off. |
| `access/` | Private-testing gate: asks for the access code at startup. |
| `updates/` | Updates from GitHub Releases. |

Sources are listed in `Telegram/cmake/cg_sources.cmake`. UI strings use
`lng_cg_*` keys in `Telegram/Resources/langs/lang.strings`.
