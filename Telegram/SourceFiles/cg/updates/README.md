# Updates

Telegram's own updater is disabled in CG builds
(`DESKTOP_APP_DISABLE_AUTOUPDATE`). `Cg::Updates::Checker` replaces it:

1. 30 seconds after start and then every 6 hours it reads
   `https://api.github.com/repos/Asasper/CG/releases/latest`.
2. If the release tag is newer than `Cg::kVersion`, it asks the user.
   "Later" skips that version until the next start.
3. It downloads `*-setup.exe` and `*-setup.exe.sha256` (only from
   `https://github.com/Asasper/CG/releases/download/`), checks the SHA-256,
   saves the installer to the temp folder, runs it with `/SILENT` and quits.
   The installer (`Telegram/build/cg_setup.iss`) starts CG again.

Builds with version `0.0.0` (local and test builds) never check.

Known limit: the checksum comes from the same release, so it protects
against broken downloads, not against a compromised GitHub account.
Signing releases is planned.
