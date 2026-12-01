# How Demo 2.1 gets its shared levels (and how Revival could use it)

Written for neoarc and Anthony, 2026-12-01. Mario Multiverse by neoarc.

This covers how Demo 2.1's "Demo Stage World" fetches levels. Most of it comes from reading the Demo 2.1 exe. After neoarc gave his OK
(relayed by Anthony), it was checked with **three** read-only requests to the live server (§3). Nothing was uploaded, no account was
used, and no login was made.

Labels: **[C]** = read from the exe or seen in the live reply. **[I]** = inferred.

## 1. Short version

- Demo 2.1 has **one** call to neoarc's server: a plain **GET** of `http://146.56.38.22:20000/stages.json`. [C]
  - No login, no token and no encryption. The reply is one JSON array that lists every shared level. [C]
- Search, "Pick random stage" and sorting happen **in the game**, on that list. The server has no search or paging. [C]
- The level files and preview pictures are **not** on neoarc's server. Each entry holds Discord CDN attachment links
  (`cdn.discordapp.com/attachments/...`). Discord signs these links, and they expire. [C]
- The list is built from the threads of the Discord level-sharing forum (guild `927874561171677194`). Each entry is one thread. [C]
- Unlike 7.8's encrypted `/rpc?type=e2x` (`docs/server_protocol.md`), Demo 2.1 uses none of that for levels. [C]

## 2. What the Demo 2.1 exe does (static analysis)

Addresses are Demo 2.1 (8.3.2.101) virtual addresses.

| What | Where | Detail |
|---|---|---|
| Server base URL | static init `0x00437200` → global `0x00cb62e8` | A 25-char wide string, hidden with the usual `word[i] ^= i + 0x77` trick: **`http://146.56.38.22:20000`**. Stored as a `NaEncryptedString`. Earlier notes listed this as "unresolved": the static initializer was not a Ghidra function. [C] |
| List request | `DemoServerRpc::GetDemoStageList` `0x00648600` | Builds `{"command": "stages.json", "count": n}`. `stages.json` is itself an XOR-hidden string. [C] |
| Sender | `0x00649ab0` | URL = `"%s/%s"` % (base, `command`). It calls the curl helper `0x0053d880` with an **empty body**, so no `POSTFIELDS` is set and libcurl sends a **GET**. `count` is never sent. [C] |
| curl helper | `0x0053d880` | Optional header list, `CURLOPT_URL`, `FOLLOWLOCATION 1`, `SSL_VERIFYPEER 0`, and `POSTFIELDS` only when the body is not empty. User-Agent is `NaCurl in MarioMultiverse/5.4`, the same as 7.8. [C] |
| Reply checks | `0x00649ab0` | Empty reply → `{"error": "Connection failed"}`. Text contains `Forbidden` → error. Anything else is parsed as JSON. [C] |
| List entry | `DemoStageMetaInfo` `0x00438600` | Reads `thread_id, title, author_name, author_id, author_avatar_url, description, main_image_url, main_map_file_url, reactions`. [C] |
| Level download | `0x00648c10` | GETs `main_map_file_url` and saves it to `Resources\Map\Download\<name>.sfmb_map`. If the reply has `<Message>…</Message>` (a storage error page), the download fails. [C] Sends a `Content-Type: application/json` header, which a GET does not need. [C] |
| Picture cache | `0x00649200` | GETs an image URL into `Cache\<name>`. Used for previews and avatars. [C for the folder; I for which pictures] |
| Discord thread | `0x00557490` | "Open a Discord thread" opens `https://discord.com/channels/927874561171677194/<thread_id>`. [C] |

Demo 2.1's JSON key table also has 64 names. It adds `publicIP os osBits oauthToken mode gameMetaData contest server gameServer
updateServer event amount` to 7.8's 46 keys. These belong to the compiled-out online layer, not to the stage list. [C names; I use]

## 3. Live check (read-only)

All requests used User-Agent `MultiverseRevival` from Anthony's PC, more than 1 s apart, on 2026-12-01 at about 20:40 UTC:

| # | Request | Result |
|---|---|---|
| 1 | `GET http://146.56.38.22:20000/stages.json` | `200`, `X-Powered-By: Express`, `Content-Type: text/html; charset=utf-8` (the body is JSON), 1,225,440 bytes, with an `ETag`. No compression. [C] |
| 2 | the same, with `If-None-Match: <that ETag>` | `304`, 0 bytes. So conditional GETs work, and a client can refresh cheaply. [C] |
| 3 | `GET` one `main_map_file_url` (Discord CDN) | `200`, 8,161 bytes, `application/octet-stream`. Starts with `Neoarc's bJson v0.1\|`. Our `recovery/tools/sfmb_map.py` and the game read it. [C] |

**What the list held** (counts only; no names or ids are copied here) [C]:

- 1,604 entries, newest thread first, 633 different authors.
- 1,440 entries have a level file. 164 have none (a forum post without a `.sfmb_map`).
- 1,086 have a preview picture. All avatars are Discord CDN URLs.
- File links carry Discord's `ex=` expiry. 1,430 were still valid and 10 had already expired. The latest `ex` was about 24 h ahead, so the
  server seems to refresh the links regularly. [I]
- Title: up to 99 chars. Description: free text up to 1,409 chars.
- `reactions` is a JSON object stored **as a string**: emoji (or custom-emoji name) → count. For example `{"jump":3,"🔥":1}`.

One entry, with made-up values:

