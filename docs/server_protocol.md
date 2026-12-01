# Online protocol (v7.8) and the Multiverse Revival server

This spec covers what a server must do to answer the v7.8 client (and later our rebuild).
It comes from **static analysis only**. No neoarc host was connected to, resolved or fetched.

Labels: **[C]** = read from code or data. **[I]** = inferred (likely, but not proven by code).

## Sources

- `recovery/bin/v7.8-2023/Mario.exe` (7.8.0.6818, built Aug 2021 and repacked 2023) and `MarioMapEditor.exe` from the same folder. [C]
  - The `recovery/export/Mario78` decompile is of **this** exe. Its addresses (security cookie `0x0090bef0`, `.rdata` tables) fit only the
    `v7.8-2023` folder, not `recovery/bin/v7.8`. [C]
- The MapEditor has no decompile. Its upload code was read by disassembling the exe directly. [C]
- Helper scripts used: `recovery/tools/blob_strings.py`, plus throw-away capstone scripts that disassemble a function and label its
  JSON keys and strings.
- Earlier notes: `docs/v78_findings.md` ("Online layer"), `docs/network_2019.md`, `docs/network_and_data_demo21.md`.

## 1. Transport

### 1.1 Endpoints

| URL | Use | Code |
|---|---|---|
| `http://neoarc.synology.me:50000/rpc?type=e2x` | All RPC commands (§2) | blob `FUN_0058eb30`, sender `FUN_00595290` [C] |
| `http://neoarc.synology.me:50001/reportStage` | Stage report, plain JSON (§4.1) | `FUN_005c9d90` [C] |
| `http://neoarc.synology.me:50001/upload/showcase` | Screenshot plus JSON, multipart (§4.2) | `FUN_0062e230` [C] |
| update base URL (from `getUpdateBaseUrl`) | Updater file download, `GET <url>/<file>?r=<n>` | `FUN_00590f00` [C] |

- All URLs are plain `http://`. None of them is in clear text: each is a hidden 0x77-XOR blob (see `docs/v78_findings.md`). [C]
- A revival points the client at its own host by changing these blobs (a binary patch) or by redirecting the name locally (hosts file).
  This doc does not do either. [I]

### 1.2 HTTP request (NaCurl)

`FUN_004e9850` (NaCurl POST) sets only these libcurl options [C]:

| Option | Value |
|---|---|
| `CURLOPT_URL` (10002) | the URL above |
| `CURLOPT_FOLLOWLOCATION` (52) | 1 |
| `CURLOPT_SSL_VERIFYPEER` (64) | 0 (TLS would not be checked, but every URL is http anyway) |
| `CURLOPT_USERAGENT` (10018) | `NaCurl in MarioMultiverse/5.4` |
| `CURLOPT_POSTFIELDS` (10015) | the body, only when the body is not empty |

- So the method is **POST**. [C]
- No custom headers are set, so libcurl's default `Content-Type: application/x-www-form-urlencoded` applies. [C for "no headers set";
  the default comes from libcurl]
- **No timeout is set.** There is no `CURLOPT_TIMEOUT` or `CONNECTTIMEOUT`, so libcurl's defaults apply (no total timeout).
  A server should answer fast. Clients will hang on a stalled socket. [C]
- The reply is the raw response body as text. The HTTP status code is never checked. [C]

### 1.3 `type=e2x`: body encoding (`ServerRpc::SendEncryptedData`, `FUN_00595290`)

`e2x` probably means "encrypted exchange". [I] Nothing in the code reads the query string. [C]

**Before encoding**, the sender adds three fields to every request [C]:

| Key | Value |
|---|---|
| `token` | session token: the global `NaEncryptedString` at `0x0091dc8c`. It is empty until a `login` reply sets it. |
| `_magic` | `rand()` (MSVC LCG, 0..32767). A nonce. The server can ignore it. |
| (`command == "ping"`) | the sender takes a special path (`FUN_00593b30` → `FUN_0058db50`), probably a lock or skip. [I] |

Every command function also calls `ServerRpc::AddDiscordId` (`FUN_0058f9e0`, 21 callers = every RPC) [C]:
- If the Discord SDK user is present (`ServerRpc+0x14`), it sets `discordId` to that user's id as a decimal string. If the id is not
  valid, it throws "Invalid discord ID" and sends nothing. [C]
- If not, and the ServerRpc's own stored string is not empty, it sends that instead. [C] (The stored string probably comes from the
  saved config `DiscordId`. [I])

**Request body** (from `FUN_00595290`) [C]:

```
json   = Json::Value.toStyledString(request)          // pretty JSON text, std::string bytes
inner  = base64_std( zlib_compress(json) )             // NaBuffer::ToZipBase64String(..., urlsafe=0)
x[i]   = inner[i] XOR ((0x1b + i) & 0xff)              // i = byte index into the inner base64 text
outer  = base64_url( zlib_compress(x) )                // ToZipBase64String(..., urlsafe=1)
body   = "data=" + outer                                // swprintf(L"data=%s")
```

