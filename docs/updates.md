# Updates: the checker, `/version.json`, and small downloads

Goal: a player learns about a new version without the server storing any game files, and an update is a small download.

## 1. The notice (`/version.json`)
`https://levels.antonretro.com/version.json` is a tiny JSON file (the server code: `server/mvr_server/version.py`, format and rules in
`docs/server_api.md` "The update notice"). It carries the same entry shape as `data/ours/changelog.json`, so one set of release notes feeds both:

```
{"Version": "1.0 Beta 4", "Build": 412, "Date": "2026-11-30", "Title": "Classic Adventure",
 "Changes": ["short line", "..."],
 "Page": "https://github.com/OWNER/REPO/releases/latest",
 "Downloads": {"windows": "https://...", "android": "https://...", "wiiu": "https://..."}}
```
The downloads live on GitHub Releases, Drive or MediaFire; the droplet stores nothing but this file. Only https links on an allow-listed
host are accepted, by the server (`ALLOWED_HOSTS` in version.py) and again by the game (`game/update/UpdateCheck.cpp`).

**Releasing**, on the server, once the files are uploaded to GitHub: 
`python3 /opt/mvr/server/admin.py --db /opt/mvr/data/levels.db version set --version "1.0 Beta 4" --build 412 --date 2026-11-30 --title "Classic Adventure" --page https://github.com/OWNER/REPO/releases/latest --download windows=URL --download android=URL --change "line" --change "line"`
(or `version import release.json`; `version show`; `version clear` to withdraw it). No restart is needed. The release session can
generate `release.json` from `data/ours/changelog.json`. An invalid or non-allowed file is never served, so a typo cannot reach players.

## 2. In the game
- **At startup** one background request (3 s timeout, `game/update/UpdateCheck.cpp`, through the shared HTTP layer, so Windows, Android and
  Wii U all work). Any failure is silent. Only a version **newer** than `MVR_VERSION` counts ("1.0 Beta 3" < "1.0 Beta 4" < "1.0" < "1.0.1").
- A newer version puts a yellow line on the title: **"Update available: 1.0 Beta 4 (U / tap)"**. U, or a click / tap on the line, opens the
  **Update available** screen: version, date and title, the What's new lines, and **Open download page** (the system browser; the platform's own
  link, else the release page), **Later**, **Turn off update checks**. On the Wii U there is no browser, so the link is shown as text.
- **Options > Update check** (On/Off, `"CheckForUpdates"` in config.json) turns the check off. The screen's third button does the same.
- Nothing is downloaded or installed by the game. (Replace-in-place on Windows was left out on purpose: it needs the split package below first,
  and a self-replacing exe is the pattern antivirus dislikes most. See "Later".)
- Tests: `mvr_update_tests` (version order, link rules, parsing, the screen, and a real local server's `/version.json`), the server tests.

## 3. Small updates: the split Windows package (plan, with the release session)
Today the single file is the exe with ~800 MB of data appended. The data almost never changes between betas, the exe always does.
- **Split build:** `MultiverseRevival.exe` (the game, roughly 7-10 MB) + `MultiverseRevival.pak` (all game data, the same pack format as the
  appended one) in the same folder. `engine/platform/Vfs.cpp mountSelf()` now mounts `<exe folder>/MultiverseRevival.pak` when the exe has no
  appended pack, so the same exe works in both layouts.
- **Make the pak** with the existing tool and an empty "exe": `python -I tools/make_pack.py --exe <empty file> --src "<play folder>" --ours data/ours --out MultiverseRevival.pak`
  (Android already does exactly this with `assets/mvr.pack`).
- **Release files:** `MultiverseRevival.exe` (small, every release), `MultiverseRevival.pak` (re-upload only when data changed; name it with a
  data version, e.g. `data-3`), and still the one-file exe for people who want one download. An update then means "download the new exe and
  put it next to the old pak". The notice's `Downloads.windows` should point at the small exe; the page explains the pak.
- **Antivirus:** a 10 MB exe without an appended 800 MB blob and with fixed version info (`app/Version.h`, Windows file properties) looks much
  less like a packer, and is quicker to submit to Microsoft / vendors for allow-listing.
- **Not done here:** building and publishing the split files (the release session owns packaging), a `data version` check in the game
  (so a new exe with an old pak says "download the new data pack"), and optional replace-in-place.

## Later
- Replace-in-place on Windows (download the small exe next to the running one, verify a hash from `version.json`, swap on next start) once the
  split package exists. It would add `"Sha256"` and `"Size"` per download to the notice.
- A `DataVersion` field so the game can tell "exe too new for this pak".
