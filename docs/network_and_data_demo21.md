# Demo 2.1 (v8.3.2.101) — network behaviour and data access

Traced from the Ghidra export (`recovery/export/MarioDemo21`, class recovery skipped). Addresses are v8.3 VAs.
Nothing was contacted. Everything here comes from reading the local exe.

## Hidden strings

v8.3 hides some strings with an inline XOR in the code: `byte[i] ^= (i + 0x77)`. Decoder: `recovery/tools/xor_strings.py`.
Only two strings use it:

| Where | Decoded | Use |
|---|---|---|
| `0x00648600` (DemoServerRpc::GetDemoStageList) | `stages.json` | Name of the demo stage list it requests |
| `0x00402d20` and 9 copies (static init) | `system` | Internal name (a static `NaString`) |

`NaEncryptedString` is referenced in only one place (`0x00437200`). It doesn't hide the server address.

## Stage server (resolved 2026-12-01: see docs/neoarc_server.md)

- `GetDemoStageList` (`0x00648600`) asks for `stages.json`. It builds the request from two global strings (`0x00cb5d30`, `0x00cb5f40`) and sends it via `0x00649ab0`. Those globals are JSON key names, `command` and `count`, two of 24 keys set by static initializers. They are not the server address (see `docs/v78_findings.md`, Online layer).
- The decompile has **no code that writes those globals**, so the base address is set at runtime. It doesn't appear in the exe as plain text or in the XOR form.
  Possible sources: a config value, the Discord application data, or a code path Ghidra didn't recover. **Resolved:** a static initializer at `0x00437200` (not a Ghidra function) decodes `http://146.56.38.22:20000` into the global `0x00cb62e8`, and the list is a plain GET of `<base>/stages.json` (docs/neoarc_server.md).
- UI strings: "Demo Stage World", "Search stage", "Pick random stage", "Please wait until stage data loaded", "Download & Play stage"
  (downloads go to `Resources\Map\Download`), and "Open a Discord thread" for a stage.

## Discord

| Function | What | Data |
|---|---|---|
| `0x00692090` | OAuth2 implicit grant: `/oauth2/authorize?client_id=%llu&response_type=token&scope=identify` | Gets an access token (identify scope only) |
| `0x0068cc30` | `GET /users/@me` | username, discriminator, avatar |
| `0x0068cf40` | `/oauth2/applications/%llu/rpc`, `/assets` | the game's own Discord app info and images |
| `0x00557490` | opens `https://discord.com/channels/927874561171677194/<thread>` | **Guild ID 927874561171677194**, the community server where stage threads live |
| Game config | `DiscordToken`, `DiscordStatus` fields in `UserData/Config.json` | the token is kept locally for reuse |

Verdict: standard Discord login with the minimum scope. Only your public Discord profile is read.

## Windows data access

| API | Function | Purpose | Verdict |
|---|---|---|---|
| `CryptUnprotectData` | `0x00532eb0`, via `0x00532550` | Called from the **asset loader** (sprites, `.bgm` loop files). It decodes the game's own "Neoarc's Json LM Encrypted" files, which are split on `\|` and protected with Windows DPAPI. | Normal: reads its own files. **Not** browser or credential data. |
| `GetComputerNameW`, `GetUserNameW` | `0x00525500`, only via `0x005284a0` | Used only to **name crash-dump files** (`%s_%s_%s_%s.dmp`) | Minor privacy: dumps carry PC/user names |
| `Process32*`, `EnumWindows` | `0x00525650`, `0x00554aa0` (caller mentions `SuperFanmadeMarioBros`) | Single-instance check: find an already-running copy and its window | Normal |
| `GetAdaptersInfo` (MAC) | — | **Removed** compared with v5.22 | Improvement |

## Compared with v5.22

- Gone: auto-updater, Firebase/glitch.me servers, PC registration with MAC address, anti-cheat reporting, tickets.
- New: Discord OAuth login (identify), Discord community threads per stage, a stage-list download (`stages.json`) from an address set at runtime,
  and DPAPI-protected local data files.
- Overall: **much lighter on personal data** than v5.22. Open item: where the stage-list server address comes from.