- The XOR key is the dword at `ServerRpc+0x18`. The constructor `FUN_0058e3c0` sets it to `0x012e6f1b`. Only its low byte matters, because
  the loop does `byte ^= (key + i)`. [C]
- zlib: `deflateInit2_` with windowBits 15 (zlib header, not raw deflate). [C] Any `zlib.decompress` reads it.
- base64 alphabets (tables in `.rdata`) [C]:
  - `0x008c4b38` = `A–Z a–z 0–9 + /` (standard), used when `urlsafe=0`
  - `0x008c4b78` = `A–Z a–z 0–9 - _` (URL-safe), used when `urlsafe=1`
  - The encoder pads with `=`. [C]
- The JSON text is **UTF-8**. `NaString::cstr` (`FUN_004cf4f0`) calls `WideCharToMultiByte(0xfde9 = CP_UTF8, …)`. [C] (The public NaLib
  uses `CP_ACP` here, so 7.8 changed it; see §7.)

**Reply body** (the client decodes in the opposite order) [C]:

```
y      = zlib_decompress( base64_decode(reply_text) )   // NaBuffer::FromZipBase64String
y[i]  ^= (0x1b + i) & 0xff
json   = zlib_decompress( base64_decode(y) )
value  = Json::Reader.parse(json)
```

- The decoder table `0x008c8258` accepts only `+ /` (it marks `-` and `_` invalid). **So both layers of the reply must use STANDARD
  base64**, while the outer layer of the request is URL-safe. [C]
- A server only has to reverse the request and build the reply the same way. Reference code: `tools/server_mock/codec.py`.

### 1.4 Errors, "Waking up" retry, special replies

| Situation | Client behaviour | Code |
|---|---|---|
| Empty reply (connection failed) | builds `{"error": "Connection failed", "code": 101}` itself | `FUN_00595290` [C] |
| Reply text contains `Forbidden` | returns a null value; every caller then throws **"Unknown error"** | [C] |
| Reply does not decode or parse | throws "Unpack exception" (`ServerRpc::SendEncryptedData`) | `Catch_00595bf2` [C] |
| … and the text has `<span id="message">Waking up</span>` **and** the RPC URL contains `.glitch.me` | sleeps 500 ms and retries, **3 tries** in total, then "Unpack exception" | [C] |
| Reply is an object with key `error` | caller throws `NaException(code, error)`; the UI shows a message for `code` | every RPC [C] |

- So a server reports failure as `{"error": "<message>", "code": <int>}`. Any reply without `error` counts as success. [C]
- The glitch.me retry was for a free host that sleeps when idle. Our server does not need it. [C]

**Error codes found** [C unless marked]:

| Code | Meaning (client message) | Where |
|---|---|---|
| 101 | Failed to connect to the server (client-made) | sender, login |
| 102, 104 | "Game is updated, please try this after update." | MapEditor re-login |
| 103 | "You need Discord App for Windows to run MapEditor." | MapEditor re-login |
| 1 | "Unknown error occurred! failed to relogin." | MapEditor re-login |
| 401, 402, 409 | login: "You don't have permission to upload stage." (editor) / game moves to a no-access state | login (both exes) |
| 415 | "This version has expired. You must download newer version to login." | MapEditor re-login; game login → state 0x62 |
| 403, 414, 416 | game login maps them to their own message states (0x5f, 0x60, 0x63). Order of the strings suggests: maintenance, account pending, and "not a beta/alpha tester". [I] | `GameStateLogo`, `0x005f95e4` |
| 404, 407 | upload: "Server-side error" | MapEditor upload |
| 408 | upload: **"Token expired"**. The editor logs in again once and retries. | MapEditor upload |
| 401–403, 409 | upload: "Critical error" | MapEditor upload |
| 404 | delete: "Internal error (unknown user?)" | `deleteSingleStage` UI `0x0060e754` |
| 407 | delete: "Invalid parameter!" | same |
| 412 | delete: "Failed to load stage metainfo" | same |
| 413 | delete: "You don't have permission for delete this stage." | same |
| 420 | delete: "This stage is protected by server due to good rating & people's likes" | same |

Codes 401–420 follow HTTP status numbers. A server can use these values with the same meanings. [I]

## 2. Commands

### 2.1 Key names

The client builds JSON keys from **46 global strings** (two copies: `0x0091d3b0` and `0x0091d83c`, stride 0x18, set by static
initializers) [C]:

`command discordId name from email pw signData reason targetDiscordId uid uidList avatar country token createdAt acceptedAt error code
url permission count what how revision result data update comment statistics detail details exp coin inbox public version deviceHash
deviceInfo activationCode inventory itemUid difficulty lifeMode life cleared skipped`

The first 24 match the Demo 2.1 list (minus `oldDiscordId` and `transferedAt`). So the Demo talks the same protocol. [C for the names;
I for the protocol] The Demo exe also holds the dword `0x012e6f1b` (offset 0x14126c), maybe the same XOR key. [I]

