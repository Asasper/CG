# Windows verification

Use a fresh Windows x64 environment and a full checkout with pinned submodules.
Build with the limited test API option. Never use a real profile or publish a test package.

## Automated checks

The Windows job runs the standalone cg_tests executable before packaging.
Manual test-API jobs also launch a copy in a fresh directory, look for a responsive
window titled CG and request normal closure. This only tests initial startup.
It cannot verify sign-in, the companion or data retrieval.

## Manual acceptance

1. Test first launch, cancelled access and normal exit. Check launch in the tray.
2. With authorized synthetic accounts, test sign-in, switching, logout, passcode and
   OS lock. Verify no assets, saved input or alerts leak between accounts.
3. Test light and dark themes at 100% and 200%, two monitors including negative
   coordinates, both dock sides, the snap threshold, maximize, minimize and restart.
4. Scan more than 100 gifts. Check hosted gifts, usernames, collectible numbers,
   thumbnails when available and totals for priced assets only. Disconnect midway.
5. Compare a gift opened from chat, profile and a link. Check native focus,
   floor, average, sale origin, listing counts, model prices and cache age offline.
6. Use public test addresses in both formats. Test duplicates, unrelated NFTs,
   failed pages, rate limits, interrupted requests and removal during refresh.
7. Test threshold crossing, rearming, listing and sale transitions. Verify stale
   quotes never trigger, then lock during a request and check persisted state.
8. Test portable and installed copies separately, including custom work directories.
   Use disposable marker files to check retention after normal and silent uninstall,
   including upgrades from older installers. Check LICENSE and LEGAL in both packages.
