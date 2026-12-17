# Updates

Telegram's own updater is disabled in CG builds
(`DESKTOP_APP_DISABLE_AUTOUPDATE`). `Cg::Updates::Checker` replaces it:

1. 30 seconds after start and then every 6 hours it reads
   `https://api.github.com/repos/Asasper/CG/releases/latest`.
2. If the release tag is newer than `Cg::kVersion`, it asks the user.
   "Later" skips that version until the next start.
3. The confirmation opens the fixed GitHub Releases page in the browser.
   CG never downloads or starts an executable. Choose the matching package,
   verify the checksum and close CG before updating. Keep any custom work directory.

Local and test builds with version 0.0.0 skip checks.
A checksum on the same release cannot independently authenticate its publisher.
Automatic installation requires a separate publisher verification design.