Reply structs are parsed with literal or property-map names (`StageMetaInfo`, `UserInfo`, …, §5). [C]

### 2.2 Envelope

Every request has: `command` (string), `token` (string), `_magic` (int), and usually `discordId` (string). [C]
The tables below list only the extra fields.

### 2.3 The 24 methods

All method names are hidden blobs. 23 are in `Mario.exe`. **`uploadSingleStage` is only in `MarioMapEditor.exe`** (blob at `0x00608103`,
used by `0x00610730`). That makes 24. [C]

| # | `command` | ServerRpc function (`Mario.exe`) | Request fields (type) | Reply fields the client reads |
|---|---|---|---|---|
| 1 | `login` | Login `00593de0` | `from` str (game: `"Game"`), `version` str `"7.8.0.6818"`, `signData` (any JSON, copied from the caller), `deviceHash` str (`FUN_004d39d0`), `deviceInfo` str (`FUN_004d3c60`) [C] | `token` str → global token [C]; the **top-level reply is parsed as `UserInfo`** (`id uid name email avatar country roles pw`) [C]; `details` → `UserInfoDetail` if present [C] |
| 2 | `registerUser` | RegisterUser `00594ad0` | `name` str, `email` str, `pw` str, `signData`, `createdAt` str `"YYYYMMDD_hhmmss"` [C] | only `error`/`code` [C] |
| 3 | `registerDevice` | RegisterDevice `00594790` | `activationCode` str, `deviceHash` str, `deviceInfo` str [C] | only `error`/`code` [C] |
| 4 | `requestDeviceActivationCode` | RequestDeviceActivationCode `00595090` | none [C] | only `error`/`code`. The code goes out by Discord DM ("Code will be delivered via DM in Discord.") [C] |
| 5 | `changeUserName` | UpdateUserProperty `00596c80` | `name` str, optional `itemUid` str [C] | `error`/`code` [C] |
| 6 | `updateUserCountry` | same | `country` str, optional `itemUid` [C] | same |
| 7 | `updateUserAvatar` | same | `avatar` str (a text-encoded avatar, `,` and `\|` separated [I]), optional `itemUid` [C] | same |
| 8 | `checkUpdate` | CheckUpdate `0058ffa0` | `from` str `"7.8 (r6818)"` [C] | `Files` = array of file names (UpdaterV3) [C]; `update` is read nearby [I] |
| 9 | `getUpdateBaseUrl` | DownloadUpdateFilesV2 `00590f00` | none [C] | `url` str; then `GET <url>/<file>?r=<n>` into `UserData/Update/<file>`; `<file>.removed` means delete [C] |
| 10 | `getUserList` | GetUserList `005935f0` | `reason` str (`"Cache"` from `CacheManager::UpdateUsersCache`) [C] | object **keyed by user uid**, each value a `UserInfo` plus `signData` [C] |
| 11 | `getUserDetail` | GetUserDetail `00593390` | none (the user comes from `token` / `discordId`) [C] | `UserInfoDetail`: `statistics`, `exp`, `coin`, `inbox`, `inventory` [C] |
| 12 | `getSingleStageList` | GetOnlineSingleStageList `00592940` | `count` int, **always 0** (all three callers pass 0) [C] | object keyed by **20-character stage uid** → `StageMetaInfo`; plus `_LastStageId` int. Keys of any other length are logged and skipped. [C] |
| 13 | `getSingleStageDetail` | GetOnlineSingleStageInfo `005925b0` | `uid` str, `from` str (`ModRating`, `LikeOrRecord`, `StageWorldDetail`, `DirectPlay`, `ChallengeModeNext`) [C] | one `StageMetaInfo` object [C] |
| 14 | `getSingleStageData` | DownloadOnlineSingleStage `00590c10` | `uid` str, `revision` int, `from` str (`StageWorld`, `DirectPlay`, …) [C] | **the stage document itself** (the level JSON). The client writes it straight to disk as a `Neoarc's Json Encrypted v0.3\|` file (`FUN_004da290`). [C] |
| 15 | `getLastSingleStageId` | GetLastOnlineSingleStageId `005923a0` | none [C] | `lastStageId` int [C] |
| 16 | `updateSingleStageDetail` | UpdateOnlineSingleStageInfo `005966b0` | `uid` str, `what` str, `how` str, `statistics` (JSON parsed from a string, only when it is not empty), plus extra string pairs (e.g. `revision`) [C] | depends on `what` (§2.4) |
| 17 | `deleteSingleStage` | DeleteOnlineSingleStage `005907b0` | `uid` str [C] | `error`/`code` (404/407/412/413/420, §1.4) [C] |
| 18 | `reportCheater` | `00594f50` | `detail` str (anti-cheat report) [C] | not checked [C] |
| 19 | `getShopItemList` | GetShopItemList `00592ef0` | none [C] | object keyed by item uid → `ShopItemData` [C] |
| 20 | `buyShopItem` | BuyShopItem `0058fb90` | `uid` str (shop item uid) [C] | `coinTo` int, the new coin balance (read by the caller `0x005d44d7`) [C] |
| 21 | `startChallengeMode` | StartChallengeMode `005960b0` | `uidList` str (stage uids in one string [I]), `difficulty` int, `lifeMode` int, `life` int [C] | success = not null and no `error` (the function returns a bool) [C] |
| 22 | `updateChallengeModeProgress` | UpdateChallengeModeProgress `005963a0` | `uid` str (stage), `cleared` int, `skipped` int, `life` int [C] | `reward`, `currentCoin`, `recordUpdated` (read by `GameStateSingleStageClear` / `GameStatePause::SkipChallenge`) [C] |
| 23 | `getChallengeModeLeaderBoard` | GetChallengeModeLeaderBoard `00591a50` | none [C] | `data` = 3 nested objects → `ChallengeModeLeaderBoardData` (`difficulty lifeMode cleared date`) [C]. Nesting is probably difficulty → lifeMode → user. [I] |
| 24 | `uploadSingleStage` | UploadOnlineSingleStage (MapEditor `0x00610730`) | `data` str (the stage file text), `comment` str (creator comment), `update` bool (re-upload of an existing stage) [C] | `uid` str and `revision` int, then "Stage upload completed!" [C] |
| – | `ping` | (Ping, no code left) | none [I] | anything [I] |

