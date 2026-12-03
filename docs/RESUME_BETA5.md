# Beta 5: final status (2026-12-02 ~19:10)

**Upload this folder:** `E:\mvr_release_staging\BETA5-FINAL\` (7 packages + README.txt, no subfolders). Every older Beta 5 zip elsewhere is superseded.

| Package | Build | Proof |
|---|---|---|
| Windows.zip | ship-71 (local build, tests green but the card-toggle test) | installed in Downloads\Multiverse Revival (18:27) |
| macOS.zip, Linux.tar.gz | ship-71, CI run 46993834938 | CI build only, not run |
| Android.apk | ship-71, CI | not run (no emulator here) |
| 3DS.zip | ship-71, CI, single-file .pak + .cia | earlier ship-69 build booted to a level in Azahar |
| WiiU.zip | ship-71, CI | earlier ship-69 build boots in Cemu, data loads, level not confirmed |
| Wii.zip | earlier 16:9 Wii build (17:48, Wii port branch); the ship-71 CI Wii job failed | earlier build booted to a level in Dolphin |

**Ship 71** (tag ship-71, branch claude/beta5-ship71 @ 6c314d7) = ship 70 + editor opens Small (editor_ui v6 one-time reset; presets 3.25/3.5/4 unchanged) + HUD ignores the UI size slider (row 33) + Solid 1027 art re-picked when drawn (row 34) + CI/macOS fixes.

**Left out / next (5.1):** row 33b (fixed-pixel UI size: broke the no-sliver and UI-pixel tests, reverted; owner modals-kit), the editor card-toggle test (test only), the ship-71 Wii CI job, loading-screens 5a546c2, Wii U level check in Cemu, Android on the TV box.