```json
{
  "thread_id": "1500000000000000000",
  "title": "Example Level",
  "description": "free text from the forum post",
  "author_id": "100000000000000000",
  "author_name": "someone",
  "author_avatar_url": "https://cdn.discordapp.com/embed/avatars/2.png",
  "main_image_url": "https://cdn.discordapp.com/attachments/<thread>/<file>/image.png?ex=..&is=..&hm=..",
  "main_map_file_url": "https://cdn.discordapp.com/attachments/<thread>/<file>/example.sfmb_map?ex=..&is=..&hm=..",
  "reactions": "{\"jump\":1}"
}
```

## 4. Small things neoarc might want (only suggestions)

- **Compression:** the list is 1.2 MB uncompressed. Turning on gzip in Express (the `compression` middleware) would make it about 5–10× smaller. [I]
- **Content type:** `application/json` instead of `text/html`. Harmless today.
- **Incremental fetch:** an optional `?since=<thread_id>`, or `?limit=&offset=`, would let clients skip the full list. The ETag/304 already helps a
  lot.
- **Expiring links:** a client that keeps the list for a day gets dead file links. Revival will handle this by fetching the list again (§5).
  A stable redirect such as `/map/<thread_id>` → current CDN link would be simpler for every client. [I]

## 5. Design: "neoarc's server" in the Levels hub (not built yet)

Status: a proposal for Anthony and neoarc. Nothing is built until Anthony OKs it.

### Where it lives

- LEVELS hub → ONLINE → a source switch at the top: **Revival levels** (our server, `docs/server_api.md`) | **neoarc's server**. The
  tab reads "neoarc's server — Mario Multiverse community levels". [I]
- Code: one more `IStageService` implementation, `NeoarcStageService` (`game/levels/`), next to `OnlineStageService`. The hub already
  works only through `IStageService` (`StageService.h`), so the card grid, search, filters and download flow are reused. [C for the interface]

### Mapping to `StageMeta`

| `StageMeta` | from | Notes |
|---|---|---|
| `id` | `thread_id` | |
| `title` | `title` | shown, passed through our name filter |
| `creator` / `creatorId` | `author_name` / `author_id` | shown as "by <name>" |
| `likes` | sum of `reactions` counts | **count only.** No emoji or custom text is shown. |
| `comment` | — | **`description` is not shown.** It is free text, and the preset-message rule allows only title and creator. |
| `previewFile` | `main_image_url` (cached) | see "Pictures" below |
| `updatedId` | `thread_id` (Discord snowflakes grow with time) | gives "Newest" sorting |
| `style` / `theme` | read from the `.sfmb_map` after download | the list has no style; filters work on downloaded levels |
| entries without `main_map_file_url` | hidden | |

Not supported here: like, rate, report, upload, find by code. The buttons are greyed out with "Not available on neoarc's server". Nothing
is ever written to his server.

### Fetching (polite and cheap)

- **List:** `GET /stages.json` with `If-None-Match` from a disk cache (`Cache/neoarc/stages.json` + `etag.txt`). At most once per 10 min, and only
  when the tab is open. The user can force a refresh, but the 10 min cooldown still applies. User-Agent `MultiverseRevival/<version>`.
  Timeouts: 5 s connect, 30 s total.
- **Download** (only when the player presses Download): GET `main_map_file_url`, then check that the file starts with `Neoarc's bJson v0.1|`
  or `{`, is ≤ 1 MB, and loads with our level loader. If the link expired (403/404 from Discord), refetch the list once (conditional) and
  retry with the new link.
- **Pictures:** load lazily, only for cards on screen, 2 at a time, ≤ 300 KB each, cached on disk (`Cache/neoarc/img/<thread_id>.png`).
  They come from Discord's CDN, not from his server.
- **Offline-safe:** without network the tab shows the cached list with an "Offline — showing saved list" banner. Downloaded levels are
  ordinary local files and always play.
- **Platforms:** the list is plain http, so it works everywhere. Discord CDN is https only. On consoles where TLS fails, Download shows the
  `tlsProblemMessage` text. [I]

### Downloaded copy (marked, credited)

- Saved to `MyLevels/Downloaded/neoarc/<thread_id>.sfmb_map` with a small sidecar `<thread_id>.json`:
  `{source:"neoarc", thread_id, title, author_name, author_id, downloaded:<unix time>}`. [I]
- The card shows "by <author_name> · from neoarc's server". The level's own `Title` stays as the creator wrote it.
- **Edit:** opens a **copy** in My Levels and sets `MvrCopiedFrom = "neoarc:<thread_id>"`. Then the remix and duplicate rules in
  `docs/server_protocol.md` §6 apply if anyone uploads it to the Revival server: credit plus a "too similar" check.
- **Delete:** removes only the local copy.
- Optional (PC only): an "Open Discord thread" button → `discord.com/channels/927874561171677194/<thread_id>`, like the Demo.

### Moderation and privacy

- Text shown: **title and creator name only**, both through the same automatic name filter as our own server. The description and the emoji
  in reactions are not shown.
- Avatars are not shown. Every card uses a generic creator icon.
- Pictures are forum attachments that neoarc's Discord already moderates. Proposal: show them, with an option "Show level pictures from
  neoarc's server" (on by default). Open question below.
- We store only what is needed to play and credit: the level file plus the sidecar above. Nothing about the player is sent: no token and
  no id, only a generic User-Agent.

### Open questions for Anthony and neoarc

1. Is plain `http://146.56.38.22:20000` the address to keep, or will there be a hostname? An IP in the game is hard to change later. Our
   `ServerList` can also ship it in `servers.json`.
2. Pictures on or off by default?
3. Should Revival show the "jump" reaction count as likes, or nothing?
4. Would neoarc add gzip, or a stable `/map/<thread_id>` link (§4)?
5. Uploading **to** neoarc's server or forum stays out of scope unless he gives a separate OK.