**`loginGame` / `loginMapEditor` are not commands.** They are `UserStatistics` counter names (`UserStatistics.c`), counted per login.
The server bumps them on `login` with `from` = `Game` / `MapEditor`. [C for the names; I for the bump]

### 2.4 `updateSingleStageDetail` variants

One command handles like, rate, clear, death, comment and tag. Each wrapper calls `FUN_005966b0(uid, what, how, statistics, extra)` [C]:

| ServerRpc | `what` | `how` | extra | Reply |
|---|---|---|---|---|
| LikeStage (`00593b50`) | `like` | `"1"` | `revision` | `result` int (new like count) [C] |
| RateStage (`005943d0`) | `rate` | rating as `"%d"` | – | `result`, a number or a string (else "RateStage result is not number & string") [C] |
| (clear, `00590230`) | `clear` | caller string (clear time or score [I]) | `revision`; `statistics` string | not read [C] |
| DiedStage (`00590a00`) | `death` | caller string (death position [I]) | `statistics` string | `result` int [C] |
| (comment, `00590400`) | `comment` | `"%d:%s"` (number : text [I]) | – | `commentUid`, `uid` [C] |
| (tag, `0058fdf0`) | `tag` | tag name | – | not read [C] |

The protected-stage rule (§5) uses the like and rate totals. [I]

### 2.5 The 36 `ServerRpc::*` names

The exe holds 35 wide `ServerRpc::X` strings (the "36" in the findings counts `DownloadUpdateFiles(V2)` twice). This is how they map [C]:

| ServerRpc name | Sends | Note |
|---|---|---|
| Login | `login` | |
| RegisterUser | `registerUser` | |
| RegisterDevice | `registerDevice` | |
| RequestDeviceActivationCode | `requestDeviceActivationCode` | |
| UpdateUserProperty | `changeUserName` / `updateUserCountry` / `updateUserAvatar` | |
| CheckUpdate | `checkUpdate` | |
| DownloadUpdateFilesV2 | `getUpdateBaseUrl` + HTTP GETs | |
| GetUserList | `getUserList` | |
| GetUserDetail | `getUserDetail` | |
| GetOnlineSingleStageList | `getSingleStageList` | |
| GetOnlineSingleStageInfo | `getSingleStageDetail` | |
| DownloadOnlineSingleStage | `getSingleStageData` | |
| GetLastOnlineSingleStageId | `getLastSingleStageId` | |
| UpdateOnlineSingleStageInfo | `updateSingleStageDetail` | |
| LikeStage, RateStage, DiedStage | `updateSingleStageDetail` (`like` / `rate` / `death`) | |
| DeleteOnlineSingleStage | `deleteSingleStage` | |
| GetShopItemList, BuyShopItem | `getShopItemList`, `buyShopItem` | |
| StartChallengeMode, UpdateChallengeModeProgress, GetChallengeModeLeaderBoard | the three challenge commands | |
| UploadOnlineSingleStage | `uploadSingleStage` | code only in MapEditor.exe |
| SendEncryptedData | (the transport itself) | |
| AddDiscordId | (adds `discordId` to every request) | |
| ReportStage | port 50001 `/reportStage` (§4.1) | the wide name has no code reference left; the sender is `FUN_005c9d90` |
| Ping, IsAllowedProgram, LoginWithWINE, AssignUserUID, AssignNewUserUID, RequestAccountConfirmCode, UpdateShopItemList, DownloadUpdateFiles | **no code reference** in either exe | dead or compiled-out names. `reportCheater` probably replaced IsAllowedProgram. [I] |

