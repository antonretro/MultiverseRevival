# 2019 Mario.exe — online layer (from strings only; request bodies need Ghidra)

Raw strings with file offsets: `network_strings_2019.txt` (UTF-16 strings, region 0x398000–0x3a0000).

## Hosts (confirmed)

| Host | Role (from surrounding strings) |
|---|---|
| `https://superfanmademariobros-cc9a3.firebaseio.com/` | Production Firebase Realtime DB (REST, `<path>.json`) |
| `https://sfmb-test.firebaseio.com/` | Test Firebase DB, used by metainfo code paths |
| `https://sfmb-auth-bot.glitch.me/auth` | Login/auth (`authenticate`) |
| `https://sfmb-bot.glitch.me/` (+ `/upload/showcase`) | Upload bot / showcase |
| `https://sfmb-cache-bot.glitch.me/` (`%lsupdatemetainfo`) | Metainfo cache rebuild |
| `http://rhasya.iptime.org:8080/sfmb_update` (`%ls/update.json`) | Auto-updater file server |

## Firebase collections (confirmed names; usage per nearby log strings)

| Path | Contents (field names seen) |
|---|---|
| `a8_maps` | Stage files (upload/download) |
| `a8_metainfos` | Stage metadata: `Cleared`, `Failed`, `Like`, `CreatorComment`, `DeveloperRating`, `GameTheme`, `ModeratorRatings`, `Download`, `Tags` |
| `a8_records` → `<uid>/ClearRecords/<user>.json` | Clear records, death positions |
| `a8_comments` | Stage comments |
| `users` | `LastUploaded`, `LastPlayed`, `SecureText`, `Permission`, `PlayCount`, `EXP`, `DiscordInfo`, `Country`, `Avatar` |
| `users/<id>/PCInfo/<n>.json`, `.../Status.json` | Registered PCs: `Name`, `MAC`, `Active`, `Used`, `LastActiveDate` |
| `serverinfo` | Server info / version gate |
| `log/_last_index.json`, `log/%08d.json` | Remote client log |
| `deleted_maps/_metainfos/_records/_comments` | Soft-delete archives |
| register / ticket / authenticate | Registration-ticket and auth flow |

## What this means for a revival server

- Most traffic is plain **Firebase REST** (`GET/PUT/PATCH <host><path>.json`). A small local server that stores JSON per path covers most of it.
- Auth, upload-showcase and cache go to the **glitch bots**. Their request/response format must be read from `ServerRequest::*` and `GameStateRegisterUser::*` in Ghidra.
- `PCInfo` stores the PC **MAC address** and name. Note: the client sends hardware identifiers. A revival server should not need to keep them.
- Still to check in Ghidra: curl `CURLOPT_SSL_VERIFYPEER` setting, how `SecureText` / `Permission` gate access, Discord permission check.