## 3. Flows

### 3.1 Login and device activation

1. On start, `GameStateLogo::CheckPermissionsV2` reads `DiscordId`, `DiscordUserName` and `DiscordUserNameWithTag` from the config and
   connects to Discord. [C]
2. `login {from:"Game", version, signData, deviceHash, deviceInfo}`. [C]
   - Success: the reply `token` is saved (in memory, `NaEncryptedString`). The rest of the reply fills `UserInfo` and `details`. [C]
   - Errors 101 / 401 / 402 / 403 / 409 / 414 / 415 / 416 lead to message states (§1.4). [C]
3. Unknown PC → `GameStateManageDevice`: "This is an unknown device." → `requestDeviceActivationCode` → the server DMs a code on Discord →
   the user types it in ("Enter your activation code to activate this device.") → `registerDevice {activationCode, deviceHash,
   deviceInfo}` → login again. [C for the screens and calls; I for which error code opens this screen]
4. New account → `GameStateRegisterUser`: `registerUser {name, email, pw, signData, createdAt}`. `RegisterUserWithOldName` exists, which
   suggests carrying a 2019 name over. [C names; I purpose]
- **Token lifetime:** no expiry is stored on the client. The server decides. The MapEditor reacts to **408 "Token expired"** by logging
  in again once and retrying the upload. A revival can use any lifetime; a few hours to days is fine. [C for 408; I for the rest]
- The editor logs in with its own `from`. The editor exe has `L"MapEditor"` next to its login code. [I]

### 3.2 Stage list paging and caching

- **There is no paging.** `getSingleStageList` always sends `count: 0`, and the server returns the **whole** list as one object. [C]
- Cache: `StageMetaInfoListCacheData` saves the styled reply to `…\Cache.json`, together with `_LastStageId`. [C]
- Refresh check: `StageMetaInfoListCacheData::IsNewStageUploaded` calls `getLastSingleStageId`. It refetches the list only when
  `lastStageId != _LastStageId` ("There is new stage (LastStageId mismatch: %d != %d)"). [C]
- A reload too soon shows "You seems like to try reload too often, please do it slowly." / "It's cooltime!" — a client-side cooldown. [C]
- So `_LastStageId` / `lastStageId` is a **counter that rises on every upload or update**. It is not a stage uid. [I]
- Users: `CacheManager::UpdateUsersCache` → `getUserList {reason:"Cache"}`. Creator names are shown from this cache. [C]

### 3.3 Upload, update, delete

- Upload (MapEditor `CMarioMapEditorView::OnFileUpload`): `uploadSingleStage {data, comment, update}` → `{uid, revision}`. [C]
  - Errors: 401/402/403/409 "Critical error", 404/407 "Server-side error", 408 "Token expired" (relogin + retry). [C]
- Update = the same command with `update: true`. The server should find the stage by creator plus title, or by a uid inside `data`. [I]
  `revision` goes up by one each time. [I]
- Edit metadata: `updateSingleStageDetail` (`tag`, `comment` …). [C]
- Delete: `deleteSingleStage {uid}`. Only the creator (or a moderator) may delete, and protected stages refuse with 420. [C for the
  messages; I for the moderator part]
- Download: `getSingleStageData {uid, revision, from}` → the stage JSON. `from` tells which screen asked, so the server can count
  downloads (`Download` in the meta). [C for from; I for counting]

### 3.4 Like, rate, report, died, clear

- `like` (one per user [I]) → reply `result` = new like total. [C]
- `rate` → `result`. The `ModRating` caller of `getSingleStageDetail` points to moderator ratings, like the 2019 `ModeratorRatings`. [C/I]
- `death` with a position-like `how` and `statistics` → the server adds to `Failed` and stores a death spot (like 2019 `a8_records`). [I]
- `clear` with time/score and `statistics` → `Cleared` + 1 and best records (`SingleStageRecord`: `Name BestScore BestTime`). [C names; I link]
- Reports go to port 50001 `/reportStage` (§4.1), not through `/rpc`. [C]
- Every action also lands in the stage creator's `inbox` (`singleStageLike`, `singleStageFirstClear`, `singleStageRate`, `singleStageDelete`,
  `changeName`). [C names; I server side]

### 3.5 Challenge mode

1. `startChallengeMode {uidList, difficulty, lifeMode, life}`. The client picks the stages. Success is enough. [C]
2. Each stage is loaded with `getSingleStageDetail(from=ChallengeModeNext)` + `getSingleStageData`. [C]
3. After each stage, `updateChallengeModeProgress {uid, cleared, skipped, life}` → `{reward, currentCoin, recordUpdated}`. Skipping costs
   coins (`GameStatePause::SkipChallenge` reads `currentCoin`). [C keys; I cost]
4. `getChallengeModeLeaderBoard` → `data` tree of `{difficulty, lifeMode, cleared, date}`. [C]

### 3.6 Shop and inventory

- `getShopItemList` → `{<itemUid>: ShopItemData}`. The client caches it as styled text. [C]
- `buyShopItem {uid}` → `coinTo`. Failure: "Failed to buy". [C]
- Bought items show up in `getUserDetail.inventory`, an object keyed by item uid. Each item is parsed with a factory into `UserItemBase`
  or `UserAvatar*Data`. [C]
- Items are spent through `itemUid` on `changeUserName` / `updateUserCountry` / `updateUserAvatar` (e.g. a name-change ticket). [C for the
  field; I for the use]
- Coins come from challenge rewards (`reward`, `currentCoin`). `exp` and `coin` sit in `UserInfoDetail`. [C]

### 3.7 Update check

- `UpdaterV3::GetServerInfoInternal` → `checkUpdate {from:"7.8 (r6818)"}`. It retries after 1 s and after 600 s (`Sleep(0x927c0)`). [C]
- `IsAlreadyLatestVersion` decides whether to update. If not, `Files[]` are downloaded from `getUpdateBaseUrl.url` and `Mario.exe` is
  replaced. [C]
- **A revival server should always answer "already latest".** Leave `Files` empty and never serve executables. The exact "latest" key
  was not traced. [I]

## 4. Port 50001 services

### 4.1 `POST /reportStage` (`FUN_005c9d90`)

- Plain styled JSON in the POST body. **Not** e2x-encoded and not form-encoded (libcurl still sends the default form content-type). [C]
- Fields [C]: `Type` (`"What is this?"` in this build), `UserName`, `UserUniqueId`, `CreatorUniqueId`, `StageTitle`, `StageUniqueId`,
  `Reason` (str), `Public` (bool).
- The reply is not parsed. [C] Answer `200 OK`. [I]

### 4.2 `POST /upload/showcase` (`FUN_0062e230`, `GameStateShowcase`)

- Multipart form (`CURLOPT_HTTPPOST`, `FUN_004e9c10`) with two parts [C]:
  - `file` = a PNG file (`CURLFORM_FILE`), saved first as `%ls\%ls_%ls.png`
  - `text` = styled JSON (`CURLFORM_COPYCONTENTS`)
- JSON fields [C]: `Type` (showcase kind; `1UP` appears nearby [I]), `UserName`, `UserUniqueId`, `CreatorName`, `CreatorUniqueId`,
  `StageUniqueId`, `StageId`, `StageTitle`, `StageCreatorComment`.
- In 2019 this went to a glitch.me bot that posted to Discord. [C for 2019] The reply is ignored. [I]

## 5. Data model

Field names come from the client's property maps (`StageMetaInfo::vfunction2`, `UserInfo`, `ShopItemData`, …) [C]. Types follow the field
layout and how the values are used. [I where marked]

**users**
- `id` (int [I]), `uid` (str), `name`, `email`, `avatar` (str), `country` (str), `roles` (list/str [I]), `pw` [C names]
- `discordId` (str), `token` + expiry, `createdAt`, `permission` (from the key list) [C keys; I storage]
- `detail`: `exp` int, `coin` int, `statistics` {`loginGame loginMapEditor stagesCleared stagesUploaded playedLevels commentsPosted
  stagesLiked deathsByTimeover deathsByEnemy deathsBySpike deathsByFall deathsByLiquid deathsByStuck coinsCollected fireballsThrown`},
  `inbox` [{`by stageUid what how stageTitle from to`}], `inventory` {itemUid: item} [C names]

**devices** (original only): `deviceHash`, `deviceInfo`, active flag, activation code + expiry. [C keys; I storage]

**stages** (meta = `StageMetaInfo`) [C names]:
`ID` (20-char uid), `Title`, `Revision` int, `Rating` (number), `Like` int, `Download` int, `Creator` (name), `CreatorUniqueId`,
`CreatorComment`, `Cleared` int, `Failed` int, `GameTheme` str, `Tags` (list), `UpdatedId` (the list counter at last change [I]).
- **Stage data:** the level JSON document, stored apart from the meta and fetched by `getSingleStageData`. [C]
- **Tags:** `StageTagInfo` {`Tag Name UniqueId Permission`}. [C]
- **Records:** `SingleStageRecord` {`Name BestScore BestTime`}, plus death positions (`StageDeathPosition`, `StageClearedRecord`). [C class
  names]
- **Protected stage rule:** delete is refused with 420 when the stage has a good rating and enough likes. The thresholds are server-side
  and unknown. Suggestion: `Like >= 10 && Rating >= 4`. [C for the rule's existence; I for the numbers]

**ratings / likes / comments**: (stage uid, user uid) → value, one row per user. Comments get a `commentUid`. [I]

**reports**: the `/reportStage` JSON plus a timestamp. [C fields]

**shop_items**: `ShopItemData` {`type name subName option price maxCount target description`}, keyed by item uid. [C]

**inventories**: user → {itemUid: item}. The item JSON is opaque to the server (avatar items carry text-encoded avatar data). [C/I]

**challenge_runs**: user, `uidList`, `difficulty`, `lifeMode`, `life`, progress (`cleared`, `skipped`), `date`. The leaderboard is built
from these. [C keys; I storage]

**counters**: `lastStageId` (bumped on upload/update). [I]

## 6. Revival design notes

**Keep** [I]
- The `/rpc?type=e2x` transport, exactly as in §1.3. That is what lets original 7.8 clients talk to us.
- The command names, field names and error-code meanings above.
- Stage meta and data split, `lastStageId` cache check, like/rate/clear/death counters, comments, tags, inbox, challenge mode and
  leaderboard, shop and inventory (coins earned in play, no real money).

**Drop or change** [I]
- **Device fingerprinting:** accept and ignore `deviceHash` / `deviceInfo`, and never store them. `registerDevice` and
  `requestDeviceActivationCode` always succeed. No activation code, no DM.
- **Cheat reporting:** accept `reportCheater` and throw it away.
- **Discord-free login:** an original client always sends a Discord `discordId`. Treat it as an opaque account key. Our own client logs in
  with local accounts (`name` + `pw`, password hashed with argon2/bcrypt), or with no account at all for offline use. No Discord DMs
  or bot.
- **Updater:** `checkUpdate` always says "already latest". Never serve files through `getUpdateBaseUrl`.
- **Port 50001:** keep `/reportStage` as a moderation queue (no Discord webhook). Showcase screenshots are optional; if kept, cap them at
  1 MB PNG.

**Upload originality and remixes (Anthony, 2026-11-30)** [ours]
- Editing someone else's online level is allowed as a **remix**. A copy made from an online / downloaded level uploads as
  "Remix of <original title> by <original creator>". The remix page links and credits the original, and the original's page shows a
  remix count and a "Remixes" list.
- Blocked: uploading a near-identical copy as an ORIGINAL level, including built-in / official levels (Demo 2.1, Classic, adventures,
  stage packs) uploaded as originals, and re-uploads of other people's levels renamed or slightly changed.
- A remix must actually change something: if its design fingerprint is about 90%+ identical to the original's, the upload is refused
  with "Change something to upload a remix".
- An author's own re-upload (`update` true, same account) replaces their own stage in place and is never blocked by these checks.
- Open question for Anthony: can a changed copy of an OFFICIAL level upload as a remix ("Remix of World 1-1"), or are official
  levels never uploadable in any form? Until he says, the server refuses both.
- **Client, now (1.0, with "Open in Editor"):** a copy stores a hidden `MvrCopiedFrom` block in the level file: `source`
  (official path, or online `uid` + `revision`), `title`, `creator` and the source's design `fingerprint`. Title and creator are stored
  so the remix credit shows offline too. It survives save and load and is not editable in the editor.
- **Design fingerprint:** a hash over the normalised design: tiles plus objects (type, position, properties that change play),
  sorted, ignoring the name, author, comment, theme / style, music and placement order. Similarity = shared tile and object cells over
  the union, after aligning on the start point.
- **Server, on `uploadSingleStage`:** with `MvrCopiedFrom` pointing to another account's stage: store as a remix of it (credit +
  counter) if similarity < ~90%, else refuse ("Change something to upload a remix"). Without it: refuse if the fingerprint is ~90%+
  similar to any existing stage or official level ("This level is a copy of '<title>'..."). The uploader always gets a clear reason.
- Making and playing copies offline is always fine; the rules only apply to uploading.

**"Demo Stage World" (in-game browse and download of shared levels, neoarc DEMO2) [after Beta 6; needs the level server]**
- Browse and download players' levels in the game. Planned after Beta 6, once the level server is live.
- Privacy requirement (from neoarc's readme, keep it): what is stored per post is the creator id, name and avatar, the post text,
  the image and the .sfmb_map. Players remove their data by deleting the post, and the server deletes all of it then. Say this
  plainly in the game before the first upload.

**No free text between players (Anthony, 2026-12-01: "Messages should be pre-built, Wii U style, cause I can't do moderation")** [ours]
- Nothing another player can read is free text: messages, mail, friend notes, level comments, and level titles / descriptions / creator names
  as shown to OTHER players. Instead:
  - preset phrases built from pick-lists, e.g. "[Great] [level]!", "Try [that jump]", "Thanks!", "Let's play [style]", plus Mario stamps / emotes;
  - player names and online level titles MAY be typed (Anthony, 2026-12-01: "Names are fine but should have moderation system"), but go
    through automatic moderation on the client AND the server (see "Name moderation" below).
- Wire format: send ids, never text. A phrase is {"p": phraseId, "w": [wordId, ...]}, a stamp {"s": stampId}, and names / titles as moderated text. The server stores and returns ids for messages, and REJECTS free text in any message field
  (400, "free text not allowed"). Word / phrase / stamp tables ship with the game and are versioned; unknown ids are dropped.
- Free text stays local only: your own level names in My Levels, search boxes, level codes.

**Name moderation (names + online level titles)** [ours]
- Random names too (Anthony: "But I like the random name system too"): the DEFAULT name is generated from word lists (e.g. "Swift Koopa 42")
  with a dice re-roll button; the player may type their own instead, which goes through the filter below. Level titles the same: a
  random-title button (adjective + noun) or a typed, filtered title. Hidden or rejected names fall back to a random one.
- Rules, same code on client and server (shared table, versioned): length 3-16; letters, digits and spaces only. Normalise before checking:
  lowercase, leetspeak (0->o 1->i 3->e 4->a 5->s 7->t @->a $->s), strip spaces / dots / dashes / underscores, collapse repeated letters.
  Reject when the normalised text contains (substring) any entry of the bad-word / slur list, looks like a URL, an email or a phone /
  long number run (5+ digits), or impersonates Nintendo, neoarc, AntonRetro, admin, mod, moderator, staff, official.
- A rejected name shows a friendly "That name can't be used, try another one." The server re-checks every name / title it stores.
- Report: a Report button on player names and online levels. After N distinct reports (start N = 3) the name / title is hidden and
  replaced by a generated fallback (two words + a number, e.g. "Swift Koopa 42"; a level gets "Level #<id>").
- Admin: a simple server-side list (admin page with a secret token, never in the client) where Anthony can review reported names /
  levels, unhide, rename to the fallback, or ban an account. Every action is logged.

**Cheap hosting** [I]
- Levels average about 8 KB. 10,000 stages ≈ 80 MB of data and ~3 MB of meta.
- Serve stage data as **static files** (`stages/<uid>/<revision>.json`). The RPC reply for `getSingleStageData` is that file's content,
  e2x-wrapped and cached per revision.
- Build the `getSingleStageList` reply once when `lastStageId` changes, store it pre-encoded, and serve it as is. The client only refetches
  when the counter moves, so this stays cheap.
- Limits: upload ≤ 256 KB raw JSON, ≤ 20 uploads/day per account, ≤ 1 like/rate per user per stage, request body ≤ 512 KB, and replies
  well under a second (the client has no timeout).
- SQLite is enough for users, meta, ratings and runs.

## 7. Cross-check with neoarc's public NaLib

These public repos were only read, never copied. Neither has a license. They are github.com/neoarc/NaLib (2017–18) and the newer copy in
github.com/neoarc/NaMacroJS `src/NaLib` (NaCurl.cpp last changed 2024-08-26).

| Public file | What it confirms in 7.8 |
|---|---|
| `src/NaLib/src/NaCurl.cpp` `NaCurl::Post` | Same options in the same order: `CURLOPT_URL`, `FOLLOWLOCATION 1`, `SSL_VERIFYPEER 0`, and `POSTFIELDS` only when the body is not empty. No timeout. A curl exception returns an empty string, which is the 7.8 "Connection failed" / code 101 path. The reply is the raw body collected through an `ostringstream` write callback. [C] 7.8 adds `CURLOPT_USERAGENT "NaCurl in MarioMultiverse/5.4"` and a multipart `Post` (`CURLOPT_HTTPPOST`); the public copy has neither. [C] |
| `NaCurl::Get` | It also sets `CURLOPT_NOSIGNAL` and `ACCEPT_ENCODING "deflate"`. This is the plain GET helper, so the updater's file GET probably uses these too. [I] |
| `src/NaLib/include/NaLib/NaString.h` | Fields: buffer pointer, `m_nBufLen` (bytes, `(len+1)*2`), `m_nLen`, `m_szBuf` (narrow copy). 7.8's NaString has the same fields **plus a vtable at +0**, 0x14 bytes in all, which matches `param_2[2] = len*2+2; param_2[3] = len` in the decompile. [C] |
| `src/NaLib/src/NaString.cpp` `ConvertWCharToChar` | Public: `CP_ACP`. 7.8: `CP_UTF8`. So 7.8 sends UTF-8. [C] |
| `include/NaLib/NaHttp.h` | A WinINet class (`Open`, `AddHeaderParam`, `AddContentParam`, host/port/directory fields). It fits the 7.8 `NaHttp` URL splitter (`FUN_004ebe90`), which the updater uses and the RPC path does not. [C] |
| `NaUrl.cpp` | Only joins a base and a relative URL. No encoding or crypto. [C] |
| — | **Not in either repo:** `NaEncryptedString`, `NaBuffer` (`ToZipBase64String` / `FromZipBase64String`), the e2x XOR, Json helpers. These were added to the game after the public snapshot. §1.3 rests on the disassembly alone. [C] |

## 8. Reference code

`tools/server_mock/codec.py` (Python 3 stdlib only, offline): e2x encode/decode for both the request and the reply side, following §1.3.
[I — our code, not the original] No mock server exists yet.
